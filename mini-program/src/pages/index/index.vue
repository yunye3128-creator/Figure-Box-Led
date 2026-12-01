<template>
  <view class="screen">
    <view class="app">
      <view class="app-header">
        <view class="title-block">
          <view class="logo-dot">
            <view class="logo-inner"></view>
          </view>
          <view>
            <view class="title-text-main">Figure Box Studio</view>
            <view class="title-text-sub">手办盒灯光控制面板</view>
          </view>
        </view>
        <view class="header-right">
          <view class="device-status">
            <view class="status-dot" :class="connectionStatus"></view>
            <text class="device-status-text">{{ connectionText }}</text>
          </view>
          <button class="btn btn-ghost" :disabled="!deviceHost" @click="fetchStatus(true)">刷新状态</button>
        </view>
      </view>

      <view class="device-ip">
        <view class="device-ip-row">
          <text class="device-ip-label">设备 IP</text>
          <input
            class="input input-dark"
            v-model="ipInput"
            placeholder="例如 192.168.1.10 或 192.168.1.10:80"
            confirm-type="done"
            @confirm="connect"
          />
          <button class="btn btn-primary" :disabled="connectionStatus === 'connecting'" @click="connect">
            {{ connectionStatus === 'connecting' ? '连接中...' : '连接' }}
          </button>
          <button class="btn btn-ghost" :disabled="connectionStatus === 'disconnected'" @click="disconnect">断开</button>
          <button class="btn btn-ghost" :disabled="!deviceHost" @click="reconnect">重连</button>
        </view>
        <view v-if="connectionError" class="error-text">{{ connectionError }}</view>
        <view v-else-if="deviceHost" class="hint-text">当前目标：http://{{ deviceHost }}</view>
      </view>

      <view class="layout">
        <view class="card">
          <view class="card-inner">
            <view class="card-header">
              <view class="card-title">状态总览</view>
              <view class="card-header-actions">
                <view class="card-tag">效果: {{ state ? (state.fx || '-') : '-' }}</view>
              </view>
            </view>

            <view v-if="state" class="status-main">
              <view class="preview-orb">
                <view class="preview-orb-color" :style="{ backgroundColor: state.hex || '#000000' }"></view>
                <view class="preview-orb-inner"></view>
              </view>
              <view class="status-text">
                <view class="status-line">
                  <text class="status-label">双色温</text>
                  <text class="status-value">{{ statusCctText }}</text>
                </view>
                <view class="status-line">
                  <text class="status-label">彩灯</text>
                  <text class="status-value">{{ statusRgbText }}</text>
                </view>
                <view class="status-line">
                  <text class="status-label">场景</text>
                  <text class="status-value">{{ state.fx || '-' }}</text>
                </view>
              </view>
            </view>

            <view v-else class="empty-hint">请先连接设备</view>

            <view v-if="state" class="status-meta">
              <view class="chip"><text>色温</text><text>{{ state.ct }} K</text></view>
              <view class="chip"><text>双色温亮度</text><text>{{ state.b }}%</text></view>
              <view class="chip"><text>彩灯亮度</text><text>{{ state.wb }}</text></view>
              <view class="chip"><text>像素数量</text><text>{{ typeof state.n === 'number' ? state.n : '-' }}</text></view>
              <view class="chip"><text>电源</text><text>{{ state.softOff ? '已关机' : '运行中' }}</text></view>
              <view class="chip"><text>IP</text><text>{{ state.staIp || '-' }}</text></view>
              <view class="chip"><text>AP</text><text>{{ state.apSsid && state.apIp ? state.apSsid + ' · ' + state.apIp : '-' }}</text></view>
              <view class="chip"><text>版本号</text><text>v2.0</text></view>
            </view>

            <view v-if="state" class="tag-row">
              <text class="tag-row-left">实时状态</text>
              <view class="tag-row-right">
                <view class="pill">{{ state.provisioning ? '配网模式' : '正常模式' }}</view>
                <button class="btn btn-ghost" @click="togglePower">{{ state.softOff ? '开机' : '关机' }}</button>
              </view>
            </view>
          </view>
        </view>

        <view class="card">
          <view class="card-inner">
            <view class="card-header">
              <view class="card-title">灯光控制</view>
              <view class="card-header-actions">
                <view class="card-tag">Light</view>
              </view>
            </view>

            <view v-if="!state" class="empty-hint">连接后可控制灯光</view>

            <view v-else class="controls-column">
              <view class="section">
                <view class="section-title"><text>补光灯</text></view>
                <view class="field-row">
                  <view class="field-left">
                    <view class="field-label">开关</view>
                  </view>
                  <view class="field-right">
                    <view class="toggle" :class="{ on: uiCctOn, disabled: controlsDisabled }" @click="toggleCct">
                      <view class="toggle-circle"></view>
                    </view>
                  </view>
                </view>

                <view class="field-row">
                  <view class="field-left">
                    <view class="field-label">色温</view>
                    <view class="field-sub">暖黄 2700K — 冷白 6500K</view>
                  </view>
                  <view class="field-right">
                    <slider
                      class="slider"
                      :min="2700"
                      :max="6500"
                      :step="100"
                      :value="uiCt"
                      :disabled="controlsDisabled"
                      @changing="onCtChanging"
                      @change="onCtChange"
                    />
                    <view class="value">{{ uiCt }} K</view>
                  </view>
                </view>

                <view class="field-row">
                  <view class="field-left">
                    <view class="field-label">双色温亮度</view>
                  </view>
                  <view class="field-right">
                    <slider
                      class="slider"
                      :min="0"
                      :max="100"
                      :step="1"
                      :value="uiB"
                      :disabled="controlsDisabled"
                      @changing="onBChanging"
                      @change="onBChange"
                    />
                    <view class="value">{{ uiB }} %</view>
                  </view>
                </view>

                <view class="field-row">
                  <view class="field-left">
                    <view class="field-label">快速选择</view>
                  </view>
                  <view class="field-right">
                    <view class="pill-row">
                      <button class="btn btn-ghost" :disabled="controlsDisabled" @click="applyCctPreset(2700)">暖色 2700K</button>
                      <button class="btn btn-ghost" :disabled="controlsDisabled" @click="applyCctPreset(4600)">中性色 4600K</button>
                      <button class="btn btn-ghost" :disabled="controlsDisabled" @click="applyCctPreset(6500)">冷色 6500K</button>
                    </view>
                  </view>
                </view>
              </view>

              <view class="section">
                <view class="section-title"><text>氛围效果</text></view>

                <view class="field-row">
                  <view class="field-left">
                    <view class="field-label">氛围灯开关</view>
                  </view>
                  <view class="field-right">
                    <view class="toggle" :class="{ on: uiWsOn, disabled: controlsDisabled }" @click="toggleRgb">
                      <view class="toggle-circle"></view>
                    </view>
                  </view>
                </view>

                <view class="field-row">
                  <view class="field-left">
                    <view class="field-label">氛围灯亮度</view>
                  </view>
                  <view class="field-right">
                    <slider
                      class="slider"
                      :min="0"
                      :max="255"
                      :step="1"
                      :value="uiWb"
                      :disabled="controlsDisabled"
                      @changing="onWbChanging"
                      @change="onWbChange"
                    />
                    <view class="value">{{ uiWb }}</view>
                  </view>
                </view>

                <view class="field-row">
                  <view class="field-left">
                    <view class="field-label">效果模式</view>
                    <view class="field-sub">动画模式切换</view>
                  </view>
                  <view class="field-right">
                    <picker :value="effectIndex" :range="effectOptions" range-key="label" :disabled="controlsDisabled" @change="onEffectPicker">
                      <view class="select">{{ effectOptions[effectIndex].label }}</view>
                    </picker>
                  </view>
                </view>

                <view class="field-row">
                  <view class="field-left">
                    <view class="field-label">主色</view>
                    <view class="field-sub">用于呼吸、常亮等效果</view>
                  </view>
                  <view class="field-right">
                    <view class="color-row">
                      <view class="color-dot" :style="{ backgroundColor: colorHex }"></view>
                      <view class="value">{{ colorHex }}</view>
                    </view>
                  </view>
                </view>

                <view class="rgb-sliders">
                  <view class="field-row">
                    <view class="field-left"><view class="field-label">R</view></view>
                    <view class="field-right">
                      <slider class="slider" :min="0" :max="255" :step="1" :value="uiCr" :disabled="controlsDisabled" @changing="onCrChanging" @change="onCrChange" />
                      <view class="value">{{ uiCr }}</view>
                    </view>
                  </view>
                  <view class="field-row">
                    <view class="field-left"><view class="field-label">G</view></view>
                    <view class="field-right">
                      <slider class="slider" :min="0" :max="255" :step="1" :value="uiCg" :disabled="controlsDisabled" @changing="onCgChanging" @change="onCgChange" />
                      <view class="value">{{ uiCg }}</view>
                    </view>
                  </view>
                  <view class="field-row">
                    <view class="field-left"><view class="field-label">B</view></view>
                    <view class="field-right">
                      <slider class="slider" :min="0" :max="255" :step="1" :value="uiCb" :disabled="controlsDisabled" @changing="onCbChanging" @change="onCbChange" />
                      <view class="value">{{ uiCb }}</view>
                    </view>
                  </view>
                </view>

                <view v-if="uiEffect === 'manual'" class="field-row">
                  <view class="field-left">
                    <view class="field-label">单颗像素控制</view>
                  </view>
                  <view class="field-right">
                    <button class="btn btn-ghost" :disabled="controlsDisabled" @click="openManual">打开像素控制页面</button>
                  </view>
                </view>
              </view>

              <view class="section" v-if="uiEffect === 'breathe' || uiEffect === 'breathe_color' || uiEffect === 'solid'">
                <view class="section-title"><text>呼吸与循环节奏</text></view>
                <view v-if="uiEffect === 'breathe' || uiEffect === 'breathe_color'" class="field-row">
                  <view class="field-left">
                    <view class="field-label">呼吸速度</view>
                    <view class="field-sub">半周期时长 0.2–10 s</view>
                  </view>
                  <view class="field-right">
                    <slider
                      class="slider"
                      :min="0.2"
                      :max="10"
                      :step="0.1"
                      :value="uiBs"
                      :disabled="controlsDisabled"
                      @changing="onBsChanging"
                      @change="onBsChange"
                    />
                    <view class="value">{{ uiBs.toFixed(1) }} s</view>
                  </view>
                </view>

                <view v-if="uiEffect === 'solid'" class="field-row">
                  <view class="field-left">
                    <view class="field-label">循环颜色</view>
                    <view class="field-sub">仅 solid 模式下生效</view>
                  </view>
                  <view class="field-right">
                    <view class="toggle" :class="{ on: uiScOn, disabled: controlsDisabled }" @click="toggleSolidCycle">
                      <view class="toggle-circle"></view>
                    </view>
                  </view>
                </view>

                <view v-if="uiEffect === 'solid' && uiScOn" class="field-row">
                  <view class="field-left">
                    <view class="field-label">循环周期</view>
                    <view class="field-sub">0.2–20 s</view>
                  </view>
                  <view class="field-right">
                    <slider
                      class="slider"
                      :min="0.2"
                      :max="20"
                      :step="0.1"
                      :value="uiScs"
                      :disabled="controlsDisabled"
                      @changing="onScsChanging"
                      @change="onScsChange"
                    />
                    <view class="value">{{ uiScs.toFixed(1) }} s</view>
                  </view>
                </view>
              </view>

              <view class="section">
                <view class="section-title">
                  <text>旋转底座</text>
                  <text class="value">{{ turntableLabel }}</text>
                </view>
                <view class="scene-actions">
                  <button class="btn btn-ghost" :disabled="controlsDisabled" @click="setTurntable('cw')">正转</button>
                  <button class="btn btn-ghost" :disabled="controlsDisabled" @click="setTurntable('ccw')">反转</button>
                  <button class="btn btn-ghost" :disabled="controlsDisabled" @click="setTurntable('stop')">停止</button>
                </view>
              </view>

              <view class="section">
                <view class="section-title"><text>场景记忆</text></view>
                <view class="scene-actions">
                  <picker :value="sceneSlotIndex" :range="sceneSlots" :disabled="controlsDisabled" @change="onSceneSlotPicker">
                    <view class="select">{{ sceneSlots[sceneSlotIndex] }}</view>
                  </picker>
                  <button class="btn btn-primary" :disabled="controlsDisabled" @click="sceneApply">应用场景</button>
                  <button class="btn btn-ghost" :disabled="controlsDisabled" @click="sceneSave">保存场景</button>
                </view>
              </view>
            </view>
          </view>
        </view>

        <view class="card">
          <view class="card-inner">
            <view class="card-header">
              <view class="card-title">预设与网络</view>
              <view class="card-header-actions">
                <view class="card-tag">Scenes · WiFi</view>
              </view>
            </view>

            <view v-if="!state" class="empty-hint">连接后可配置网络</view>

            <view v-else>
              <view class="section">
                <view class="section-title"><text>息屏显示</text></view>
                <view class="field-row">
                  <view class="field-left">
                    <view class="field-label">显示模式</view>
                    <view class="field-sub">状态 / 时间 / 轮换 / 息屏</view>
                  </view>
                  <view class="field-right">
                    <picker :value="ssmIndex" :range="ssmOptions" range-key="label" @change="onSsmPicker">
                      <view class="select">{{ ssmOptions[ssmIndex].label }}</view>
                    </picker>
                  </view>
                </view>
                <view class="scene-actions">
                  <button class="btn btn-primary" :disabled="!deviceHost" @click="applyConfig">应用</button>
                </view>
              </view>

              <view class="section">
                <view class="section-title"><text>WiFi 配网</text><text class="field-sub">切换家庭网络</text></view>
                <view class="wifi-row">
                  <text class="wifi-label">列表</text>
                  <picker :value="wifiSsidIndex" :range="wifiSsidOptions" range-key="label" :disabled="!wifiSsidOptions.length" @change="onWifiSsidPicker">
                    <view class="select flex-1">{{ wifiSsidOptions.length ? wifiSsidOptions[wifiSsidIndex].label : '请先扫描' }}</view>
                  </picker>
                  <button class="btn btn-ghost" :disabled="!deviceHost" @click="wifiScan">扫描</button>
                </view>
                <view class="wifi-row">
                  <text class="wifi-label">密码</text>
                  <input class="input input-dark flex-1" v-model="wifiPwd" password placeholder="密码" />
                </view>
                <view class="scene-actions">
                  <button class="btn btn-primary" :disabled="!deviceHost || !wifiSsid" @click="wifiConnect">开始连接</button>
                  <button class="btn btn-ghost" :disabled="!deviceHost" @click="wifiForget">清除配置</button>
                  <button class="btn btn-ghost" :disabled="!deviceHost" @click="fetchWifiStatus">刷新状态</button>
                </view>
                <view class="wifi-status">{{ wifiStatusText }}</view>
              </view>
            </view>
          </view>
        </view>
      </view>

      <view v-if="manualVisible" class="modal">
        <view class="modal-inner">
          <view class="modal-header">
            <view class="title-block">
              <view class="logo-dot small">
                <view class="logo-inner"></view>
              </view>
              <view>
                <view class="title-text-main">单颗像素控制</view>
                <view class="title-text-sub">为每一颗 WS2812 调整颜色与亮度</view>
              </view>
            </view>
            <button class="btn btn-ghost" @click="closeManual">返回主面板</button>
          </view>

          <view class="modal-body">
            <view class="section">
              <view class="hint-text">像素索引范围 0 ~ {{ manualIndexMax }}</view>
              <view class="wifi-row">
                <text class="wifi-label">索引</text>
                <input class="input input-dark flex-1" v-model="manualIndexInput" type="number" :disabled="controlsDisabled" />
                <button class="btn btn-ghost" :disabled="!deviceHost" @click="loadPixelsState">同步</button>
              </view>

              <view class="field-row">
                <view class="field-left"><view class="field-label">开关</view></view>
                <view class="field-right">
                  <view class="toggle" :class="{ on: manualOn, disabled: controlsDisabled }" @click="toggleManualOn">
                    <view class="toggle-circle"></view>
                  </view>
                </view>
              </view>

              <view class="field-row">
                <view class="field-left"><view class="field-label">亮度</view></view>
                <view class="field-right">
                  <slider class="slider" :min="0" :max="255" :step="1" :value="manualBr" :disabled="controlsDisabled" @changing="onManualBrChanging" @change="onManualBrChange" />
                  <view class="value">{{ manualBr }}</view>
                </view>
              </view>

              <view class="field-row">
                <view class="field-left"><view class="field-label">R</view></view>
                <view class="field-right">
                  <slider class="slider" :min="0" :max="255" :step="1" :value="manualR" :disabled="controlsDisabled" @changing="onManualRChanging" @change="onManualRChange" />
                  <view class="value">{{ manualR }}</view>
                </view>
              </view>
              <view class="field-row">
                <view class="field-left"><view class="field-label">G</view></view>
                <view class="field-right">
                  <slider class="slider" :min="0" :max="255" :step="1" :value="manualG" :disabled="controlsDisabled" @changing="onManualGChanging" @change="onManualGChange" />
                  <view class="value">{{ manualG }}</view>
                </view>
              </view>
              <view class="field-row">
                <view class="field-left"><view class="field-label">B</view></view>
                <view class="field-right">
                  <slider class="slider" :min="0" :max="255" :step="1" :value="manualB" :disabled="controlsDisabled" @changing="onManualBChanging" @change="onManualBChange" />
                  <view class="value">{{ manualB }}</view>
                </view>
              </view>

              <view class="scene-actions">
                <button class="btn btn-primary" :disabled="controlsDisabled" @click="applyManualPixel">应用到该像素</button>
              </view>
              <view v-if="pixelsStateLoaded" class="hint-text">已同步像素列表：{{ pixelsStateCount }} 颗</view>
            </view>
          </view>
        </view>
      </view>
    </view>
  </view>
</template>

<script>
export default {
  data() {
    return {
      ipInput: '',
      deviceHost: '',
      connectionStatus: 'disconnected',
      connectionError: '',

      state: null,

      pollTimer: null,
      lightTimer: null,
      lightLastQuery: '',
      lightPendingQuery: '',
      lightInFlight: false,

      uiCt: 2700,
      uiB: 50,
      uiWb: 128,
      uiCctOn: false,
      uiWsOn: false,

      uiCr: 255,
      uiCg: 165,
      uiCb: 0,

      uiEffect: 'off',
      uiBs: 2.0,
      uiScOn: false,
      uiScs: 2.0,

      sceneSlot: 1,
      ssm: 0,

      wifiStatus: null,
      wifiScanItems: [],
      wifiSsid: '',
      wifiPwd: '',

      manualIndexInput: '0',
      manualOn: true,
      manualBr: 128,
      manualR: 255,
      manualG: 165,
      manualB: 0,
      manualVisible: false,
      pixelsStateLoaded: false,
      pixelsStateCount: 0,
    }
  },
  computed: {
    connectionText() {
      if (this.connectionStatus === 'connecting') return '连接中…'
      if (this.connectionStatus === 'connected') return '已连接'
      return '未连接'
    },
    controlsDisabled() {
      return !this.state || !!this.state.softOff
    },
    colorHex() {
      const h = (v) => {
        const n = Math.max(0, Math.min(255, parseInt(v, 10) || 0))
        return n.toString(16).padStart(2, '0').toUpperCase()
      }
      return `#${h(this.uiCr)}${h(this.uiCg)}${h(this.uiCb)}`
    },
    effectOptions() {
      return [
        { value: 'off', label: '关闭效果' },
        { value: 'rainbow', label: '彩虹' },
        { value: 'breathe', label: '单色呼吸' },
        { value: 'breathe_color', label: '多色呼吸' },
        { value: 'solid', label: '常亮' },
        { value: 'wipe', label: '跑马光' },
        { value: 'manual', label: '手动像素' },
      ]
    },
    effectIndex() {
      const idx = this.effectOptions.findIndex((x) => x.value === this.uiEffect)
      return idx >= 0 ? idx : 0
    },
    sceneSlots() {
      return ['场景 1', '场景 2', '场景 3', '场景 4']
    },
    sceneSlotIndex() {
      const v = parseInt(this.sceneSlot, 10)
      if (v >= 1 && v <= 4) return v - 1
      return 0
    },
    ssmOptions() {
      return [
        { value: 0, label: '状态' },
        { value: 1, label: '时间' },
        { value: 2, label: '轮换' },
        { value: 3, label: '息屏' },
      ]
    },
    ssmIndex() {
      const idx = this.ssmOptions.findIndex((x) => x.value === this.ssm)
      return idx >= 0 ? idx : 0
    },
    turntableLabel() {
      const tt = this.state && this.state.tt ? this.state.tt : 'stop'
      if (tt === 'cw') return '正转'
      if (tt === 'ccw') return '反转'
      return '停止'
    },
    wifiStatusText() {
      if (!this.wifiStatus) return 'WiFi 状态未知'
      const w = this.wifiStatus
      const parts = []
      parts.push(`配网模式 ${w.provisioning ? '开启' : '关闭'}`)
      parts.push(`连接中 ${w.connecting ? '是' : '否'}`)
      parts.push(`已连接 ${w.connected ? '是' : '否'}`)
      if (w.failed) parts.push(`最近失败 代码 ${w.failCode}`)
      if (w.staIp) parts.push(`STA IP ${w.staIp}`)
      return parts.join(' · ')
    },
    wifiSsidOptions() {
      if (!this.wifiScanItems || !this.wifiScanItems.length) return []
      return this.wifiScanItems
        .filter((x) => x && x.ssid)
        .map((x) => {
          const rssi = typeof x.rssi === 'number' ? `${x.rssi}dBm` : '--'
          const sec = x.secure ? '加密' : '开放'
          return { value: x.ssid, label: `${x.ssid} (${rssi}·${sec})` }
        })
    },
    wifiSsidIndex() {
      if (!this.wifiSsidOptions.length) return 0
      const idx = this.wifiSsidOptions.findIndex((x) => x.value === this.wifiSsid)
      return idx >= 0 ? idx : 0
    },
    manualIndexMax() {
      const n = this.state && typeof this.state.n === 'number' ? this.state.n : 0
      return n > 0 ? n - 1 : 0
    },
    statusCctText() {
      if (!this.state) return '-'
      const t = this.state.cctOn ? '开启' : '关闭'
      const b = typeof this.state.b === 'number' ? `${this.state.b}%` : '-'
      return `${t} · ${b}`
    },
    statusRgbText() {
      if (!this.state) return '-'
      const t = this.state.wsOn ? '开启' : '关闭'
      const b = typeof this.state.wb === 'number' ? `${this.state.wb}` : '-'
      return `${t} · ${b}`
    },
  },
  onLoad() {
    const saved = uni.getStorageSync('esp32_device_host') || ''
    if (saved) {
      this.ipInput = saved
      this.deviceHost = saved
      this.reconnect()
    }
  },
  onHide() {
    this.stopPolling()
  },
  onUnload() {
    this.stopPolling()
    this.clearLightTimer()
  },
  methods: {
    normalizeHost(input) {
      const raw = String(input || '').trim()
      if (!raw) return ''
      let s = raw
      s = s.replace(/^https?:\/\//i, '')
      s = s.replace(/\/.*$/, '')
      s = s.replace(/\s+/g, '')
      return s
    },
    isValidHost(host) {
      const h = this.normalizeHost(host)
      const m = h.match(/^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})(?::(\d{1,5}))?$/)
      if (!m) return false
      const a = [m[1], m[2], m[3], m[4]].map((x) => parseInt(x, 10))
      if (a.some((x) => isNaN(x) || x < 0 || x > 255)) return false
      if (m[5]) {
        const p = parseInt(m[5], 10)
        if (isNaN(p) || p < 1 || p > 65535) return false
      }
      return true
    },
    buildUrl(path, query) {
      const host = this.deviceHost
      if (!host) return ''
      let url = `http://${host}${path}`
      if (query) url += `?${query}`
      return url
    },
    requestJson({ path, method, query, timeout, retries }) {
      const url = this.buildUrl(path, query)
      if (!url) return Promise.reject(new Error('请先设置设备 IP'))
      const reqMethod = method || 'GET'
      const reqTimeout = typeof timeout === 'number' ? timeout : 1600
      const maxRetries = typeof retries === 'number' ? retries : 1

      const attempt = (left) =>
        new Promise((resolve, reject) => {
          uni.request({
            url,
            method: reqMethod,
            timeout: reqTimeout,
            success: (res) => {
              const ok = res.statusCode >= 200 && res.statusCode < 300
              if (!ok) {
                const msg = `请求失败 ${res.statusCode}`
                reject(new Error(msg))
                return
              }
              let data = res.data
              if (typeof data === 'string') {
                try {
                  data = JSON.parse(data)
                } catch (e) {
                }
              }
              resolve(data)
            },
            fail: (err) => {
              reject(new Error((err && err.errMsg) || '网络错误'))
            },
          })
        }).catch((e) => {
          if (left <= 0) throw e
          return new Promise((r) => setTimeout(r, 120)).then(() => attempt(left - 1))
        })

      return attempt(maxRetries)
    },
    setConnection(status, error) {
      this.connectionStatus = status
      this.connectionError = error || ''
    },
    connect() {
      const host = this.normalizeHost(this.ipInput)
      if (!this.isValidHost(host)) {
        this.setConnection('disconnected', 'IP 格式不正确，请输入 IPv4（可带端口）')
        uni.showToast({ title: 'IP 格式不正确', icon: 'none' })
        return
      }
      this.deviceHost = host
      uni.setStorageSync('esp32_device_host', host)
      this.setConnection('connecting', '')
      this.fetchStatus(true)
        .then(() => {
          this.startPolling()
          this.fetchWifiStatus()
        })
        .catch(() => {
          this.startPolling()
        })
    },
    reconnect() {
      if (!this.deviceHost) {
        this.connect()
        return
      }
      this.ipInput = this.deviceHost
      this.setConnection('connecting', '')
      this.fetchStatus(true)
        .then(() => {
          this.startPolling()
          this.fetchWifiStatus()
        })
        .catch(() => {
          this.startPolling()
        })
    },
    disconnect() {
      this.stopPolling()
      this.clearLightTimer()
      this.lightPendingQuery = ''
      this.lightInFlight = false
      this.setConnection('disconnected', '')
      this.state = null
      this.wifiStatus = null
      this.wifiScanItems = []
      this.wifiSsid = ''
      this.pixelsStateLoaded = false
      this.pixelsStateCount = 0
    },
    startPolling() {
      if (this.pollTimer) return
      this.pollTimer = setInterval(() => {
        if (!this.deviceHost) return
        this.fetchStatus(false).catch(() => {})
      }, 1200)
    },
    stopPolling() {
      if (!this.pollTimer) return
      clearInterval(this.pollTimer)
      this.pollTimer = null
    },
    clearLightTimer() {
      if (!this.lightTimer) return
      clearTimeout(this.lightTimer)
      this.lightTimer = null
    },
    applyState(state, syncControls) {
      if (!state) return
      this.state = state
      this.setConnection('connected', '')
      if (!syncControls) return
      if (typeof state.ct === 'number') this.uiCt = state.ct
      if (typeof state.b === 'number') this.uiB = state.b
      if (typeof state.wb === 'number') this.uiWb = state.wb
      this.uiWsOn = !!state.wsOn
      this.uiCctOn = !!state.cctOn
      if (typeof state.bs === 'number') this.uiBs = state.bs
      this.uiScOn = !!state.scOn
      if (typeof state.scs === 'number') this.uiScs = state.scs
      if (state.fx) this.uiEffect = state.fx
      if (typeof state.ssm === 'number') this.ssm = state.ssm
      if (state.hex && typeof state.hex === 'string' && state.hex.length === 7 && state.hex[0] === '#') {
        const r = parseInt(state.hex.slice(1, 3), 16)
        const g = parseInt(state.hex.slice(3, 5), 16)
        const b = parseInt(state.hex.slice(5, 7), 16)
        if (!isNaN(r)) this.uiCr = r
        if (!isNaN(g)) this.uiCg = g
        if (!isNaN(b)) this.uiCb = b
      }
    },
    fetchStatus(syncControls) {
      if (!this.deviceHost) {
        this.setConnection('disconnected', '请先设置设备 IP')
        return Promise.reject(new Error('missing ip'))
      }
      return this.requestJson({ path: '/api/status', method: 'GET', timeout: 1600, retries: 1 })
        .then((json) => {
          this.applyState(json, !!syncControls)
          return json
        })
        .catch((e) => {
          this.setConnection('disconnected', e.message || '连接失败')
          throw e
        })
    },
    buildLightQuery() {
      const params = {
        ct: parseInt(this.uiCt, 10),
        b: parseInt(this.uiB, 10),
        wb: parseInt(this.uiWb, 10),
        wsOn: this.uiWsOn ? 'true' : 'false',
        cctOn: this.uiCctOn ? 'true' : 'false',
        cr: parseInt(this.uiCr, 10),
        cg: parseInt(this.uiCg, 10),
        cb: parseInt(this.uiCb, 10),
        bs: Number(this.uiBs),
        scOn: this.uiScOn ? 'true' : 'false',
        scs: Number(this.uiScs),
      }
      const keys = Object.keys(params).sort()
      return keys
        .map((k) => `${encodeURIComponent(k)}=${encodeURIComponent(String(params[k]))}`)
        .join('&')
    },
    scheduleLightSync() {
      if (!this.deviceHost) {
        this.setConnection('disconnected', '请先设置设备 IP')
        return
      }
      if (this.state && this.state.softOff) {
        uni.showToast({ title: '设备已关机', icon: 'none' })
        return
      }
      this.clearLightTimer()
      this.lightTimer = setTimeout(() => {
        this.lightTimer = null
        this.applyLightNow()
      }, 120)
    },
    applyLightNow() {
      const query = this.buildLightQuery()
      if (!query || query === this.lightLastQuery) return
      this.lightPendingQuery = query
      if (this.lightInFlight) return
      this.sendLightQuery()
    },
    sendLightQuery() {
      if (!this.lightPendingQuery || this.lightInFlight) return
      const query = this.lightPendingQuery
      this.lightPendingQuery = ''
      this.lightLastQuery = query
      this.lightInFlight = true
      this.requestJson({ path: '/api/light', method: 'POST', query, timeout: 1600, retries: 1 })
        .then((json) => {
          this.applyState(json, false)
        })
        .catch((e) => {
          this.setConnection('disconnected', e.message || '灯光控制失败')
        })
        .finally(() => {
          this.lightInFlight = false
          if (this.lightPendingQuery) this.sendLightQuery()
        })
    },
    applyCctPreset(k) {
      this.uiCt = k
      this.uiCctOn = true
      this.scheduleLightSync()
    },
    togglePower() {
      if (!this.deviceHost) return
      this.requestJson({ path: '/api/power', method: 'POST', query: 'state=toggle', timeout: 1600, retries: 1 })
        .then((json) => {
          this.applyState(json, true)
        })
        .catch((e) => {
          this.setConnection('disconnected', e.message || '电源控制失败')
        })
    },
    setTurntable(desired) {
      if (!this.deviceHost) return
      if (this.controlsDisabled) {
        uni.showToast({ title: '设备已关机', icon: 'none' })
        return
      }
      const q = `state=${encodeURIComponent(desired)}`
      this.requestJson({ path: '/api/turntable', method: 'POST', query: q, timeout: 1600, retries: 1 })
        .then((json) => {
          this.applyState(json, false)
        })
        .catch((e) => {
          this.setConnection('disconnected', e.message || '底座控制失败')
        })
    },
    onSceneSlotPicker(e) {
      const idx = parseInt(e.detail.value, 10)
      this.sceneSlot = idx + 1
    },
    sceneApply() {
      if (!this.deviceHost) return
      if (this.controlsDisabled) {
        uni.showToast({ title: '设备已关机', icon: 'none' })
        return
      }
      const slot = parseInt(this.sceneSlot, 10)
      const q = `slot=${encodeURIComponent(String(slot))}`
      this.requestJson({ path: '/api/scene/apply', method: 'POST', query: q, timeout: 2000, retries: 1 })
        .then((json) => {
          this.applyState(json, true)
        })
        .catch((e) => {
          uni.showToast({ title: e.message || '应用失败', icon: 'none' })
        })
    },
    sceneSave() {
      if (!this.deviceHost) return
      if (this.controlsDisabled) {
        uni.showToast({ title: '设备已关机', icon: 'none' })
        return
      }
      const slot = parseInt(this.sceneSlot, 10)
      const q = `slot=${encodeURIComponent(String(slot))}`
      this.requestJson({ path: '/api/scene/save', method: 'POST', query: q, timeout: 2000, retries: 1 })
        .then(() => {
          uni.showToast({ title: '已保存', icon: 'none' })
        })
        .catch((e) => {
          uni.showToast({ title: e.message || '保存失败', icon: 'none' })
        })
    },
    onSsmPicker(e) {
      const idx = parseInt(e.detail.value, 10)
      const opt = this.ssmOptions[idx]
      if (opt) this.ssm = opt.value
    },
    applyConfig() {
      if (!this.deviceHost) return
      const q = `ssm=${encodeURIComponent(String(this.ssm))}`
      this.requestJson({ path: '/api/config', method: 'POST', query: q, timeout: 1600, retries: 1 })
        .then((json) => {
          this.applyState(json, true)
        })
        .catch((e) => {
          uni.showToast({ title: e.message || '配置失败', icon: 'none' })
        })
    },
    onEffectPicker(e) {
      const idx = parseInt(e.detail.value, 10)
      const opt = this.effectOptions[idx]
      if (!opt) return
      this.uiEffect = opt.value
      if (this.controlsDisabled) {
        uni.showToast({ title: '设备已关机', icon: 'none' })
        return
      }
      const q = `name=${encodeURIComponent(opt.value)}`
      this.requestJson({ path: '/api/effect', method: 'POST', query: q, timeout: 1600, retries: 1 })
        .then((json) => {
          this.applyState(json, true)
        })
        .catch((e2) => {
          uni.showToast({ title: e2.message || '切换失败', icon: 'none' })
        })
    },
    onCctToggle(e) {
      this.uiCctOn = !!e.detail.value
      this.scheduleLightSync()
    },
    onWsToggle(e) {
      this.uiWsOn = !!e.detail.value
      this.scheduleLightSync()
    },
    onScToggle(e) {
      this.uiScOn = !!e.detail.value
      this.scheduleLightSync()
    },
    toggleCct() {
      if (this.controlsDisabled) return
      this.uiCctOn = !this.uiCctOn
      this.scheduleLightSync()
    },
    toggleRgb() {
      if (this.controlsDisabled) return
      this.uiWsOn = !this.uiWsOn
      this.scheduleLightSync()
    },
    toggleSolidCycle() {
      if (this.controlsDisabled) return
      this.uiScOn = !this.uiScOn
      this.scheduleLightSync()
    },
    onCtChanging(e) {
      this.uiCt = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onCtChange(e) {
      this.uiCt = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onBChanging(e) {
      this.uiB = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onBChange(e) {
      this.uiB = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onWbChanging(e) {
      this.uiWb = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onWbChange(e) {
      this.uiWb = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onBsChanging(e) {
      this.uiBs = parseFloat(e.detail.value)
      this.scheduleLightSync()
    },
    onBsChange(e) {
      this.uiBs = parseFloat(e.detail.value)
      this.scheduleLightSync()
    },
    onScsChanging(e) {
      this.uiScs = parseFloat(e.detail.value)
      this.scheduleLightSync()
    },
    onScsChange(e) {
      this.uiScs = parseFloat(e.detail.value)
      this.scheduleLightSync()
    },
    onCrChanging(e) {
      this.uiCr = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onCrChange(e) {
      this.uiCr = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onCgChanging(e) {
      this.uiCg = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onCgChange(e) {
      this.uiCg = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onCbChanging(e) {
      this.uiCb = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    onCbChange(e) {
      this.uiCb = parseInt(e.detail.value, 10)
      this.scheduleLightSync()
    },
    fetchWifiStatus() {
      if (!this.deviceHost) return
      this.requestJson({ path: '/api/wifi/status', method: 'GET', timeout: 2000, retries: 1 })
        .then((json) => {
          this.wifiStatus = json
        })
        .catch(() => {})
    },
    wifiScan() {
      if (!this.deviceHost) return
      this.requestJson({ path: '/api/wifi/scan', method: 'GET', timeout: 6000, retries: 0 })
        .then((json) => {
          this.wifiScanItems = (json && json.items) || []
          if (!this.wifiSsid && this.wifiSsidOptions.length) {
            this.wifiSsid = this.wifiSsidOptions[0].value
          }
        })
        .catch((e) => {
          uni.showToast({ title: e.message || '扫描失败', icon: 'none' })
        })
    },
    onWifiSsidPicker(e) {
      const idx = parseInt(e.detail.value, 10)
      const opt = this.wifiSsidOptions[idx]
      if (opt) this.wifiSsid = opt.value
    },
    wifiConnect() {
      if (!this.deviceHost) return
      const ssid = String(this.wifiSsid || '').trim()
      if (!ssid) {
        uni.showToast({ title: 'SSID 不能为空', icon: 'none' })
        return
      }
      const params = [`ssid=${encodeURIComponent(ssid)}`]
      const pwd = String(this.wifiPwd || '')
      if (pwd) params.push(`pwd=${encodeURIComponent(pwd)}`)
      this.requestJson({ path: '/api/wifi/config', method: 'POST', query: params.join('&'), timeout: 4000, retries: 0 })
        .then(() => {
          uni.showToast({ title: '已发送配网请求', icon: 'none' })
          setTimeout(() => this.fetchWifiStatus(), 600)
        })
        .catch((e) => {
          uni.showToast({ title: e.message || '配网失败', icon: 'none' })
        })
    },
    wifiForget() {
      if (!this.deviceHost) return
      this.requestJson({ path: '/api/wifi/forget', method: 'POST', timeout: 2000, retries: 0 })
        .then(() => {
          uni.showToast({ title: '已清除', icon: 'none' })
          setTimeout(() => this.fetchWifiStatus(), 600)
        })
        .catch((e) => {
          uni.showToast({ title: e.message || '清除失败', icon: 'none' })
        })
    },
    parseManualIndex() {
      const idx = parseInt(String(this.manualIndexInput || '').trim(), 10)
      if (isNaN(idx)) return null
      const max = this.manualIndexMax
      if (idx < 0 || idx > max) return null
      return idx
    },
    applyManualPixel() {
      if (!this.deviceHost) return
      if (this.controlsDisabled) {
        uni.showToast({ title: '设备已关机', icon: 'none' })
        return
      }
      const idx = this.parseManualIndex()
      if (idx === null) {
        uni.showToast({ title: '像素索引无效', icon: 'none' })
        return
      }
      const params = []
      params.push(`i=${encodeURIComponent(String(idx))}`)
      params.push(`r=${encodeURIComponent(String(parseInt(this.manualR, 10) || 0))}`)
      params.push(`g=${encodeURIComponent(String(parseInt(this.manualG, 10) || 0))}`)
      params.push(`b=${encodeURIComponent(String(parseInt(this.manualB, 10) || 0))}`)
      params.push(`br=${encodeURIComponent(String(parseInt(this.manualBr, 10) || 0))}`)
      params.push(`on=${encodeURIComponent(this.manualOn ? 'true' : 'false')}`)
      this.requestJson({ path: '/px', method: 'POST', query: params.join('&'), timeout: 2000, retries: 1 })
        .then(() => {
          uni.showToast({ title: '已应用', icon: 'none' })
        })
        .catch((e) => {
          uni.showToast({ title: e.message || '设置失败', icon: 'none' })
        })
    },
    loadPixelsState() {
      if (!this.deviceHost) return
      this.requestJson({ path: '/pixels_state', method: 'GET', timeout: 6000, retries: 0 })
        .then((json) => {
          const items = (json && json.items) || []
          this.pixelsStateLoaded = true
          this.pixelsStateCount = items.length
        })
        .catch((e) => {
          uni.showToast({ title: e.message || '同步失败', icon: 'none' })
        })
    },
    onManualOnToggle(e) {
      this.manualOn = !!e.detail.value
    },
    toggleManualOn() {
      if (this.controlsDisabled) return
      this.manualOn = !this.manualOn
    },
    openManual() {
      if (this.controlsDisabled) return
      this.manualVisible = true
    },
    closeManual() {
      this.manualVisible = false
    },
    onManualBrChanging(e) {
      this.manualBr = parseInt(e.detail.value, 10)
    },
    onManualBrChange(e) {
      this.manualBr = parseInt(e.detail.value, 10)
    },
    onManualRChanging(e) {
      this.manualR = parseInt(e.detail.value, 10)
    },
    onManualRChange(e) {
      this.manualR = parseInt(e.detail.value, 10)
    },
    onManualGChanging(e) {
      this.manualG = parseInt(e.detail.value, 10)
    },
    onManualGChange(e) {
      this.manualG = parseInt(e.detail.value, 10)
    },
    onManualBChanging(e) {
      this.manualB = parseInt(e.detail.value, 10)
    },
    onManualBChange(e) {
      this.manualB = parseInt(e.detail.value, 10)
    },
  },
}
</script>

<style>
.screen {
  min-height: 100vh;
  background: radial-gradient(circle at top, #1f2937 0, #020617 55%, #000 100%);
  color: #e5e7eb;
  padding: 28rpx;
}

.app {
  width: 100%;
}

.app-header {
  display: flex;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  gap: 18rpx;
  margin-bottom: 18rpx;
  flex-wrap: wrap;
}

.title-block {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 12rpx;
}

.logo-dot {
  width: 56rpx;
  height: 56rpx;
  border-radius: 999rpx;
  background: conic-gradient(from 180deg, #f97316, #22c55e, #3b82f6, #a855f7, #f97316);
  padding: 4rpx;
}

.logo-dot.small {
  width: 44rpx;
  height: 44rpx;
  padding: 3rpx;
}

.logo-inner {
  width: 100%;
  height: 100%;
  border-radius: 999rpx;
  background: radial-gradient(circle at 30% 20%, #facc15, #0f172a 55%, #020617 100%);
}

.title-text-main {
  font-size: 34rpx;
  font-weight: 600;
  letter-spacing: 0.04em;
}

.title-text-sub {
  font-size: 22rpx;
  color: #9ca3af;
}

.header-right {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 12rpx;
}

.device-status {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 10rpx;
  padding: 10rpx 14rpx;
  border-radius: 999rpx;
  border: 1rpx solid rgba(148, 163, 184, 0.45);
  background: rgba(15, 23, 42, 0.85);
}

.device-status-text {
  font-size: 24rpx;
  color: #e5e7eb;
}

.status-dot {
  width: 16rpx;
  height: 16rpx;
  border-radius: 999rpx;
  background: #9ca3af;
}

.status-dot.connected {
  background: #22c55e;
}

.status-dot.connecting {
  background: #f59e0b;
}

.status-dot.disconnected {
  background: #ef4444;
}

.device-ip {
  border-radius: 18rpx;
  padding: 16rpx;
  background: rgba(15, 23, 42, 0.85);
  border: 1rpx solid rgba(148, 163, 184, 0.25);
  margin-bottom: 18rpx;
}

.device-ip-row {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 12rpx;
  flex-wrap: wrap;
}

.device-ip-label {
  font-size: 24rpx;
  color: #9ca3af;
  min-width: 96rpx;
}

.layout {
  display: flex;
  flex-direction: row;
  gap: 18rpx;
  flex-wrap: wrap;
}

.card {
  flex: 1 1 520rpx;
  border-radius: 24rpx;
  padding: 18rpx 18rpx 20rpx;
  background: linear-gradient(145deg, rgba(15, 23, 42, 0.96), rgba(17, 24, 39, 0.98));
  border: 1rpx solid rgba(30, 64, 175, 0.45);
}

.card-inner {
  position: relative;
}

.card-header {
  display: flex;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  gap: 10rpx;
  margin-bottom: 12rpx;
  flex-wrap: wrap;
}

.card-title {
  font-size: 24rpx;
  font-weight: 600;
  letter-spacing: 0.08em;
  text-transform: uppercase;
  color: #9ca3af;
}

.card-header-actions {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 10rpx;
}

.card-tag {
  font-size: 22rpx;
  padding: 6rpx 12rpx;
  border-radius: 999rpx;
  border: 1rpx solid rgba(148, 163, 184, 0.4);
  background: rgba(15, 23, 42, 0.9);
  color: #9ca3af;
}

.status-main {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 16rpx;
  margin-top: 6rpx;
}

.preview-orb {
  width: 120rpx;
  height: 120rpx;
  border-radius: 999rpx;
  position: relative;
  border: 1rpx solid rgba(148, 163, 184, 0.35);
  overflow: hidden;
}

.preview-orb-color {
  position: absolute;
  inset: 0;
  opacity: 0.85;
}

.preview-orb-inner {
  position: absolute;
  inset: 14rpx;
  border-radius: 999rpx;
  background: radial-gradient(circle at 30% 20%, rgba(255, 255, 255, 0.12), rgba(0, 0, 0, 0.55));
}

.status-text {
  flex: 1;
}

.status-line {
  display: flex;
  flex-direction: row;
  justify-content: space-between;
  gap: 10rpx;
  margin-bottom: 6rpx;
}

.status-label {
  font-size: 24rpx;
  color: #9ca3af;
}

.status-value {
  font-size: 24rpx;
  color: #e5e7eb;
}

.status-meta {
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
  gap: 10rpx;
  margin-top: 14rpx;
}

.chip {
  display: flex;
  flex-direction: row;
  gap: 10rpx;
  align-items: center;
  padding: 8rpx 12rpx;
  border-radius: 999rpx;
  background: rgba(15, 23, 42, 0.9);
  border: 1rpx solid rgba(148, 163, 184, 0.22);
  font-size: 22rpx;
  color: #9ca3af;
}

.tag-row {
  display: flex;
  flex-direction: row;
  justify-content: space-between;
  align-items: center;
  margin-top: 12rpx;
  gap: 12rpx;
  flex-wrap: wrap;
}

.tag-row-left {
  font-size: 22rpx;
  color: #9ca3af;
}

.tag-row-right {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 12rpx;
  flex-wrap: wrap;
}

.pill {
  padding: 8rpx 14rpx;
  border-radius: 999rpx;
  border: 1rpx solid rgba(148, 163, 184, 0.35);
  background: rgba(15, 23, 42, 0.85);
  color: #e5e7eb;
  font-size: 22rpx;
}

.controls-column {
  display: flex;
  flex-direction: column;
  gap: 14rpx;
}

.section {
  border: 1rpx solid rgba(148, 163, 184, 0.22);
  border-radius: 18rpx;
  padding: 14rpx;
  background: rgba(2, 6, 23, 0.35);
}

.section-title {
  display: flex;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  gap: 10rpx;
  font-size: 24rpx;
  font-weight: 600;
  color: #e5e7eb;
  margin-bottom: 10rpx;
}

.field-row {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 10rpx;
  margin-top: 10rpx;
}

.field-left {
  flex: 0 0 180rpx;
}

.field-right {
  flex: 1;
}

.field-label {
  font-size: 24rpx;
  color: #e5e7eb;
}

.field-sub {
  margin-top: 4rpx;
  font-size: 22rpx;
  color: #6b7280;
}

.value {
  margin-top: 6rpx;
  font-size: 22rpx;
  color: #9ca3af;
}

.toggle {
  width: 96rpx;
  height: 50rpx;
  border-radius: 999rpx;
  background: rgba(15, 23, 42, 0.85);
  border: 1rpx solid rgba(148, 163, 184, 0.45);
  position: relative;
}

.toggle.on {
  border-color: rgba(249, 115, 22, 0.75);
  background: rgba(249, 115, 22, 0.18);
}

.toggle.disabled {
  opacity: 0.45;
}

.toggle-circle {
  width: 40rpx;
  height: 40rpx;
  border-radius: 999rpx;
  background: rgba(229, 231, 235, 0.95);
  position: absolute;
  top: 4rpx;
  left: 5rpx;
}

.toggle.on .toggle-circle {
  left: 50rpx;
  background: rgba(251, 191, 36, 0.95);
}

.btn {
  border-radius: 999rpx;
  padding: 10rpx 16rpx;
  border: 1rpx solid rgba(148, 163, 184, 0.45);
  background: rgba(15, 23, 42, 0.85);
  color: #e5e7eb;
  font-size: 24rpx;
  min-height: 72rpx;
  line-height: 52rpx;
}

.btn.btn-primary {
  background: linear-gradient(135deg, #f97316, #fbbf24);
  border-color: rgba(249, 115, 22, 0.3);
  color: #111827;
}

.btn.btn-ghost {
  background: rgba(15, 23, 42, 0.85);
  color: #e5e7eb;
}

.input {
  border-radius: 999rpx;
  border: 1rpx solid rgba(148, 163, 184, 0.45);
  padding: 12rpx 16rpx;
  font-size: 24rpx;
  color: #e5e7eb;
  min-height: 72rpx;
}

.input-dark {
  background: rgba(15, 23, 42, 0.85);
}

.select {
  padding: 12rpx 16rpx;
  border-radius: 999rpx;
  border: 1rpx solid rgba(148, 163, 184, 0.45);
  background: rgba(15, 23, 42, 0.85);
  color: #e5e7eb;
  font-size: 24rpx;
}

.pill-row {
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
  gap: 10rpx;
}

.color-row {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 12rpx;
}

.color-dot {
  width: 26rpx;
  height: 26rpx;
  border-radius: 999rpx;
  border: 1rpx solid rgba(148, 163, 184, 0.6);
}

.rgb-sliders {
  margin-top: 8rpx;
}

.scene-actions {
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
  gap: 10rpx;
  margin-top: 10rpx;
}

.wifi-row {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 10rpx;
  margin-top: 10rpx;
  flex-wrap: wrap;
}

.wifi-label {
  font-size: 22rpx;
  color: #9ca3af;
  min-width: 64rpx;
}

.wifi-status {
  margin-top: 10rpx;
  font-size: 22rpx;
  color: #9ca3af;
}

.flex-1 {
  flex: 1;
}

.empty-hint {
  font-size: 24rpx;
  color: #9ca3af;
  padding: 10rpx 0;
}

.error-text {
  margin-top: 10rpx;
  font-size: 22rpx;
  color: #fca5a5;
}

.hint-text {
  margin-top: 10rpx;
  font-size: 22rpx;
  color: #9ca3af;
}

.modal {
  position: fixed;
  left: 0;
  right: 0;
  top: 0;
  bottom: 0;
  background: rgba(0, 0, 0, 0.7);
  padding: 28rpx;
  z-index: 999;
}

.modal-inner {
  width: 100%;
  height: 100%;
  border-radius: 24rpx;
  background: linear-gradient(145deg, rgba(15, 23, 42, 0.96), rgba(17, 24, 39, 0.98));
  border: 1rpx solid rgba(30, 64, 175, 0.45);
  padding: 18rpx;
  overflow: auto;
}

.modal-header {
  display: flex;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  gap: 12rpx;
  flex-wrap: wrap;
  margin-bottom: 12rpx;
}

.modal-body {
  padding-bottom: 12rpx;
}
</style>
