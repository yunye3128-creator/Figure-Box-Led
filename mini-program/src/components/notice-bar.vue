<template>
  <view v-if="msg" class="notice">{{ msg }}</view>
</template>

<script>
import { store } from '../store/console.js'

export default {
  name: 'NoticeBar',
  data() {
    return { store }
  },
  computed: {
    s() { return this.store.s },
    msg() {
      const s = this.s
      const state = s.state
      if (!s.connected && !s.connecting) {
        if (s.scanning) return '正在扫描蓝牙模式与 WiFi 模式设备（约 5 秒）…'
        if ((s.devices || []).length) {
          return s.autoConnect
            ? '已发现设备，自动连接开启，等待接入…'
            : '已发现设备，请到「设备」页选择并连接。'
        }
        return '尚未发现设备：请到「设备」页扫描。蓝牙模式设备显示 ShowBox-BLE-*；WiFi 模式设备需手机与设备在同一局域网，或先连接设备热点 ShowBox_XXXX。'
      }
      if (s.connecting) return '正在连接设备，请稍候…'
      if (s.transport === 'lan' && state && state.provisioning && s.device && s.device.address === '192.168.4.1') {
        return '当前通过设备热点配网：成功后设备会切到家庭 WiFi 并关闭热点，请把手机 Wi-Fi 切回原网络后重新扫描连接。'
      }
      if (state && state.softOff) return '设备处于软关机：灯光 / 效果 / 底座 / 场景 / 息屏已锁定，到「场景」页点「开机」恢复。'
      return ''
    },
  },
}
</script>

<style scoped>
.notice {
  padding: 10px 12px;
  margin-bottom: 10px;
  border-radius: 10px;
  font-size: 12px;
  line-height: 1.55;
  border: 1px solid rgba(251, 191, 36, 0.35);
  background: rgba(251, 191, 36, 0.07);
  color: #fde68a;
}
</style>