/**
 * BLE 传输通道（uni-app BLE API，App-Android）。
 * 对应桌面后端 ble_panel.py 的 bleak 部分：扫描 ShowBox-BLE-*、3 次重试连接、
 * 订阅 Event 通知、Command 带响应写、State 读取（长读取由安卓 BLE 栈自动分片）。
 *
 * GATT 契约见 docs/ble.md：
 *   Service 6f1a0000-… / Command 6f1a0001(Write) / State 6f1a0002(Read) / Event 6f1a0003(Notify)
 */
import {
  BLE_PREFIX, SERVICE_UUID, COMMAND_UUID, STATE_UUID, EVENT_UUID,
  BLE_SCAN_MS, utf8ToArrayBuffer, arrayBufferToUtf8, makeBleId, bleLabel,
} from './protocol.js'
import { ensureBlePermissions } from './permissions.js'

const norm = (u) => String(u || '').toLowerCase()

function callApi(fn, opts = {}) {
  return new Promise((resolve, reject) => {
    fn({
      ...opts,
      success: (res) => resolve(res),
      fail: (err) => reject(new Error((err && err.errMsg) || 'ble api failed')),
    })
  })
}

export class BleTransport {
  constructor() {
    this.deviceId = null
    this.serviceId = null
    this.connected = false
    this.onEvent = null          // (msg:string) => void
    this.onDisconnected = null   // () => void
    this.onAdapterDown = null    // () => void  系统蓝牙被关闭
    this._readWaiter = null
    this._listenersReady = false
    this._deviceListenerReady = false
    this._foundHandler = null
    this.lastScanStats = { total: 0, showbox: 0 }
  }

  /**
   * App 端没有 uni.offBluetoothDeviceFound（uni-app-plus 运行时未实现该 API，
   * plus.bluetooth 也没有对应的 off 方法）。因此设备发现监听只能注册一次：
   * 用固定的转发函数，每次扫描通过 _foundHandler 切换处理逻辑。
   * 若每次扫描都 on + off，App 端会在 off 处抛 TypeError，导致扫描结果被丢弃。
   */
  _ensureDeviceFoundListener() {
    if (this._deviceListenerReady || typeof uni === 'undefined') return
    if (typeof uni.onBluetoothDeviceFound !== 'function') return
    this._deviceListenerReady = true
    uni.onBluetoothDeviceFound((res) => {
      if (this._foundHandler) this._foundHandler(res)
    })
  }

  _ensureListeners() {
    if (this._listenersReady || typeof uni === 'undefined') return
    this._listenersReady = true
    uni.onBLECharacteristicValueChange((res) => {
      if (!this.deviceId || res.deviceId !== this.deviceId) return
      const cid = norm(res.characteristicId)
      const text = arrayBufferToUtf8(res.value)
      if (cid === norm(EVENT_UUID)) {
        const msg = text.trim()
        if (msg && this.onEvent) this.onEvent(msg)
      } else if (cid === norm(STATE_UUID) && this._readWaiter) {
        const w = this._readWaiter
        this._readWaiter = null
        clearTimeout(w.timer)
        try {
          w.resolve(JSON.parse(text))
        } catch (e) {
          w.reject(new Error('state json parse failed'))
        }
      }
    })
    uni.onBLEConnectionStateChange((res) => {
      if (this.deviceId && res.deviceId === this.deviceId && !res.connected) {
        this.connected = false
        if (this.onDisconnected) this.onDisconnected()
      }
    })
    uni.onBluetoothAdapterStateChange((res) => {
      if (!res.available) {
        this.connected = false
        if (this.onAdapterDown) this.onAdapterDown()
      }
    })
  }

  /** 扫描 BLE 模式设备，返回与桌面后端一致的设备条目 */
  async scan(timeoutMs = BLE_SCAN_MS) {
    const perm = await ensureBlePermissions()
    if (!perm.ok) {
      const err = new Error(perm.message)
      err.permReason = perm.reason
      throw err
    }
    this._ensureListeners()
    await callApi(uni.openBluetoothAdapter)
    this._ensureDeviceFoundListener()
    const found = new Map()
    const seenAll = new Set()
    const prefix = BLE_PREFIX.toUpperCase()
    const consume = (res) => {
      // App 端 plus.bluetooth 回调为 { devices: [...] }；这里同时兼容数组形式
      const list = Array.isArray(res) ? res : ((res && res.devices) || [])
      for (const d of list) {
        if (d.deviceId) seenAll.add(d.deviceId)
        const name = d.name || d.localName || ''
        const upper = name.toUpperCase()
        const matchName = upper.startsWith(prefix) || upper.includes('SHOWBOX-BLE')
        const uuids = (d.advertisServiceUUIDs || []).map((u) => String(u).toLowerCase())
        const matchUuid = uuids.some((u) => u.includes('6f1a0000'))
        if ((matchName || matchUuid) && !found.has(d.deviceId)) {
          const dispName = name || 'ShowBox-BLE'
          found.set(d.deviceId, {
            id: makeBleId(d.deviceId),
            name: dispName,
            address: d.deviceId,
            transport: 'ble',
            connMode: 'ble',
            label: bleLabel(dispName, d.deviceId),
            rssi: d.RSSI,
          })
        }
      }
    }
    this._foundHandler = consume
    try {
      // allowDuplicatesKey:true 持续上报（更易拿到扫描响应里的设备名）；powerLevel:high 加快发现
      await callApi(uni.startBluetoothDevicesDiscovery, { allowDuplicatesKey: true, interval: 0, powerLevel: 'high' })
      await new Promise((r) => setTimeout(r, timeoutMs))
      // 兜底：部分机型事件可能漏报/延迟，主动取一次当前已发现的设备列表
      try {
        const list = await callApi(uni.getBluetoothDevices)
        consume(list)
      } catch (e) { /* 忽略 */ }
    } finally {
      this._foundHandler = null
      try { await callApi(uni.stopBluetoothDevicesDiscovery) } catch (e) { /* 忽略 */ }
    }
    this.lastScanStats = { total: seenAll.size, showbox: found.size }
    const items = [...found.values()]
    items.sort((a, b) => a.name.localeCompare(b.name))
    return items
  }

  /**
   * 连接并订阅 Event。3 次重试（对应桌面后端 WinRT 偶发首连断开的重试策略，
   * 安卓部分机型首连同样可能 133 错误）。isCancelled() 用于丢弃过期连接。
   */
  async connect(address, isCancelled = () => false) {
    this._ensureListeners()
    await callApi(uni.openBluetoothAdapter)
    let lastErr = null
    for (let attempt = 0; attempt < 3; attempt++) {
      if (isCancelled()) return false
      try {
        await callApi(uni.createBLEConnection, { deviceId: address, timeout: 15000 })
        if (isCancelled()) { await this._closeDevice(address); return false }
        const svcRes = await callApi(uni.getBLEDeviceServices, { deviceId: address })
        const svc = (svcRes.services || []).find((s) => norm(s.uuid) === norm(SERVICE_UUID))
        if (!svc) throw new Error('ShowBox GATT service not found')
        const chrRes = await callApi(uni.getBLEDeviceCharacteristics, { deviceId: address, serviceId: svc.uuid })
        const chars = chrRes.characteristics || []
        const has = (uuid) => chars.some((c) => norm(c.uuid) === norm(uuid))
        if (!has(COMMAND_UUID) || !has(STATE_UUID) || !has(EVENT_UUID)) {
          throw new Error('ShowBox characteristics missing')
        }
        this.deviceId = address
        this.serviceId = svc.uuid
        // MTU 247：状态 JSON 约 260+ B，协商后长读取更快；失败不致命（栈自动分片）
        try { await callApi(uni.setBLEMTU, { deviceId: address, mtu: 247 }) } catch (e) { /* 部分机型不支持 */ }
        await callApi(uni.notifyBLECharacteristicValueChange, {
          deviceId: address, serviceId: svc.uuid, characteristicId: EVENT_UUID, state: true,
        })
        if (isCancelled()) { await this._closeDevice(address); return false }
        this.connected = true
        return true
      } catch (e) {
        lastErr = e
        await this._closeDevice(address)
        if (isCancelled()) return false
        if (attempt < 2) await new Promise((r) => setTimeout(r, 1000))
      }
    }
    throw lastErr || new Error('ble connect failed')
  }

  async _closeDevice(address) {
    try { await callApi(uni.closeBLEConnection, { deviceId: address }) } catch (e) { /* 忽略 */ }
  }

  /** 写入 ASCII 命令（带响应写，最长 240 字节由调用方校验） */
  async send(cmd) {
    if (!this.connected || !this.deviceId) throw new Error('not connected')
    await callApi(uni.writeBLECharacteristicValue, {
      deviceId: this.deviceId,
      serviceId: this.serviceId,
      characteristicId: COMMAND_UUID,
      value: utf8ToArrayBuffer(cmd),
      writeType: 'write',
    })
  }

  /** 读取 State 特征（读结果经 onBLECharacteristicValueChange 回调返回） */
  readState(timeoutMs = 4000) {
    if (!this.connected || !this.deviceId) return Promise.reject(new Error('not connected'))
    return new Promise((resolve, reject) => {
      if (this._readWaiter) {
        clearTimeout(this._readWaiter.timer)
        this._readWaiter.reject(new Error('superseded'))
      }
      const timer = setTimeout(() => {
        this._readWaiter = null
        reject(new Error('state read timeout'))
      }, timeoutMs)
      this._readWaiter = { resolve, reject, timer }
      callApi(uni.readBLECharacteristicValue, {
        deviceId: this.deviceId, serviceId: this.serviceId, characteristicId: STATE_UUID,
      }).catch((e) => {
        if (this._readWaiter && this._readWaiter.timer === timer) {
          this._readWaiter = null
          clearTimeout(timer)
          reject(e)
        }
      })
    })
  }

  async disconnect() {
    const id = this.deviceId
    const svc = this.serviceId
    this.deviceId = null
    this.serviceId = null
    this.connected = false
    if (this._readWaiter) {
      clearTimeout(this._readWaiter.timer)
      this._readWaiter.reject(new Error('disconnected'))
      this._readWaiter = null
    }
    if (id) {
      try {
        await callApi(uni.notifyBLECharacteristicValueChange, {
          deviceId: id, serviceId: svc || SERVICE_UUID, characteristicId: EVENT_UUID, state: false,
        })
      } catch (e) { /* 忽略 */ }
      await this._closeDevice(id)
    }
  }
}