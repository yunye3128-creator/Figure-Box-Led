<template>
  <view class="conn-header" @click="goDevice">
    <view class="conn-left">
      <view class="dot" :class="dotClass"></view>
      <text class="conn-text">{{ connText }}</text>
    </view>
    <view class="mode-pill" :class="modeClass">{{ modeText }}</view>
  </view>
</template>

<script>
import { store } from '../store/console.js'

export default {
  name: 'ConnHeader',
  data() {
    return { store }
  },
  computed: {
    s() { return this.store.s },
    dotClass() {
      if (this.s.connected) return 'on'
      if (this.s.connecting || this.s.scanning) return 'busy'
      return ''
    },
    connText() {
      if (this.s.connected && this.s.device) {
        const via = this.s.transport === 'lan'
          ? 'WiFi · ' + this.s.device.address
          : '蓝牙 · ' + this.s.device.name
        return '已连接 · ' + via
      }
      if (this.s.connecting) return '连接中…'
      if (this.s.scanning) return '扫描中…'
      return '未连接 · 点此前往设备页'
    },
    modeClass() {
      if (!this.s.connected) return ''
      return this.s.transport === 'ble' ? 'ble' : 'wifi'
    },
    modeText() {
      if (!this.s.connected) return '远程模式：未连接'
      return this.s.transport === 'ble' ? '蓝牙模式' : 'WiFi 模式'
    },
  },
  methods: {
    goDevice() {
      if (!this.s.connected) uni.switchTab({ url: '/pages/device/device' })
    },
  },
}
</script>

<style scoped>
.conn-header {
  display: flex;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  padding: 10px 12px;
  margin-bottom: 10px;
  border-radius: 12px;
  border: 1px solid #1f2c46;
  background: linear-gradient(160deg, rgba(20, 31, 52, 0.9), rgba(11, 18, 33, 0.9));
}
.conn-left {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 8px;
  min-width: 0;
  flex: 1;
}
.dot {
  width: 9px;
  height: 9px;
  border-radius: 50%;
  background: #5f7191;
  flex: none;
}
.dot.on { background: #22c55e; box-shadow: 0 0 8px rgba(34, 197, 94, 0.8); }
.dot.busy { background: #fbbf24; animation: pulse 1s infinite; }
@keyframes pulse { 50% { opacity: 0.35; } }
.conn-text {
  font-size: 12.5px;
  color: #e9f0fc;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.mode-pill {
  flex: none;
  font-size: 11px;
  padding: 4px 10px;
  border-radius: 999px;
  border: 1px solid #2e3f63;
  background: #0d1a30;
  color: #cbd5e1;
}
.mode-pill.ble { color: #bbf7d0; border-color: rgba(34, 197, 94, 0.45); background: rgba(34, 197, 94, 0.09); }
.mode-pill.wifi { color: #bae6fd; border-color: rgba(56, 189, 248, 0.5); background: rgba(56, 189, 248, 0.1); }
</style>