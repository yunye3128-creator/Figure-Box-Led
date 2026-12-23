/**
 * WiFi 模式传输通道：局域网/AP HTTP + UDP 8766 发现。
 * 对应桌面后端 ble_panel.py 的 LAN 部分。HTTP 用 uni.request；
 * UDP 广播发现在 App-Android 上用 Native.js（java.net.DatagramSocket）实现，
 * 接收窗口切成小片（每片 ≤15ms 阻塞），避免卡住 UI 线程。
 *
 * 协议见 docs/api.md：广播 SHOWBOX_DISCOVER → 设备单播回复一行 JSON。
 * 非 App 平台（H5 预览）无法发 UDP，发现返回空，可用手动 IP 直连。
 */
import {
  DISCOVERY_PORT, DISCOVERY_MAGIC, LAN_DISCOVERY_MS, HTTP_TIMEOUT_MS,
  makeLanId, lanLabel, arrayBufferToUtf8,
} from './protocol.js'
import { isAppAndroid } from './permissions.js'

/** GET JSON，返回 {status, data}；网络层失败 reject（与桌面 _lan_fetch 语义一致） */
export function httpJson(host, port, path, timeout = HTTP_TIMEOUT_MS) {
  return new Promise((resolve, reject) => {
    uni.request({
      url: 'http://' + host + ':' + port + path,
      method: 'GET',
      timeout,
      dataType: 'json',
      success: (res) => {
        let data = res.data
        if (typeof data === 'string') {
          try { data = JSON.parse(data) } catch (e) { data = {} }
        }
        resolve({ status: res.statusCode, data: data || {} })
      },
      fail: (err) => reject(new Error((err && err.errMsg) || 'network error')),
    })
  })
}

export function getNetworkType() {
  return new Promise((resolve) => {
    uni.getNetworkType({
      success: (res) => resolve(res.networkType),
      fail: () => resolve('unknown'),
    })
  })
}

function sleep(ms) { return new Promise((r) => setTimeout(r, ms)) }

/** Java signed byte[] → Uint8Array（Native.js 把 byte[] 映射为 JS 数组） */
function javaBytesToU8(arr) {
  const n = arr.length
  const out = new Uint8Array(n)
  for (let i = 0; i < n; i++) out[i] = arr[i] & 0xff
  return out
}

/** 由 WifiManager 读取本机 IP/掩码，计算子网定向广播地址（替代桌面 ipconfig 解析） */
function subnetBroadcasts() {
  const targets = []
  try {
    const ctx = plus.android.runtimeMainActivity()
    const wm = ctx.getSystemService('wifi')
    plus.android.importClass(wm)
    const info = wm.getConnectionInfo()
    plus.android.importClass(info)
    const ipInt = info.getIpAddress() // 小端序 int
    if (!ipInt) return targets
    const dhcp = wm.getDhcpInfo()
    plus.android.importClass(dhcp)
    const maskInt = plus.android.getAttribute(dhcp, 'netmask')
    const toBytes = (v) => [v & 0xff, (v >> 8) & 0xff, (v >> 16) & 0xff, (v >> 24) & 0xff]
    const ip = toBytes(ipInt)
    if (ip[0] === 127 || ip[0] === 0) return targets
    if (maskInt) {
      const mask = toBytes(maskInt)
      const bcast = ip.map((b, i) => b | (~mask[i] & 0xff))
      targets.push(bcast.join('.'))
    }
    targets.push(ip.slice(0, 3).concat([255]).join('.'))
  } catch (e) { /* 无 WiFi 信息时仅用通用广播地址 */ }
  return targets
}

/**
 * UDP 发现。返回与桌面后端一致的 lan 设备条目。
 * 安卓上广播发送/接收需要 MulticastLock（CHANGE_WIFI_STATE 为安装期权限）。
 */
export async function discover(timeoutMs = LAN_DISCOVERY_MS) {
  if (!isAppAndroid()) return []
  const net = await getNetworkType()
  if (net !== 'wifi') return []

  let socket = null
  let lock = null
  try {
    const DatagramSocket = plus.android.importClass('java.net.DatagramSocket')
    const DatagramPacket = plus.android.importClass('java.net.DatagramPacket')
    const InetAddress = plus.android.importClass('java.net.InetAddress')
    const JString = plus.android.importClass('java.lang.String')

    const ctx = plus.android.runtimeMainActivity()
    const wm = ctx.getSystemService('wifi')
    plus.android.importClass(wm)
    try {
      lock = wm.createMulticastLock('showbox-discover')
      plus.android.importClass(lock)
      lock.setReferenceCounted(false)
      lock.acquire()
    } catch (e) { lock = null }

    socket = new DatagramSocket()
    socket.setBroadcast(true)
    socket.setSoTimeout(15)

    const payload = new JString(DISCOVERY_MAGIC).getBytes()
    const targets = ['255.255.255.255', '192.168.4.1', '192.168.4.255']
      .concat(subnetBroadcasts())
      .filter((t, i, a) => a.indexOf(t) === i)

    const sendAll = () => {
      for (const t of targets) {
        try {
          const addr = InetAddress.getByName(t)
          const pkt = new DatagramPacket(payload, payload.length, addr, DISCOVERY_PORT)
          socket.send(pkt)
        } catch (e) { /* 单个目标失败不影响其它 */ }
      }
    }

    sendAll()
    const deadline = Date.now() + timeoutMs
    let nextResend = Date.now() + 500
    const seen = new Map()
    const buf = new Array(1024).fill(0)

    while (Date.now() < deadline) {
      if (Date.now() >= nextResend) {
        sendAll()
        nextResend = Date.now() + 700
      }
      for (let i = 0; i < 4; i++) {
        try {
          const rp = new DatagramPacket(buf, buf.length)
          socket.receive(rp)
          const len = rp.getLength()
          const from = rp.getAddress().getHostAddress()
          const text = arrayBufferToUtf8(javaBytesToU8(rp.getData()).slice(0, len).buffer)
          let obj
          try { obj = JSON.parse(text) } catch (e) { continue }
          if (!obj || obj.showbox !== 1) continue
          let ip = String(obj.ip || from).trim()
          if (!ip || ip === '0.0.0.0') ip = from
          const port = parseInt(obj.port, 10) || 80
          const key = ip + ':' + port
          if (seen.has(key)) continue
          const devId = String(obj.id || 'ShowBox')
          const apActive = !!(obj.apIp || obj.provisioning)
          seen.set(key, {
            id: makeLanId(ip, port),
            name: devId,
            address: ip,
            port,
            transport: 'lan',
            connMode: 'wifi',
            label: lanLabel(devId, ip, apActive),
          })
        } catch (e) {
          break // SocketTimeout：本片暂无更多应答
        }
      }
      await sleep(40)
    }
    return [...seen.values()]
  } catch (e) {
    return []
  } finally {
    try { if (socket) socket.close() } catch (e) { /* 忽略 */ }
    try { if (lock) lock.release() } catch (e) { /* 忽略 */ }
  }
}