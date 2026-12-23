<template>
  <view class="wrap">
    <conn-header />
    <notice-bar />

    <view class="grid">
      <!-- 场景预设 -->
      <view class="card" :class="{ locked: cardLocked }">
        <view class="card-head">
          <view>
            <view class="card-title">场景预设</view>
            <view class="sub">保存灯光 / 效果参数（不含底座与息屏）</view>
          </view>
        </view>
        <view v-for="slot in 4" :key="slot" class="scene-row">
          <text class="name">场景 {{ slot }}</text>
          <view class="actions">
            <button class="btn small" :disabled="controlsDisabled" @click="store.sceneApply(slot)">应用</button>
            <button class="btn small ghost" :disabled="controlsDisabled" @click="store.sceneSave(slot)">保存</button>
          </view>
        </view>
        <view class="hint">软关机期间应用场景只更新状态，退出软关机后恢复该场景。</view>
      </view>

      <!-- 系统与电源 -->
      <view class="card">
        <view class="card-head">
          <view>
            <view class="card-title">系统与电源</view>
            <view class="sub">息屏设置与软开关</view>
          </view>
        </view>
        <view :class="{ locked: cardLocked }">
          <view class="field-head"><text>息屏模式</text></view>
          <view class="seg">
            <button v-for="(label, i) in ssmLabels" :key="i" class="seg-btn"
              :class="{ active: state && Number(state.ssm) === i }" :disabled="controlsDisabled" @click="store.setSsm(i)">{{ label }}</button>
          </view>
          <view class="field-head"><text>息屏时间</text><b>{{ scrToText }}</b></view>
          <picker :range="scrOptions" :value="scrIndex" :disabled="controlsDisabled" @change="onScrTo">
            <view class="select-like">
              <text>{{ scrOptions[scrIndex] }}</text>
              <text class="arrow">▼</text>
            </view>
          </picker>
        </view>
        <button class="power-btn" :class="{ 'is-off': state && state.softOff }"
          :disabled="!s.connected || !state" @click="store.togglePower()">
          {{ state && state.softOff ? '开机（恢复软关机前状态）' : '软关机' }}
        </button>
        <view class="hint">软关机：关闭补光 / 氛围灯并停转，保留参数；期间灯光 / 底座 / 场景命令被拒绝（409 / ERR:soft_off）。</view>
      </view>
    </view>
  </view>
</template>

<script>
import { store } from '../../store/console.js'
import { SSM_LABELS, SCR_TO_OPTIONS } from '../../utils/protocol.js'
import ConnHeader from '../../components/conn-header.vue'
import NoticeBar from '../../components/notice-bar.vue'

export default {
  components: { ConnHeader, NoticeBar },
  data() {
    return { store, ssmLabels: SSM_LABELS }
  },
  computed: {
    s() { return this.store.s },
    state() { return this.s.state },
    controlsDisabled() { return !this.state || !!this.state.softOff },
    cardLocked() { return !this.s.connected || !this.state || !!this.state.softOff },
    scrValues() {
      // 设备可能保存了列表外的自定义秒数：动态补一项（对应桌面 ensureOption）
      const cur = this.state ? Number(this.state.scrTo) : 60
      const vals = SCR_TO_OPTIONS.slice()
      if (!vals.includes(cur)) vals.push(cur)
      return vals.sort((a, b) => a - b)
    },
    scrOptions() {
      return this.scrValues.map((v) => (v === 255 ? '常亮' : v + ' s'))
    },
    scrIndex() {
      const cur = this.state ? Number(this.state.scrTo) : 60
      const i = this.scrValues.indexOf(cur)
      return i >= 0 ? i : 0
    },
    scrToText() {
      if (!this.state) return '—'
      return this.state.scrTo === 255 ? '常亮' : this.state.scrTo + ' s'
    },
  },
  methods: {
    onScrTo(e) {
      const v = this.scrValues[Number(e.detail.value)]
      if (v != null) this.store.setScrTo(v)
    },
  },
}
</script>