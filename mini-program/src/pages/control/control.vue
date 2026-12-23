<template>
  <view class="wrap">
    <conn-header />
    <notice-bar />

    <view class="grid">
      <!-- 补光灯 -->
      <view class="card" :class="{ locked: cardLocked }">
        <view class="card-head">
          <view>
            <view class="card-title">补光灯</view>
            <view class="sub">双色温 LED · 2700–6500 K</view>
          </view>
          <view class="switch" :class="{ on: !!state && state.cctOn, disabled: controlsDisabled }" @click="store.toggleCct()">
            <view class="knob"></view>
          </view>
        </view>
        <view class="value-row">
          <view class="big"><b>{{ state ? state.ct : 4000 }}</b><small>K</small></view>
          <view class="presets">
            <button v-for="p in ctPresets" :key="p.k" class="pill-btn" :disabled="controlsDisabled" @click="store.applyCctPreset(p.k)">{{ p.label }}</button>
          </view>
        </view>
        <slider :min="2700" :max="6500" :step="100" :value="state ? state.ct : 4000" :disabled="controlsDisabled"
          :block-size="24" activeColor="#f97316" backgroundColor="#223252" block-color="#ffffff"
          @changing="onCt" @change="onCt" />
        <view class="scale-labels"><text>2700 暖</text><text>4000</text><text>冷 6500</text></view>
        <view class="field-head"><text>亮度</text><b>{{ state ? state.b : 50 }}<small>%</small></b></view>
        <slider :min="0" :max="100" :step="1" :value="state ? state.b : 50" :disabled="controlsDisabled"
          :block-size="24" activeColor="#f97316" backgroundColor="#223252" block-color="#ffffff"
          @changing="onB" @change="onB" />
      </view>

      <!-- 氛围灯 -->
      <view class="card" :class="{ locked: cardLocked }">
        <view class="card-head">
          <view>
            <view class="card-title">氛围灯</view>
            <view class="sub">{{ state && state.n ? state.n : 47 }} × WS2812 · 底部灯带</view>
          </view>
          <view class="switch" :class="{ on: !!state && state.wsOn, disabled: controlsDisabled }" @click="store.toggleWs()">
            <view class="knob"></view>
          </view>
        </view>
        <view class="field-head"><text>亮度</text><b>{{ state ? state.wb : 128 }}<small>/ 255</small></b></view>
        <slider :min="0" :max="255" :step="1" :value="state ? state.wb : 128" :disabled="controlsDisabled"
          :block-size="24" activeColor="#f97316" backgroundColor="#223252" block-color="#ffffff"
          @changing="onWb" @change="onWb" />

        <view class="field-head" style="margin-top: 14px"><text>效果</text><text class="sub">{{ fxLabel }}</text></view>
        <view class="fx-grid">
          <button v-for="fx in fxOrder" :key="fx" class="fx-btn" :class="{ active: state && state.fx === fx }"
            :disabled="controlsDisabled" @click="store.setEffect(fx)">{{ fxLabels[fx] }}</button>
        </view>

        <view class="params">
          <view v-if="showColor">
            <view class="field-head"><text>主色</text><text class="mono">{{ state ? state.hex : '#FFFFFF' }}</text></view>
            <view class="color-row">
              <view v-for="c in swatches" :key="c" class="swatch" :class="{ active: state && (state.hex || '').toUpperCase() === c }"
                :style="{ background: c }" @click="onSwatch(c)"></view>
            </view>
            <view class="field-head"><text>R</text><b>{{ rgb.r }}</b></view>
            <slider :min="0" :max="255" :step="1" :value="rgb.r" :disabled="controlsDisabled"
              :block-size="22" activeColor="#ef4444" backgroundColor="#223252" block-color="#ffffff"
              @changing="onCr" @change="onCr" />
            <view class="field-head"><text>G</text><b>{{ rgb.g }}</b></view>
            <slider :min="0" :max="255" :step="1" :value="rgb.g" :disabled="controlsDisabled"
              :block-size="22" activeColor="#22c55e" backgroundColor="#223252" block-color="#ffffff"
              @changing="onCg" @change="onCg" />
            <view class="field-head"><text>B</text><b>{{ rgb.b }}</b></view>
            <slider :min="0" :max="255" :step="1" :value="rgb.b" :disabled="controlsDisabled"
              :block-size="22" activeColor="#38bdf8" backgroundColor="#223252" block-color="#ffffff"
              @changing="onCb" @change="onCb" />
          </view>

          <view v-if="showBreathe">
            <view class="field-head"><text>呼吸周期（半周期）</text><b>{{ bsText }}<small>s</small></b></view>
            <slider :min="0.2" :max="10" :step="0.1" :value="state && state.bs != null ? state.bs : 2" :disabled="controlsDisabled"
              :block-size="24" activeColor="#f97316" backgroundColor="#223252" block-color="#ffffff"
              @changing="onBs" @change="onBs" />
          </view>

          <view v-if="showCycle">
            <view class="switch-row">
              <text class="label">常亮颜色轮换</text>
              <view class="switch" :class="{ on: !!state && state.scOn, disabled: controlsDisabled }" @click="store.toggleSolidCycle()">
                <view class="knob"></view>
              </view>
            </view>
            <view class="field-head"><text>轮换周期</text><b>{{ scsText }}<small>s</small></b></view>
            <slider :min="0.2" :max="20" :step="0.1" :value="state && state.scs != null ? state.scs : 4" :disabled="controlsDisabled"
              :block-size="24" activeColor="#f97316" backgroundColor="#223252" block-color="#ffffff"
              @changing="onScs" @change="onScs" />
          </view>

          <view v-if="state && (state.fx === 'rainbow' || state.fx === 'wipe')" class="hint">该效果沿用设备端的速度/方向设置，可在 OLED 菜单或场景中调整。</view>
          <view v-if="state && state.fx === 'manual'" class="hint">手动像素模式暂不支持逐颗调试（固件 v2.1.0 起已移除逐像素接口），可先通过效果 / 颜色做整体控制。</view>
        </view>
      </view>

      <!-- 旋转底座 -->
      <view class="card" :class="{ locked: cardLocked }">
        <view class="card-head">
          <view>
            <view class="card-title">旋转底座</view>
            <view class="sub">300 减速电机 · 约 3 转/分钟</view>
          </view>
          <text class="pill" :class="{ on: state && (state.tt === 'cw' || state.tt === 'ccw') }">{{ ttLabel }}</text>
        </view>
        <view class="tt-grid">
          <button class="tt-btn" :class="{ active: state && state.tt === 'cw' }" :disabled="controlsDisabled" @click="store.setTurntable('cw')">
            <text class="ico">↻</text><text>正转</text>
          </button>
          <button class="tt-btn" :class="{ active: state && state.tt === 'stop' }" :disabled="controlsDisabled" @click="store.setTurntable('stop')">
            <text class="ico">■</text><text>停止</text>
          </button>
          <button class="tt-btn" :class="{ active: state && state.tt === 'ccw' }" :disabled="controlsDisabled" @click="store.setTurntable('ccw')">
            <text class="ico">↺</text><text>反转</text>
          </button>
        </view>
        <view class="hint">软关机时底座自动停转；软关机期间灯光/底座/场景命令会被拒绝。</view>
      </view>
    </view>
  </view>
</template>

<script>
import { store } from '../../store/console.js'
import { FX_LABELS, FX_ORDER, CT_PRESETS, SWATCHES, hexToRgb, rgbToHex } from '../../utils/protocol.js'
import ConnHeader from '../../components/conn-header.vue'
import NoticeBar from '../../components/notice-bar.vue'

export default {
  components: { ConnHeader, NoticeBar },
  data() {
    return {
      store,
      fxLabels: FX_LABELS,
      fxOrder: FX_ORDER,
      ctPresets: CT_PRESETS,
      swatches: SWATCHES,
    }
  },
  computed: {
    s() { return this.store.s },
    state() { return this.s.state },
    controlsDisabled() { return !this.state || !!this.state.softOff },
    cardLocked() { return !this.s.connected || !this.state || !!this.state.softOff },
    fxLabel() { return this.state ? (FX_LABELS[this.state.fx] || this.state.fx) : '—' },
    ttLabel() { return this.state ? ({ stop: '停止', cw: '正转', ccw: '反转' }[this.state.tt] || this.state.tt) : '停止' },
    showColor() { return !!this.state && (this.state.fx === 'breathe' || this.state.fx === 'solid') },
    showBreathe() { return !!this.state && (this.state.fx === 'breathe' || this.state.fx === 'breathe_color') },
    showCycle() { return !!this.state && this.state.fx === 'solid' },
    rgb() { return hexToRgb(this.state ? this.state.hex : '#FFFFFF') },
    bsText() { return Number(this.state && this.state.bs != null ? this.state.bs : 2).toFixed(1) },
    scsText() { return Number(this.state && this.state.scs != null ? this.state.scs : 4).toFixed(1) },
  },
  methods: {
    // 滑块：乐观 mark(500ms) + 140ms 防抖合并下发（与 panel.html 一致）
    onCt(e) {
      const v = Math.round(Number(e.detail.value))
      this.store.mark('ct', v, 500)
      this.store.queueLight({ ct: v })
    },
    onB(e) {
      const v = Math.round(Number(e.detail.value))
      this.store.mark('b', v, 500)
      this.store.queueLight({ b: v })
    },
    onWb(e) {
      const v = Math.round(Number(e.detail.value))
      this.store.mark('wb', v, 500)
      this.store.queueLight({ wb: v })
    },
    onBs(e) {
      const v = Number(Number(e.detail.value).toFixed(1))
      this.store.mark('bs', v, 500)
      this.store.queueLight({ bs: v.toFixed(1) })
    },
    onScs(e) {
      const v = Number(Number(e.detail.value).toFixed(1))
      this.store.mark('scs', v, 500)
      this.store.queueLight({ scs: v.toFixed(1) })
    },
    onCr(e) { this.onRgb('r', Math.round(Number(e.detail.value))) },
    onCg(e) { this.onRgb('g', Math.round(Number(e.detail.value))) },
    onCb(e) { this.onRgb('b', Math.round(Number(e.detail.value))) },
    onRgb(ch, v) {
      const c = { ...this.rgb, [ch]: v }
      const hex = rgbToHex(c.r, c.g, c.b)
      this.store.mark('hex', hex, 500)
      // cr/cg/cb 必须同时给出（固件原子校验）
      this.store.queueLight({ cr: c.r, cg: c.g, cb: c.b })
    },
    onSwatch(c) {
      this.store.applyColor(c)
      this.store.flushLight()
    },
  },
}
</script>