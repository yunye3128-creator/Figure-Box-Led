/**
 * ShowBox 协议常量与纯工具函数。
 * 与固件 v2.2.0 对齐：BLE GATT UUID / 命令语法 / UDP 发现 / HTTP API 均不变，
 * 参见 docs/ble.md 与 docs/api.md。本文件不依赖任何平台 API，可在 Node 中单测。
 */

export const BLE_PREFIX = 'ShowBox-BLE-'
export const SERVICE_UUID = '6f1a0000-7b3c-4d2e-9a10-53484f57424f'
export const COMMAND_UUID = '6f1a0001-7b3c-4d2e-9a10-53484f57424f'
export const STATE_UUID = '6f1a0002-7b3c-4d2e-9a10-53484f57424f'
export const EVENT_UUID = '6f1a0003-7b3c-4d2e-9a10-53484f57424f'

export const DISCOVERY_PORT = 8766
export const DISCOVERY_MAGIC = 'SHOWBOX_DISCOVER'
export const CMD_MAX_BLE = 240
export const CMD_MAX_LAN = 600
export const BLE_SCAN_MS = 5000
export const LAN_DISCOVERY_MS = 1600
export const HTTP_TIMEOUT_MS = 2500
export const LAN_POLL_MS = 450
export const WIFI_POLL_MS = 1000
export const WIFI_SCAN_TIMEOUT_MS = 15000
export const LIGHT_DEBOUNCE_MS = 140
export const AUTO_RESCAN_MS = 12000
export const MAX_LOG = 120

export const FX_LABELS = {
  off: '关闭', rainbow: '彩虹', breathe: '呼吸', breathe_color: '呼吸变色',
  solid: '常亮', wipe: '跑点', manual: '手动像素',
}
export const FX_ORDER = ['off', 'rainbow', 'breathe', 'breathe_color', 'solid', 'wipe', 'manual']
export const SSM_LABELS = ['状态', '时间', '轮换', '息屏']
export const TT_LABELS = { stop: '停止', cw: '正转', ccw: '反转' }
export const SCR_TO_OPTIONS = [5, 10, 15, 20, 30, 45, 60, 120, 255]
export const CT_PRESETS = [
  { k: 2700, label: '暖光' },
  { k: 4000, label: '中性' },
  { k: 6500, label: '冷光' },
]
export const SWATCHES = ['#FFFFFF', '#FFE7C2', '#FFB020', '#38BDF8', '#A78BFA', '#F472B6', '#22C55E']

/** 乐观保持的状态键（与 panel.html HOLD_KEYS 一致） */
export const HOLD_KEYS = ['ct', 'b', 'wb', 'fx', 'cctOn', 'wsOn', 'hex', 'bs', 'scOn', 'scs', 'tt', 'softOff', 'ssm', 'scrTo']

export function clamp(v, lo, hi) {
  return Math.max(lo, Math.min(hi, v))
}

export function hexToRgb(hex) {
  const h = String(hex || '#FFFFFF').replace('#', '')
  return {
    r: parseInt(h.slice(0, 2), 16) || 0,
    g: parseInt(h.slice(2, 4), 16) || 0,
    b: parseInt(h.slice(4, 6), 16) || 0,
  }
}

export function rgbToHex(r, g, b) {
  const h = (v) => clamp(parseInt(v, 10) || 0, 0, 255).toString(16).padStart(2, '0').toUpperCase()
  return '#' + h(r) + h(g) + h(b)
}

/** UTF-8 编码为 ArrayBuffer（BLE 写入用；不依赖 TextEncoder，兼容旧 WebView） */
export function utf8ToArrayBuffer(str) {
  const bytes = []
  for (let i = 0; i < str.length; i++) {
    let c = str.charCodeAt(i)
    if (c < 0x80) {
      bytes.push(c)
    } else if (c < 0x800) {
      bytes.push(0xc0 | (c >> 6), 0x80 | (c & 0x3f))
    } else if (c >= 0xd800 && c <= 0xdbff && i + 1 < str.length) {
      const c2 = str.charCodeAt(i + 1)
      if (c2 >= 0xdc00 && c2 <= 0xdfff) {
        const cp = 0x10000 + ((c - 0xd800) << 10) + (c2 - 0xdc00)
        bytes.push(0xf0 | (cp >> 18), 0x80 | ((cp >> 12) & 0x3f), 0x80 | ((cp >> 6) & 0x3f), 0x80 | (cp & 0x3f))
        i++
      } else {
        bytes.push(0xe0 | (c >> 12), 0x80 | ((c >> 6) & 0x3f), 0x80 | (c & 0x3f))
      }
    } else {
      bytes.push(0xe0 | (c >> 12), 0x80 | ((c >> 6) & 0x3f), 0x80 | (c & 0x3f))
    }
  }
  return new Uint8Array(bytes).buffer
}

/** ArrayBuffer → UTF-8 字符串（BLE 通知/读取用） */
export function arrayBufferToUtf8(buf) {
  const a = new Uint8Array(buf)
  let out = ''
  let i = 0
  while (i < a.length) {
    const b = a[i]
    let cp
    if (b < 0x80) { cp = b; i += 1 }
    else if (b < 0xe0) { cp = ((b & 0x1f) << 6) | (a[i + 1] & 0x3f); i += 2 }
    else if (b < 0xf0) { cp = ((b & 0x0f) << 12) | ((a[i + 1] & 0x3f) << 6) | (a[i + 2] & 0x3f); i += 3 }
    else { cp = ((b & 0x07) << 18) | ((a[i + 1] & 0x3f) << 12) | ((a[i + 2] & 0x3f) << 6) | (a[i + 3] & 0x3f); i += 4 }
    if (cp > 0xffff) {
      cp -= 0x10000
      out += String.fromCharCode(0xd800 + (cp >> 10), 0xdc00 + (cp & 0x3ff))
    } else {
      out += String.fromCharCode(cp)
    }
  }
  return out
}

export function utf8ByteLength(str) {
  return new Uint8Array(utf8ToArrayBuffer(str)).length
}

/** 规范化手动输入的主机地址（兼容旧 App：可带 http:// 前缀与端口） */
export function normalizeHost(input) {
  let s = String(input || '').trim()
  if (!s) return ''
  s = s.replace(/^https?:\/\//i, '').replace(/\/.*$/, '').replace(/\s+/g, '')
  return s
}

export function isValidHost(host) {
  const m = String(host || '').match(/^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})(?::(\d{1,5}))?$/)
  if (!m) return false
  const a = [m[1], m[2], m[3], m[4]].map((x) => parseInt(x, 10))
  if (a.some((x) => isNaN(x) || x < 0 || x > 255)) return false
  if (m[5]) {
    const p = parseInt(m[5], 10)
    if (isNaN(p) || p < 1 || p > 65535) return false
  }
  return true
}

export function parseLanTarget(value) {
  const v = String(value || '').trim()
  if (v.includes(':')) {
    const idx = v.lastIndexOf(':')
    const host = v.slice(0, idx)
    const port = parseInt(v.slice(idx + 1), 10)
    return { host, port: isNaN(port) ? 80 : port }
  }
  return { host: v, port: 80 }
}

/** 设备 id 约定与桌面后端一致：ble:<MAC> / lan:<ip>:<port> */
export function makeBleId(address) { return 'ble:' + address }
export function makeLanId(host, port) { return 'lan:' + host + ':' + port }

export function bleLabel(name, address) {
  return name + ' (' + address + ') · 蓝牙模式'
}
export function lanLabel(name, host, apHotspot) {
  return name + ' (' + host + ') · ' + (apHotspot ? 'WiFi 模式 · AP 热点' : 'WiFi 模式 · 局域网')
}