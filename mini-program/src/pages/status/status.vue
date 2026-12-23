<template>
  <view class="wrap">
    <conn-header />

    <view class="grid">
      <!-- 设备状态 -->
      <view class="card">
        <view class="card-head">
          <view>
            <view class="card-title">设备状态</view>
            <view class="sub">实时读取 · BLE GATT（蓝牙模式）/ HTTP（WiFi 模式）</view>
          </view>
          <button class="btn small" :disabled="!s.connected" @click="store.refresh()">刷新</button>
        </view>
        <view class="stat"><text class="k">补光灯</text><text class="v">{{ stCct }}</text></view>
        <view class="stat"><text class="k">氛围灯</text><text class="v">{{ stWs }}</text></view>
        <view class="stat">
          <text class="k">主色</text>
          <text class="v"><text class="color-dot" :style="{ background: state ? (state.hex || '#fff') : '#475569' }"></text>{{ state ? (state.hex || '—') : '—' }}</text>
        </view>
        <view class="stat"><text class="k">当前效果</text><text class="v">{{ stFx }}</text></view>
        <view class="stat"><text class="k">旋转底座</text><text class="v">{{ stTt }}</text></view>
        <view class="stat"><text class="k">电源状态</text><text class="v">{{ stSoft }}</text></view>
        <view class="stat"><text class="k">息屏</text><text class="v">{{ stSleep }}</text></view>
        <view class="stat"><text class="k">灯珠数量</text><text class="v">{{ state ? state.n + ' 颗' : '—' }}</text></view>
        <view class="stat"><text class="k">WiFi 网络</text><text class="v">{{ stWifi }}</text></view>
        <view class="stat"><text class="k">远程模式</text><text class="v">{{ stMode }}</text></view>
        <view class="stat"><text class="k">BLE 连接</text><text class="v">{{ stBle }}</text></view>
        <view class="hint">最后更新：{{ lastUpdate }}</view>
      </view>

      <!-- 控制日志 -->
      <view class="card">
        <view class="card-head">
          <view>
            <view class="card-title">控制日志</view>
            <view class="sub">命令与设备事件（最近 {{ maxLog }} 条）</view>
          </view>
          <button class="btn small ghost" @click="store.clearLogs()">清空</button>
        </view>
        <scroll-view class="log-box" scroll-y :scroll-into-view="scrollTarget" :scroll-with-animation="false">
          <view v-for="entry in s.logs" :key="entry.id" :id="'log-' + entry.id" class="log-line" :class="lineClass(entry.text)">
            <text class="t">{{ entry.t }}</text><text>{{ entry.text }}</text>
          </view>
          <view v-if="!s.logs.length" class="empty">暂无日志</view>
        </scroll-view>
      </view>
    </view>
  </view>
</template>

<script>
import { store } from '../../store/console.js'
import { FX_LABELS, SSM_LABELS, TT_LABELS, MAX_LOG } from '../../utils/protocol.js'
import ConnHeader from '../../components/conn-header.vue'

export default {
  components: { ConnHeader },
  data() {
    return { store, maxLog: MAX_LOG, lastUpdate: '等待状态…' }
  },
  computed: {
    s() { return this.store.s },
    state() { return this.s.state },
    scrollTarget() {
      const logs = this.s.logs
      return logs.length ? 'log-' + logs[logs.length - 1].id : ''
    },
    stCct() { return this.state ? this.state.ct + ' K · ' + this.state.b + '% · ' + (this.state.cctOn ? '开' : '关') : '—' },
    stWs() { return this.state ? this.state.wb + '/255 · ' + (this.state.wsOn ? '开' : '关') : '—' },
    stFx() {
      if (!this.state) return '—'
      const s = this.state
      let t = FX_LABELS[s.fx] || s.fx
      if (s.fx === 'breathe' || s.fx === 'breathe_color') t += ' · 半周期 ' + Number(s.bs).toFixed(1) + ' s'
      if (s.fx === 'solid' && s.scOn) t += ' · 轮换 ' + Number(s.scs).toFixed(1) + ' s'
      return t
    },
    stTt() { return this.state ? (TT_LABELS[this.state.tt] || this.state.tt) : '—' },
    stSoft() { return this.state ? (this.state.softOff ? '已软关机' : '开机运行') : '—' },
    stSleep() {
      if (!this.state) return '—'
      const s = this.state
      return (SSM_LABELS[s.ssm] || s.ssm) + ' · ' + (s.scrTo === 255 ? '常亮' : s.scrTo + ' s')
    },
    stWifi() {
      if (!this.state) return '—'
      const s = this.state
      const mode = s.connMode === 'wifi' || s.connMode === 'ap' ? 'wifi' : (s.connMode === 'ble' ? 'ble' : '')
      if (mode === 'ble') return '未启用（蓝牙模式）'
      if (s.staConnected) return '已联网 · ' + (s.staIp || '获取 IP')
      if (s.staConnecting) return '连接中…'
      if (s.provisioning) return s.staFailed ? '失败 · 回退 AP 热点' : 'AP 配网热点中'
      if (s.staFailed) return '连接失败'
      return '未联网'
    },
    stMode() {
      if (!this.state) return '—'
      const s = this.state
      if (s.connModeChosen === false) return '待 OLED 选择'
      const mode = s.connMode === 'wifi' || s.connMode === 'ap' ? 'wifi' : 'ble'
      return mode === 'wifi' ? 'WiFi 模式（无 BLE）' : '蓝牙模式（无 WiFi）'
    },
    stBle() {
      if (!this.state) return this.s.connected ? '已连接' : '未连接'
      const s = this.state
      if (s.bleEnabled === false) return '未启用（WiFi 模式）'
      return s.bleConnected ? '已连接' : '未连接 / 广播中'
    },
  },
  watch: {
    's.state': {
      handler(v) {
        if (v) this.lastUpdate = new Date().toLocaleTimeString()
      },
      deep: false,
    },
  },
  methods: {
    lineClass(text) {
      if (text.startsWith('->')) return 'cmd'
      if (text.startsWith('<- OK')) return 'ok'
      if (text.startsWith('ERR') || text.includes('ERR:') || text.startsWith('<- ERR')) return 'err'
      return ''
    },
  },
}
</script>