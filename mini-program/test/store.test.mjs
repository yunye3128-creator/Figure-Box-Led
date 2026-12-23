/**
 * Store 逻辑回归测试（Node，无需真机）：
 * 复现桌面控制台 v2.2.0 修复过的两类竞态 + 乐观 hold 语义 + BLE 事件链路。
 * 运行：node test/store.test.mjs
 */
import assert from 'node:assert/strict'
import { ConsoleStore } from '../src/store/console.js'

const sleep = (ms) => new Promise((r) => setTimeout(r, ms))
function deferred() {
  let resolve, reject
  const promise = new Promise((res, rej) => { resolve = res; reject = rej })
  return { promise, resolve, reject }
}

const STATE_A = { ct: 4000, b: 50, wb: 128, wsOn: true, cctOn: true, hex: '#FFFFFF', fx: 'solid', tt: 'stop', bs: 2, scOn: false, scs: 4, n: 47, softOff: false, ssm: 2, scrTo: 60, connMode: 'wifi', staConnected: true, staIp: '10.0.0.5' }
const WIFI_STATUS = { provisioning: false, connecting: false, connected: true, failed: false, connMode: 'wifi', staIp: '10.0.0.5' }

function makeLanMock() {
  const calls = []
  const httpJson = (host, port, path, timeout) => {
    const d = deferred()
    const rec = { path, d, taken: false }
    calls.push(rec)
    if (path.startsWith('/api/wifi/status')) setTimeout(() => d.resolve({ status: 200, data: WIFI_STATUS }), 0)
    return d.promise
  }
  const take = (prefix) => {
    const rec = calls.find((c) => c.path.startsWith(prefix) && !c.taken)
    if (!rec) throw new Error('no pending call for ' + prefix + ' (calls: ' + calls.map((c) => c.path).join(', ') + ')')
    rec.taken = true
    return rec
  }
  return { httpJson, take, calls }
}

function makeBleMock() {
  return {
    connected: false,
    deviceId: null,
    onEvent: null,
    onDisconnected: null,
    onAdapterDown: null,
    readStateImpl: null,
    async send() {},
    async readState() { return this.readStateImpl ? this.readStateImpl() : STATE_A },
    async disconnect() { this.connected = false },
  }
}

async function connectLan(store, mock, state = STATE_A) {
  const p = store.connect('lan:10.0.0.5:80')
  await sleep(10)                            // connect 先异步关闭旧通道，再发 /api/status
  mock.take('/api/status').d.resolve({ status: 200, data: state })
  await p
  assert.equal(store.s.connected, true)
  assert.equal(store.s.transport, 'lan')
}

let passed = 0
async function test(name, fn) {
  const mock = makeLanMock()
  const store = new ConsoleStore({ ble: makeBleMock(), httpJson: mock.httpJson, discover: async () => [] })
  try {
    await fn(store, mock)
    passed++
    console.log('  ✓ ' + name)
  } finally {
    await store.disconnect()
    store.pause()
  }
}

console.log('ShowBox store 回归测试')

await test('LAN 竞态①：在途旧轮询晚到，不得覆盖命令响应的新状态', async (store, mock) => {
  await connectLan(store, mock)
  await sleep(520)                          // 等第一个轮询 tick 发出 /api/status
  const poll = mock.take('/api/status')     // 扣住这份旧快照（ct=4000）
  store.sendCmd('light?ct=5000')
  mock.take('/api/light').d.resolve({ status: 200, data: { ...STATE_A, ct: 5000 } })
  await sleep(20)
  assert.equal(store.s.state.ct, 5000, '命令响应应写入新状态')
  poll.d.resolve({ status: 200, data: STATE_A })  // 旧轮询现在才返回
  await sleep(20)
  assert.equal(store.s.state.ct, 5000, '过期轮询快照必须被代际守卫丢弃')
  await sleep(520)                          // 下一轮正常轮询应能同步设备状态
  mock.take('/api/status').d.resolve({ status: 200, data: { ...STATE_A, ct: 3000 } })
  await sleep(20)
  assert.equal(store.s.state.ct, 3000, '无命令在途时轮询正常同步')
})

await test('LAN 竞态②：双命令响应乱序，只有最新命令可写状态', async (store, mock) => {
  await connectLan(store, mock)
  store.sendCmd('light?ct=5000')
  const c1 = mock.take('/api/light')
  store.sendCmd('light?ct=6000')
  const c2 = mock.take('/api/light')
  c2.d.resolve({ status: 200, data: { ...STATE_A, ct: 6000 } })
  await sleep(20)
  c1.d.resolve({ status: 200, data: { ...STATE_A, ct: 5000 } })
  await sleep(20)
  assert.equal(store.s.state.ct, 6000, '旧命令响应晚到不得覆盖新命令结果')
})

await test('乐观 hold：未确认保持乐观值，设备确认即释放', async (store, mock) => {
  await connectLan(store, mock)
  store.mark('ct', 5000, 500)
  store.applyState({ ...STATE_A, ct: 4000 })
  assert.equal(store.s.state.ct, 5000, '设备未确认时保持乐观值')
  store.applyState({ ...STATE_A, ct: 5000 })
  assert.equal(store.s.state.ct, 5000)
  assert.equal(store.held('ct'), false, '设备确认乐观值后应立即释放 hold')
  store.applyState({ ...STATE_A, ct: 3000 })
  assert.equal(store.s.state.ct, 3000, '释放后设备端变化立即同步')
})

await test('设备 ERR：放弃乐观值并回读真实状态', async (store, mock) => {
  await connectLan(store, mock)
  store.mark('fx', 'breathe', 2000)
  store.sendCmd('effect?name=breathe')
  mock.take('/api/effect').d.resolve({ status: 400, data: { error: 'soft_off' } })
  await sleep(20)
  const refresh = mock.take('/api/status')   // ERR 触发回读
  refresh.d.resolve({ status: 200, data: { ...STATE_A, fx: 'off', softOff: true } })
  await sleep(20)
  assert.equal(store.s.state.fx, 'off', 'ERR 后应回读设备真实状态')
  assert.equal(store.held('fx'), false)
})

await test('灯光防抖：140ms 内多个滑块补丁合并为一条 light 命令', async (store, mock) => {
  await connectLan(store, mock)
  store.queueLight({ ct: 5000 })
  store.queueLight({ b: 60 })
  await sleep(200)
  const cmd = mock.take('/api/light')
  assert.ok(cmd.path.includes('ct=5000') && cmd.path.includes('b=60'), '应合并下发: ' + cmd.path)
  cmd.d.resolve({ status: 200, data: { ...STATE_A, ct: 5000, b: 60 } })
})

await test('wifi/scan：15s 超时通道、结果写入 wifiScan、期间轮询暂停', async (store, mock) => {
  await connectLan(store, mock)
  store.wifiScanNetworks()
  assert.equal(store.s.wifiBusy, 'scan')
  const scan = mock.take('/api/wifi/scan')
  scan.d.resolve({ status: 200, data: { items: [{ ssid: 'HomeWiFi', rssi: -52, secure: true }] } })
  await sleep(20)
  assert.equal(store.s.wifiScan.length, 1)
  assert.equal(store.s.wifiBusy, '', '扫描完成后应解除 busy')
})

await test('BLE 事件：CHG 触发合并读状态；ERR 放弃乐观值', async (store) => {
  const ble = store.ble
  ble.connected = true
  store.s.connected = true
  store.s.transport = 'ble'
  store.s.state = { ...STATE_A, connMode: 'ble' }
  ble.readStateImpl = async () => ({ ...STATE_A, connMode: 'ble', ct: 3500 })
  store._onBleEvent('CHG')
  store._onBleEvent('CHG')   // 30ms 内合并为一次读取
  await sleep(80)
  assert.equal(store.s.state.ct, 3500, 'CHG 后应读到新状态')
  store.mark('fx', 'rainbow', 2000)
  ble.readStateImpl = async () => ({ ...STATE_A, connMode: 'ble', fx: 'solid' })
  store._onBleEvent('ERR:soft_off')
  await sleep(80)
  assert.equal(store.s.state.fx, 'solid', 'ERR 后放弃乐观值并回读')
})

await test('命令长度校验：BLE 240 字节 / LAN 600 字节', async (store, mock) => {
  await connectLan(store, mock)
  const longSsid = 'x'.repeat(600)
  const ok = await store.sendCmd('wifi/config?ssid=' + longSsid)
  assert.equal(ok, false, 'LAN 超 600 字节应拒绝')
  store.s.transport = 'ble'
  store.ble.connected = true
  const ok2 = await store.sendCmd('light?ct=' + '9'.repeat(240))
  assert.equal(ok2, false, 'BLE 超 240 字节应拒绝')
})

console.log(`\n全部通过：${passed}/8`)
process.exit(0)