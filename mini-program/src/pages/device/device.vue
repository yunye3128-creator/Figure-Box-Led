<template>
  <view class="wrap">
    <conn-header />
    <notice-bar />

    <!-- 连接管理 -->
    <view class="card">
      <view class="card-head">
        <view>
          <view class="card-title">连接设备</view>
          <view class="sub">一次扫描同时发现蓝牙模式与 WiFi 模式设备</view>
        </view>
        <button class="btn small" :disabled="s.scanning || s.connecting" @click="store.scan(true)">
          {{ s.scanning ? '扫描中…' : '扫描设备' }}
        </button>
      </view>

      <view v-if="s.bleSupported && !s.blePermGranted" class="perm-box">
        <view class="hint" style="margin-top: 0">{{ s.permMessage || '扫描蓝牙需要授权：安卓 12+ 授「附近的设备」+「位置」，安卓 11- 授「位置」（仅系统要求，App 不获取您的位置）。' }}</view>
        <view class="btn-row">
          <button class="btn small primary" @click="store.scan(true)">授予权限并扫描</button>
          <button class="btn small ghost" @click="openLocation">打开定位设置</button>
          <button class="btn small ghost" @click="openSettings">应用权限设置</button>
        </view>
      </view>
      <view v-if="s.bleSupported" class="hint">蓝牙模式提示：ShowBox 是 BLE 设备，<text style="color:#fde68a">无需在系统设置里配对</text>（若已配对请先「取消配对/忽略」），由本 App 直接扫描连接。扫描需开启系统「位置信息/定位服务」开关；扫不到时请确认设备处于蓝牙模式、已上电并靠近手机。</view>
      <view v-if="!s.bleSupported" class="hint">当前平台不支持蓝牙（H5 预览仅支持局域网手动 IP 连接）；蓝牙控制请使用安卓 App。</view>

      <view class="switch-row">
        <view>
          <view class="label">自动连接</view>
          <view class="label-sub">扫描后优先接入 WiFi 模式设备，空闲 12 秒重扫</view>
        </view>
        <view class="switch" :class="{ on: s.autoConnect }" @click="store.setAutoConnect(!s.autoConnect)">
          <view class="knob"></view>
        </view>
      </view>
      <view class="switch-row">
        <view>
          <view class="label">连接时保持亮屏</view>
          <view class="label-sub">方便边看手办边调光</view>
        </view>
        <view class="switch" :class="{ on: s.keepAwake }" @click="store.setKeepAwake(!s.keepAwake)">
          <view class="knob"></view>
        </view>
      </view>

      <view v-if="!s.devices.length" class="empty">
        <text>{{ s.scanning ? '正在扫描…' : '未发现设备，点击右上角「扫描设备」' }}</text>
        <text v-if="!s.scanning && s.bleSupported && s.scanStats.total > 0" style="color:#fde68a">（已扫到附近蓝牙 {{ s.scanStats.total }} 个，但无 ShowBox——请确认设备处于蓝牙模式、已上电、靠近手机）</text>
        <text v-if="!s.scanning && s.bleSupported && s.scanStats.total === 0 && s.blePermGranted" style="color:#fde68a">（附近蓝牙设备 0 个——请开启系统定位服务后重扫）</text>
      </view>
      <view v-for="d in s.devices" :key="d.id" class="device-row" :class="{ selected: s.selectedId === d.id }" @click="s.selectedId = d.id">
        <view class="radio"></view>
        <view class="info">
          <view class="label">{{ d.label }}</view>
        </view>
      </view>

      <view class="btn-row">
        <button v-if="!s.connected" class="btn primary block" :disabled="s.connecting || !s.selectedId" @click="connectSelected">
          {{ s.connecting ? '连接中…' : '连接' }}
        </button>
        <button v-else class="btn danger block" @click="store.disconnect()">断开</button>
      </view>
      <view v-if="s.lastError && !s.connected" class="hint" style="color: #fca5a5">最近错误：{{ s.lastError }}</view>
    </view>

    <!-- WiFi 配网（仅 WiFi 模式 / LAN 通道） -->
    <view v-if="s.connected && s.transport === 'lan'" class="card">
      <view class="card-head">
        <view>
          <view class="card-title">WiFi 配网</view>
          <view class="sub">WiFi 模式专用 · 局域网 / AP 热点下发 2.4 GHz 凭据</view>
        </view>
        <text class="pill" :class="wifiBadge.cls">{{ wifiBadge.text }}</text>
      </view>
      <view class="wifi-status">{{ wifiText }}</view>
      <view :class="{ locked: wifiLocked }">
        <view class="btn-row" style="margin-top: 0">
          <button class="btn small" :disabled="wifiLocked" @click="store.wifiScanNetworks()">
            {{ s.wifiBusy === 'scan' ? '扫描中…' : '扫描 WiFi' }}
          </button>
        </view>
        <picker v-if="wifiOptions.length" :range="wifiOptions" :value="wifiIndex" :disabled="wifiLocked" @change="onWifiPick">
          <view class="select-like" style="margin-top: 8px">
            <text>{{ wifiSsid || '选择附近 WiFi（' + wifiOptions.length + ' 个）' }}</text>
            <text class="arrow">▼</text>
          </view>
        </picker>
        <view class="wifi-form">
          <input class="input" v-model="wifiSsid" :maxlength="32" placeholder="WiFi 名称（SSID，2.4 GHz）"
            placeholder-class="input-placeholder" :disabled="wifiLocked" />
          <input class="input" v-model="wifiPwd" password :maxlength="64" placeholder="WiFi 密码（开放网络留空）"
            placeholder-class="input-placeholder" :disabled="wifiLocked" />
        </view>
        <view class="btn-row">
          <button class="btn small primary" :disabled="wifiLocked || !wifiSsid" @click="store.wifiJoin(wifiSsid, wifiPwd)">连接 WiFi</button>
          <button class="btn small ghost" :disabled="wifiLocked" @click="confirmForget">忘记 / 重新配网</button>
        </view>
      </view>
      <view class="hint">仅支持 2.4 GHz。配网期间设备热点保持，联网成功后关闭热点并切到家庭 WiFi——此时请把手机 Wi-Fi 切回原网络，再回本页重新扫描连接；失败 60 秒后自动回退热点。</view>
    </view>

    <!-- 蓝牙模式说明 -->
    <view v-if="s.connected && s.transport === 'ble'" class="card">
      <view class="card-head">
        <view>
          <view class="card-title">蓝牙模式</view>
          <view class="sub">仅 BLE 远程控制 · 不启用 WiFi</view>
        </view>
        <text class="pill ok">蓝牙模式</text>
      </view>
      <view class="hint" style="margin-top: 0">当前设备与 WiFi 完全解耦：不开启配网热点、不连接路由器，也不提供 HTTP 接口与 UDP 发现，因此本页不显示 WiFi 配网。</view>
      <view class="hint">如需 WiFi 配网或局域网控制，请在设备 OLED 菜单「连接方式」中切换为「WiFi 模式」并重启，再回本页扫描「· WiFi 模式」设备连接。</view>
    </view>

    <!-- AP 热点配网引导（安卓无法静默加入任意 WiFi，需系统设置手动连接） -->
    <view v-if="!(s.connected && s.device && s.device.address === '192.168.4.1')" class="card">
      <view class="card-head">
        <view>
          <view class="card-title">设备热点配网（AP）</view>
          <view class="sub">WiFi 模式设备无凭据 / 配网失败时开启 ShowBox_XXXX</view>
        </view>
      </view>
      <view class="hint" style="margin-top: 0">
        ① 打开系统 WiFi 设置，连接设备开放热点 ShowBox_XXXX（无密码；安卓 10+ 应用不能替您自动加入，需手动选择，若提示「无法访问互联网」请选择保持连接）；
        ② 回到本 App 点「连接 192.168.4.1」或重新扫描；
        ③ 在上方「WiFi 配网」卡片下发家庭 WiFi 凭据，成功后把手机 Wi-Fi 切回原网络再扫描。
      </view>
      <view class="btn-row">
        <button class="btn small" @click="openWifi">打开 WiFi 设置</button>
        <button class="btn small primary" :disabled="s.connecting" @click="store.connect('lan:192.168.4.1:80')">连接 192.168.4.1</button>
      </view>
    </view>

    <!-- 手动 IP 直连（UDP 发现被路由/AP 隔离拦截时的兜底） -->
    <view class="card">
      <view class="card-head">
        <view>
          <view class="card-title">手动连接（局域网）</view>
          <view class="sub">扫描不到时，用 OLED / 桌面面板上显示的 IP 直连</view>
        </view>
      </view>
      <input class="input" v-model="manualInput" placeholder="例如 192.168.1.50 或 192.168.1.50:8080"
        placeholder-class="input-placeholder" confirm-type="done" @confirm="connectManual" />
      <view class="btn-row">
        <button class="btn small primary" :disabled="s.connecting" @click="connectManual">连接此地址</button>
      </view>
      <view class="hint">部分路由器开启 AP 隔离 / 组播过滤时 UDP 发现不可用，手动 IP 仍可控制；手机需与设备在同一 2.4 GHz 局域网。</view>
    </view>
  </view>
</template>

<script>
import { store } from '../../store/console.js'
import { openWifiSettings, openAppSettings, openLocationSettings } from '../../utils/permissions.js'
import ConnHeader from '../../components/conn-header.vue'
import NoticeBar from '../../components/notice-bar.vue'

export default {
  components: { ConnHeader, NoticeBar },
  data() {
    return {
      store,
      wifiSsid: '',
      wifiPwd: '',
      manualInput: store.s.manualHost || '',
    }
  },
  computed: {
    s() { return this.store.s },
    state() { return this.s.state },
    wifiLocked() { return !this.s.connected || this.s.transport !== 'lan' || !this.state || !!this.s.wifiBusy },
    wifiItems() { return this.s.wifiScan || [] },
    wifiOptions() {
      return this.wifiItems.filter((x) => x && x.ssid).map((x) => {
        const rssi = typeof x.rssi === 'number' ? x.rssi + ' dBm' : '--'
        return x.ssid + ' (' + rssi + ' · ' + (x.secure ? '加密' : '开放') + ')'
      })
    },
    wifiIndex() {
      const i = this.wifiItems.findIndex((x) => x.ssid === this.wifiSsid)
      return i >= 0 ? i : 0
    },
    wifiBadge() {
      const s = this.s
      const st = this.state
      if (s.connected && s.transport === 'ble') return { text: '未启用', cls: '' }
      if (s.connected && !st) return { text: '读取中', cls: '' }
      if (s.connected && s.transport === 'lan' && st) {
        if (st.staConnected) return { text: '已联网', cls: 'ok' }
        if (st.staConnecting) return { text: '连接中…', cls: '' }
        if (st.provisioning) return st.staFailed ? { text: '连接失败', cls: 'err' } : { text: '等待配网', cls: 'ok' }
        if (st.staFailed) return { text: '连接失败', cls: 'err' }
        return { text: '未联网', cls: '' }
      }
      return { text: '未连接', cls: '' }
    },
    wifiText() {
      const s = this.s
      const st = this.state
      let text = '连接 WiFi 模式设备（局域网 / AP 热点）后，可扫描并配置 2.4 GHz WiFi。'
      if (s.connected && s.transport === 'ble') {
        text = '当前为蓝牙模式：设备不启用 WiFi，也不提供 WiFi 配网。'
      } else if (s.connected && !st) {
        text = '正在读取设备状态…'
      } else if (st && s.transport === 'lan') {
        if (st.staConnected) {
          text = '已连接 WiFi，IP：' + (st.staIp || '获取中') + '；AP 热点已关闭，可通过局域网控制。'
        } else if (st.staConnecting) {
          text = '正在连接 WiFi（最长 60 秒）；期间设备热点保持开启，失败会自动回退热点。'
        } else if (st.provisioning) {
          text = st.staFailed
            ? '上次连接失败（错误码 ' + st.staFailCode + '），已回退热点 ' + (st.apSsid || 'ShowBox_XXXX') + ' · ' + (st.apIp || '192.168.4.1')
            : '设备热点 ' + (st.apSsid || 'ShowBox_XXXX') + ' · ' + (st.apIp || '192.168.4.1') + '，可扫描 2.4 GHz WiFi 下发凭据。'
        } else if (st.staFailed) {
          text = '上次 WiFi 连接失败（错误码 ' + st.staFailCode + '），请重新配网。'
        } else {
          text = '等待设备网络就绪后重试；若设备热点已开启，请先让手机连接该热点。'
        }
      }
      if (s.wifiBusy === 'scan') text = '正在扫描附近 WiFi（约 2–5 秒）…'
      else if (s.wifiBusy === 'config') text = '指令已发送，等待设备回执…'
      return text
    },
  },
  methods: {
    connectSelected() {
      if (!this.s.selectedId) return
      this.store.connect(this.s.selectedId)
    },
    connectManual() {
      this.store.connectManual(this.manualInput)
    },
    onWifiPick(e) {
      const it = this.wifiItems[Number(e.detail.value)]
      if (it && it.ssid) this.wifiSsid = it.ssid
    },
    confirmForget() {
      uni.showModal({
        title: '忘记 / 重新配网',
        content: '确认清除设备已保存的 WiFi 凭据并重新开启配网热点？请保持手机连接在设备热点或同一局域网。',
        confirmText: '清除',
        confirmColor: '#ef4444',
        success: (res) => {
          if (res.confirm) this.store.wifiForget()
        },
      })
    },
    openWifi() {
      if (!openWifiSettings()) uni.showToast({ title: '请手动打开系统 WiFi 设置', icon: 'none' })
    },
    openSettings() {
      openAppSettings()
    },
    openLocation() {
      if (!openLocationSettings()) uni.showToast({ title: '请手动打开系统定位设置', icon: 'none' })
    },
  },
}
</script>

<style scoped>
.perm-box {
  border: 1px solid rgba(251, 191, 36, 0.35);
  background: rgba(251, 191, 36, 0.06);
  border-radius: 10px;
  padding: 10px;
  margin-bottom: 8px;
}
</style>