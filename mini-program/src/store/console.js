/**
 * ShowBox 控制台状态仓库（Vue reactive 单例）。
 *
 * 移植自桌面控制台的两层逻辑，业务语义保持一致：
 * - tools/ble_panel.py Worker：BLE/LAN 双通道、扫描合并、LAN 0.45s 轮询 + 1s WiFi 状态、
 *   wifi/scan 期间暂停轮询（15s 超时）、3 次失败判掉线、状态代际守卫（_state_gen）、
 *   自动连接优先局域网、12s 空闲重扫；
 * - tools/panel.html：乐观 hold（滑块 500ms / 离散 2s / 软关机 3s / 颜色与预设 1.5s）、
 *   设备确认即释放、ERR 即放弃乐观值并回读、140ms 灯光防抖合并。
 *
 * 安卓适配：App 退后台 pause() 停轮询（BLE 连接由系统维持），回前台 resume() 刷新/重连。
 */
import { reactive } from 'vue'
import * as P from '../utils/protocol.js'
import { BleTransport } from '../utils/ble.js'
import { httpJson as lanHttp, discover as lanDiscover } from '../utils/lan.js'
import { ensureBlePermissions, hasBlePermissions, isAppAndroid } from '../utils/permissions.js'

const now = () => Date.now()

function toast(title, icon = 'none') {
  if (typeof uni !== 'undefined') uni.showToast({ title, icon, duration: 2200 })
}

function storageGet(key, fallback) {
  try {
    if (typeof uni === 'undefined') return fallback
    const v = uni.getStorageSync(key)
    return v === '' || v === undefined || v === null ? fallback : v
  } catch (e) { return fallback }
}
function storageSet(key, value) {
  try { if (typeof uni !== 'undefined') uni.setStorageSync(key, value) } catch (e) { /* 忽略 */ }
}

export class ConsoleStore {
  constructor(deps = {}) {
    this.ble = deps.ble || new BleTransport()
    this.httpJson = deps.httpJson || lanHttp
    this.discover = deps.discover || lanDiscover

    this.s = reactive({
      connected: false,
      connecting: false,
      scanning: false,
      transport: null,          // 'ble' | 'lan'
      device: null,
      devices: [],
      scanId: 0,
      state: null,              // 显示状态（含乐观值）
      wifiScan: null,
      wifiScanId: 0,
      wifiStatus: null,
      logs: [],
      lastError: '',
      autoConnect: storageGet('sb_auto', true),
      keepAwake: storageGet('sb_awake', true),
      selectedId: '',
      manualHost: storageGet('sb_host', ''),
      wifiBusy: '',             // '' | 'scan' | 'config'
      paused: false,
      bleSupported: isAppAndroid(),
      blePermGranted: false,
      permMessage: '',
      scanStats: { total: 0, showbox: 0 },
    })

    // ---- 内部（非响应式） ----
    this._logId = 0
    this._holdUntil = {}
    this._pendingLight = {}
    this._lightTimer = null
    this._gen = 0               // 状态代际（LAN 竞态守卫）
    this._seq = 0               // 连接序号（丢弃过期连接）
    this._lanHost = null
    this._lanPort = 80
    this._lanConnected = false
    this._lanBusy = false
    this._failCount = 0
    this._lastWifiPoll = 0
    this._pollTimer = null
    this._autoTimer = null
    this._wifiBusyTimer = null
    this._refreshScheduled = false
    this._lastAutoScanAt = 0
    this._initialized = false

    this.ble.onEvent = (msg) => this._onBleEvent(msg)
    this.ble.onDisconnected = () => this._onBleLost('BLE disconnected')
    this.ble.onAdapterDown = () => this._onBleLost('系统蓝牙已关闭')
  }

  // ================= 日志 =================
  log(text) {
    this._logId += 1
    const d = new Date()
    const t = [d.getHours(), d.getMinutes(), d.getSeconds()].map((x) => String(x).padStart(2, '0')).join(':')
    this.s.logs.push({ id: this._logId, t, text })
    if (this.s.logs.length > P.MAX_LOG) this.s.logs.splice(0, this.s.logs.length - P.MAX_LOG)
  }
  clearLogs() { this.s.logs = [] }

  // ================= 连接状态 =================
  _setConnection(connected, { connecting = false, device = null, transport = null, error = null } = {}) {
    this.s.connected = connected
    this.s.connecting = connecting
    if (device) this.s.device = device
    else if (!connected && !connecting) this.s.device = null
    if (transport) this.s.transport = transport
    else if (!connected && !connecting) this.s.transport = null
    if (!connected && !connecting) {
      this.s.wifiScan = null
      this.s.wifiStatus = null
      this.s.wifiBusy = ''
      clearTimeout(this._wifiBusyTimer)
    }
    if (error) this.s.lastError = error
    this._applyKeepAwake()
  }

  // ================= 乐观更新（移植 panel.html） =================
  held(key) { return now() < (this._holdUntil[key] || 0) }
  hold(key, ms) { this._holdUntil[key] = now() + (ms || 450) }
  mark(key, value, ms) {
    if (this.s.state) this.s.state[key] = value
    this.hold(key, ms || 500)
  }
  mergeState(newState) {
    if (!newState) { this.s.state = null; return }
    const out = Object.assign({}, newState)
    const prev = this.s.state
    if (prev) {
      P.HOLD_KEYS.forEach((k) => {
        if (this.held(k) && prev[k] !== undefined) {
          if (newState[k] === prev[k]) {
            delete this._holdUntil[k]   // 设备确认乐观值：提前释放
          } else {
            out[k] = prev[k]            // 尚未确认：继续显示乐观值，避免回退
          }
        }
      })
    }
    this.s.state = out
  }
  applyState(newState) { this.mergeState(newState) }

  _abandonHold() {
    this._holdUntil = {}
    this.refresh()
  }
  _noteDeviceErr() {
    if (P.HOLD_KEYS.some((k) => this.held(k))) this._abandonHold()
  }

  // ================= 灯光防抖 =================
  queueLight(patch) {
    Object.assign(this._pendingLight, patch)
    if (!this._lightTimer) this._lightTimer = setTimeout(() => this.flushLight(), P.LIGHT_DEBOUNCE_MS)
  }
  flushLight() {
    clearTimeout(this._lightTimer)
    this._lightTimer = null
    const keys = Object.keys(this._pendingLight)
    if (!keys.length) return
    const query = keys.map((k) => k + '=' + encodeURIComponent(this._pendingLight[k])).join('&')
    this._pendingLight = {}
    this.sendCmd('light?' + query)
  }

  // ================= 命令下发 =================
  async sendCmd(cmd) {
    if (!this.s.connected) {
      toast('请先连接设备')
      return false
    }
    const limit = this.s.transport === 'ble' ? P.CMD_MAX_BLE : P.CMD_MAX_LAN
    if (P.utf8ByteLength(cmd) > limit) {
      toast('命令超过 ' + limit + ' 字节上限')
      return false
    }
    if (this.s.transport === 'ble') {
      try {
        await this.ble.send(cmd)
        this.log('-> ' + cmd)
        return true
      } catch (e) {
        this.log('send failed: ' + e.message)
        this._abandonHold()
        toast('发送失败：' + e.message)
        return false
      }
    }
    if (this.s.transport === 'lan') {
      this._lanSend(cmd)
      return true
    }
    return false
  }

  /** 移植 _lan_send：代际守卫 + wifi/scan 暂停轮询 + 错误回读 */
  async _lanSend(cmd) {
    cmd = String(cmd).trim()
    const host = this._lanHost
    const port = this._lanPort
    if (!host || !this._lanConnected) {
      this.log('not connected: ' + cmd)
      return
    }
    this.log('-> ' + cmd)
    let [path, query] = cmd.split('?')
    path = path.replace(/^\//, '').replace(/^api\//, '')
    query = query || ''

    if (path === 'ping') { this.log('<- OK ping'); return }
    if (path === 'status') { await this._lanRefreshOnce(); this.log('<- OK status'); return }

    const target = '/api/' + path + (query ? '?' + query : '')
    const timeout = path === 'wifi/scan' ? P.WIFI_SCAN_TIMEOUT_MS : P.HTTP_TIMEOUT_MS
    this._lanBusy = true
    this._gen += 1
    const cmdGen = this._gen
    let res
    try {
      res = await this.httpJson(host, port, target, timeout)
    } catch (e) {
      this._lanBusy = false
      this.log('send failed: ' + e.message)
      this.log('<- ERR:io')
      this._noteDeviceErr()
      return
    }
    this._lanBusy = false
    const data = res.data || {}

    if (res.status !== 200) {
      this.log('<- ERR:' + (data.error || 'http_' + res.status))
      this._noteDeviceErr()
      if (path.startsWith('wifi/')) this._clearWifiBusy()
      return
    }

    if (path === 'wifi/scan') {
      this.s.wifiScan = data.items || []
      this.s.wifiScanId += 1
      this.log('<- OK wifi/scan')
      this._clearWifiBusy()
      return
    }
    if (path === 'wifi/config' || path === 'wifi/forget') {
      this.log('<- OK ' + path)
      this._clearWifiBusy()
      try {
        const ws = await this.httpJson(host, port, '/api/wifi/status', 1500)
        if (ws.status === 200 && this._lanConnected) this.s.wifiStatus = ws.data
      } catch (e) { /* 忽略 */ }
      return
    }
    if (path === 'wifi/status') {
      this.s.wifiStatus = data
      this.log('<- OK wifi/status')
      return
    }

    this.log('<- OK ' + path)
    if (data && ('ct' in data || 'fx' in data || 'softOff' in data)) {
      if (cmdGen === this._gen) this.applyState(data)
    }
  }

  // ================= 刷新 / 轮询 =================
  refresh() {
    if (!this.s.connected) return false
    if (this.s.transport === 'lan' && this._lanConnected) {
      this._lanRefreshOnce()
      return true
    }
    if (this.s.transport === 'ble' && this.ble.connected) {
      this._bleReadState()
      return true
    }
    return false
  }

  async _bleReadState({ attempts = 1, delayMs = 0, timeoutMs } = {}) {
    let lastErr = null
    for (let i = 0; i < attempts; i++) {
      try {
        const data = await this.ble.readState(timeoutMs)
        if (this.ble.connected) {
          this.applyState(data)
          return true
        }
        return false
      } catch (e) {
        lastErr = e
        const msg = e && e.message
        if (msg === 'superseded' || msg === 'disconnected' || !this.ble.connected) return false
      }
      if (i + 1 < attempts) await new Promise((r) => setTimeout(r, delayMs))
    }
    if (lastErr && this.ble.connected && lastErr.message !== 'superseded' && lastErr.message !== 'disconnected') {
      this.log('state read failed: ' + lastErr.message)
    }
    return false
  }

  async _lanRefreshOnce() {
    const host = this._lanHost
    const port = this._lanPort
    if (!host || !this._lanConnected) return
    try {
      const gen = this._gen
      const res = await this.httpJson(host, port, '/api/status', P.HTTP_TIMEOUT_MS)
      if (res.status === 200 && this._lanConnected && gen === this._gen) this.applyState(res.data)
      const ws = await this.httpJson(host, port, '/api/wifi/status', 1500)
      if (ws.status === 200 && this._lanConnected) this.s.wifiStatus = ws.data
    } catch (e) {
      if (this._lanConnected) this.log('refresh failed: ' + e.message)
    }
  }

  _startLanPoll() {
    this._stopLanPoll()
    const tick = async () => {
      if (!this._lanConnected || this.s.paused) { this._pollTimer = null; return }
      if (this._lanBusy) {
        this._pollTimer = setTimeout(tick, 150)
        return
      }
      const seq = this._seq
      try {
        const gen = this._gen
        const res = await this.httpJson(this._lanHost, this._lanPort, '/api/status', 2000)
        if (seq !== this._seq || !this._lanConnected) return
        if (res.status !== 200) throw new Error('HTTP ' + res.status)
        this._failCount = 0
        if (gen === this._gen) this.applyState(res.data)
        const t = now()
        if (!this._lastWifiPoll || t - this._lastWifiPoll >= P.WIFI_POLL_MS) {
          this._lastWifiPoll = t
          try {
            const ws = await this.httpJson(this._lanHost, this._lanPort, '/api/wifi/status', 1500)
            if (seq === this._seq && ws.status === 200) this.s.wifiStatus = ws.data
          } catch (e) { /* 忽略 */ }
        }
      } catch (e) {
        if (seq !== this._seq || !this._lanConnected) return
        this._failCount += 1
        if (this._failCount >= 3) {
          this._lanConnected = false
          this._lanHost = null
          this.log('LAN connection lost: ' + e.message)
          this._setConnection(false, { error: e.message })
          this.s.state = null
          this._holdUntil = {}
          this._pollTimer = null
          if (this.s.autoConnect) setTimeout(() => this.scan(false), 800)
          return
        }
      }
      this._pollTimer = setTimeout(tick, P.LAN_POLL_MS)
    }
    this._pollTimer = setTimeout(tick, P.LAN_POLL_MS)
  }

  _stopLanPoll() {
    clearTimeout(this._pollTimer)
    this._pollTimer = null
  }

  // ================= BLE 事件 =================
  _onBleEvent(msg) {
    if (!msg) return
    this.log('<- ' + msg)
    if (msg.startsWith('ERR')) this._noteDeviceErr()
    if (msg === 'CHG' || msg.startsWith('OK') || msg.startsWith('ERR')) {
      this._scheduleBleRefresh()
    }
  }
  _scheduleBleRefresh() {
    if (this._refreshScheduled) return
    this._refreshScheduled = true
    setTimeout(async () => {
      this._refreshScheduled = false
      if (this.ble.connected && !this.s.paused) await this._bleReadState()
    }, 30)
  }
  _onBleLost(reason) {
    if (this.s.transport !== 'ble') return
    this.ble.connected = false
    this.log(reason)
    this._setConnection(false)
    this.s.state = null
    this._holdUntil = {}
    if (this.s.autoConnect && !this.s.paused) setTimeout(() => this.scan(false), 1200)
  }

  // ================= 扫描 =================
  /**
   * 一次扫描同时发现两种模式的设备（BLE 5s + UDP 1.6s 并行）。
   * interactive=true（用户点扫描）时才请求蓝牙权限；自动扫描只在已授权时进行。
   */
  async scan(interactive = true) {
    if (this.s.scanning || this.s.connecting) return false
    this.s.scanning = true
    this.s.lastError = ''
    this.log('scanning devices (蓝牙模式 + WiFi 模式) ...')
    const bleTask = (async () => {
      if (this.s.transport === 'ble' && this.ble.connected) return []
      if (!this.s.bleSupported) return []
      if (!interactive && !hasBlePermissions()) return []
      try {
        const items = await this.ble.scan(P.BLE_SCAN_MS)
        this.s.blePermGranted = true
        this.s.permMessage = ''
        this.s.scanStats = this.ble.lastScanStats || { total: 0, showbox: items.length }
        return items
      } catch (e) {
        if (e.permReason) {
          this.s.blePermGranted = false
          this.s.permMessage = e.message
          if (interactive) toast(e.message)
        } else {
          // 能走到这里说明权限检查已通过；避免设备页继续显示权限引导
          this.s.blePermGranted = true
          this.s.lastError = '蓝牙扫描失败：' + e.message
          this.log('BLE scan failed: ' + e.message)
          if (interactive) toast('蓝牙扫描失败：' + e.message)
        }
        return []
      }
    })()
    const lanTask = this.discover(P.LAN_DISCOVERY_MS).catch((e) => {
      this.log('LAN scan failed: ' + e.message)
      return []
    })
    const [bleItems, lanItems] = await Promise.all([bleTask, lanTask])
    const items = []
    const seen = new Set()
    for (const it of [...lanItems, ...bleItems]) {
      if (seen.has(it.id)) continue
      seen.add(it.id)
      items.push(it)
    }
    this.s.devices = items
    this.s.scanId += 1
    this.s.scanning = false
    this._lastAutoScanAt = now()
    this.log('scan done: ' + items.length + ' device(s)')
    if (this.s.bleSupported) {
      const st = this.s.scanStats
      this.log('BLE 扫描：附近蓝牙设备 ' + (st ? st.total : 0) + ' 个，ShowBox ' + (st ? st.showbox : 0) + ' 个')
    }
    if (!items.some((d) => d.id === this.s.selectedId)) {
      this.s.selectedId = items.length ? items[0].id : ''
    }
    this._maybeAutoConnect()
    return true
  }

  _maybeAutoConnect() {
    if (!this.s.autoConnect || this.s.connected || this.s.connecting) return
    const connectables = this.s.devices.filter((d) => d.transport === 'ble' || d.transport === 'lan')
    if (!connectables.length) return
    const chosen = connectables.find((d) => d.id === this.s.selectedId) || connectables[0]
    this.connect(chosen.id)
  }

  // ================= 连接 / 断开 =================
  async connect(target) {
    this._seq += 1
    const seq = this._seq
    await this._closeCurrent()
    if (seq !== this._seq) return
    this._setConnection(false, { connecting: true })
    this.log('connecting ' + target + ' ...')
    const t = String(target || '').trim()
    if (t.startsWith('ble:')) return this._connectBle(t.slice(4), seq)
    let lanValue = null
    if (t.startsWith('lan:')) lanValue = t.slice(4)
    else if (/^\d{1,3}(\.\d{1,3}){3}(:\d{1,5})?$/.test(t)) lanValue = t
    if (lanValue) {
      const { host, port } = P.parseLanTarget(lanValue)
      return this._connectLan(host, port, seq)
    }
    this.log('connect failed: bad device id')
    this._setConnection(false, { error: 'bad device id' })
  }

  async _connectBle(address, seq) {
    const perm = await ensureBlePermissions()
    if (seq !== this._seq) return
    if (!perm.ok) {
      this.s.blePermGranted = false
      this.s.permMessage = perm.message
      this.log('connect failed: ' + perm.message)
      this._setConnection(false, { error: perm.message })
      toast(perm.message)
      return
    }
    this.s.blePermGranted = true
    try {
      const ok = await this.ble.connect(address, () => seq !== this._seq)
      if (!ok || seq !== this._seq) return
      const name = (this.s.devices.find((d) => d.address === address && d.transport === 'ble') || {}).name || 'ShowBox-BLE'
      const device = {
        id: P.makeBleId(address), name, address, transport: 'ble', connMode: 'ble',
        label: P.bleLabel(name, address),
      }
      this._setConnection(true, { device, transport: 'ble' })
      this.s.selectedId = device.id
      storageSet('sb_last', device.id)
      this.log('connected ' + name + ' (' + address + ') via BLE')
      // Android 刚建立连接/开启 notify 后，首次 GATT 读取偶发丢失；稍等再读并自动重试，
      // 否则控制页会一直置灰，直到锁屏/解锁触发 resume() 再次读取才恢复。
      await new Promise((r) => setTimeout(r, 300))
      await this._bleReadState({ attempts: 3, delayMs: 500, timeoutMs: 2000 })
    } catch (e) {
      if (seq !== this._seq) return
      this.log('connect failed: ' + e.message)
      this._setConnection(false, { error: e.message })
      toast('连接失败：' + e.message)
    }
  }

  async _connectLan(host, port, seq) {
    let res
    try {
      res = await this.httpJson(host, port, '/api/status', P.HTTP_TIMEOUT_MS)
      if (seq !== this._seq) return
      if (res.status !== 200) throw new Error('HTTP ' + res.status)
    } catch (e) {
      if (seq !== this._seq) return
      this.log('connect failed: ' + e.message)
      this._setConnection(false, { error: e.message })
      toast('连接失败：' + e.message)
      return
    }
    this._lanHost = host
    this._lanPort = port
    this._lanConnected = true
    this._failCount = 0
    this._lastWifiPoll = 0
    const apHotspot = host === '192.168.4.1'
    const device = {
      id: P.makeLanId(host, port), name: 'ShowBox', address: host, port,
      transport: 'lan', connMode: 'wifi',
      label: P.lanLabel('ShowBox', host, apHotspot),
    }
    this._setConnection(true, { device, transport: 'lan' })
    this.s.selectedId = device.id
    this.s.manualHost = port === 80 ? host : host + ':' + port
    storageSet('sb_last', device.id)
    storageSet('sb_host', this.s.manualHost)
    this.applyState(res.data)
    this.log('connected ' + host + ':' + port + ' via LAN')
    try {
      const ws = await this.httpJson(host, port, '/api/wifi/status', 1500)
      if (seq === this._seq && ws.status === 200) this.s.wifiStatus = ws.data
    } catch (e) { /* 忽略 */ }
    this._startLanPoll()
  }

  connectManual(input) {
    const host = P.normalizeHost(input)
    if (!P.isValidHost(host)) {
      toast('IP 格式不正确，请输入 IPv4（可带端口）')
      return
    }
    this.s.manualHost = host
    storageSet('sb_host', host)
    const { host: h, port } = P.parseLanTarget(host)
    this.connect(P.makeLanId(h, port))
  }

  async _closeCurrent() {
    this._stopLanPoll()
    this._lanConnected = false
    this._lanHost = null
    this._lanBusy = false
    if (this.ble.connected || this.ble.deviceId) await this.ble.disconnect()
  }

  async disconnect() {
    this._seq += 1
    await this._closeCurrent()
    this.log('disconnected')
    this._setConnection(false)
    this.s.state = null
    this._holdUntil = {}
    this._pendingLight = {}
    storageSet('sb_last', '')
  }

  // ================= WiFi 配网辅助 =================
  armWifiBusy(kind, ms) {
    this.s.wifiBusy = kind
    clearTimeout(this._wifiBusyTimer)
    this._wifiBusyTimer = setTimeout(() => {
      this.s.wifiBusy = ''
    }, ms)
  }
  _clearWifiBusy() {
    this.s.wifiBusy = ''
    clearTimeout(this._wifiBusyTimer)
  }
  wifiScanNetworks() {
    if (!this.s.connected || this.s.transport !== 'lan' || !this.s.state) return
    this.armWifiBusy('scan', P.WIFI_SCAN_TIMEOUT_MS)
    this.sendCmd('wifi/scan').then((ok) => { if (!ok) this._clearWifiBusy() })
  }
  wifiJoin(ssid, pwd) {
    if (!this.s.connected || this.s.transport !== 'lan' || !this.s.state) return false
    const s = String(ssid || '').trim()
    if (!s) { toast('请输入 WiFi 名称（SSID）'); return false }
    if (P.utf8ByteLength(s) > 32) { toast('SSID 过长（最多 32 字节）'); return false }
    if (P.utf8ByteLength(String(pwd || '')) > 64) { toast('密码过长（最多 64 字节）'); return false }
    const cmd = 'wifi/config?ssid=' + encodeURIComponent(s) + '&pwd=' + encodeURIComponent(pwd || '')
    if (cmd.length > P.CMD_MAX_LAN) { toast('SSID/密码编码后超过 600 字节上限'); return false }
    this.armWifiBusy('config', 8000)
    this.sendCmd(cmd).then((ok) => { if (!ok) this._clearWifiBusy() })
    return true
  }
  wifiForget() {
    if (!this.s.connected || this.s.transport !== 'lan' || !this.s.state) return
    this.armWifiBusy('config', 8000)
    this.sendCmd('wifi/forget').then((ok) => { if (!ok) this._clearWifiBusy() })
  }

  // ================= 生命周期 =================
  init() {
    if (this._initialized) return
    this._initialized = true
    this.s.blePermGranted = hasBlePermissions()
    const last = storageGet('sb_last', '')
    if (last && last.startsWith('lan:')) {
      this.connect(last)
    } else if (last && last.startsWith('ble:') && this.s.blePermGranted) {
      this.connect(last)
    } else {
      this.scan(false)
    }
    this._autoTimer = setInterval(() => {
      if (this.s.paused || !this.s.autoConnect) return
      if (this.s.connected || this.s.connecting || this.s.scanning) return
      if (now() - this._lastAutoScanAt > P.AUTO_RESCAN_MS) this.scan(false)
    }, 3000)
  }

  /** App 退后台：停轮询与自动重扫，立即发出积压的灯光命令；BLE 连接交由系统维持 */
  pause() {
    this.s.paused = true
    this.flushLight()
    this._stopLanPoll()
    this._applyKeepAwake()
  }

  /** App 回前台：刷新真实状态、恢复轮询；掉线则按自动连接策略重扫 */
  resume() {
    this.s.paused = false
    this.s.blePermGranted = hasBlePermissions()
    if (this.s.connected) {
      if (this.s.transport === 'lan' && this._lanConnected) {
        this._lanRefreshOnce()
        this._startLanPoll()
      } else if (this.s.transport === 'ble') {
        if (this.ble.connected) this._bleReadState()
        else this._onBleLost('BLE disconnected while background')
      }
    } else if (this.s.autoConnect) {
      this.scan(false)
    }
    this._applyKeepAwake()
  }

  setAutoConnect(v) {
    this.s.autoConnect = !!v
    storageSet('sb_auto', this.s.autoConnect)
    if (this.s.autoConnect && !this.s.connected) this._maybeAutoConnect()
  }
  setKeepAwake(v) {
    this.s.keepAwake = !!v
    storageSet('sb_awake', this.s.keepAwake)
    this._applyKeepAwake()
  }
  _applyKeepAwake() {
    if (typeof uni === 'undefined' || typeof uni.setKeepScreenOn !== 'function') return
    const on = this.s.keepAwake && this.s.connected && !this.s.paused
    try { uni.setKeepScreenOn({ keepScreenOn: on }) } catch (e) { /* H5 等平台不支持时忽略 */ }
  }

  // ================= 高层操作（供页面调用，语义同 panel.html） =================
  toggleCct() {
    if (!this.s.state) return
    const on = !this.s.state.cctOn
    this.mark('cctOn', on, 2000)
    this.sendCmd('light?cctOn=' + (on ? 1 : 0))
  }
  toggleWs() {
    if (!this.s.state) return
    const on = !this.s.state.wsOn
    this.mark('wsOn', on, 2000)
    this.sendCmd('light?wsOn=' + (on ? 1 : 0))
  }
  toggleSolidCycle() {
    if (!this.s.state) return
    const on = !this.s.state.scOn
    this.mark('scOn', on, 2000)
    this.sendCmd('light?scOn=' + (on ? 1 : 0))
  }
  setEffect(fx) {
    if (!this.s.state) return
    this.mark('fx', fx, 2000)
    this.sendCmd('effect?name=' + fx)
  }
  setTurntable(state) {
    if (!this.s.state) return
    this.mark('tt', state, 2000)
    this.sendCmd('turntable?state=' + state)
  }
  togglePower() {
    if (!this.s.state || !this.s.connected) return
    const target = this.s.state.softOff ? 'on' : 'off'
    this.mark('softOff', target === 'off', 3000)
    this.sendCmd('power?state=' + target)
  }
  setSsm(v) {
    if (!this.s.state) return
    this.mark('ssm', v, 2000)
    this.sendCmd('config?ssm=' + v)
  }
  setScrTo(v) {
    if (!this.s.state) return
    this.mark('scrTo', v, 2000)
    this.sendCmd('config?to=' + v)
  }
  applyCctPreset(k) {
    if (!this.s.state) return
    this.mark('ct', k, 1500)
    this.queueLight({ ct: k })
    this.flushLight()
  }
  applyColor(hex) {
    const h = String(hex || '#FFFFFF').toUpperCase()
    const c = P.hexToRgb(h)
    this.mark('hex', h, 1500)
    this.queueLight({ cr: c.r, cg: c.g, cb: c.b })
  }
  sceneApply(slot) {
    this.sendCmd('scene/apply?slot=' + slot).then((ok) => {
      if (ok) toast('指令已发送，结果见日志', 'success')
    })
  }
  sceneSave(slot) {
    this.sendCmd('scene/save?slot=' + slot).then((ok) => {
      if (ok) toast('指令已发送，结果见日志', 'success')
    })
  }
}

export const store = new ConsoleStore()