# 安卓 App（ShowBox 控制台）

把电脑上的**本机控制面板**（`tools/ble_panel.py` + `tools/panel.html`，v2.2.0）完整移植到
安卓手机端。用 **uni-app 3 + Vue 3 + Vite** 编写，编译为 `app-plus` 原生 App（WebView 渲染
+ 原生能力桥接），**不需要微信认证**，装完即用。核心功能、业务流程与数据接口与桌面控制台
及固件 v2.2.0 保持一致。

| 项 | 值 |
| --- | --- |
| 应用名 | ShowBox 控制台 |
| 版本 | 2.2.0（versionCode 220） |
| uni-app 应用 ID | `__UNI__1E45AD0` |
| 运行要求 | Android 5.0（API 21）及以上；蓝牙模式需 BLE，WiFi 模式需与设备同 2.4 GHz 局域网 |
| 目标 SDK | targetSdkVersion 33，minSdkVersion 21 |
| 源码 | `mini-program/`（与微信小程序同一套工程，`app-plus` 平台） |

> 旧版 v1.0.0「展示盒控制器」只支持手输 IP 的 HTTP 控制，且调用了固件 v2.1.0 已删除的
> `/px`、`/pixels_state` 逐像素接口；本版已**移除这些失效调用**并补齐蓝牙模式与全部桌面功能。

---

## 一、功能对照（桌面控制台 → 安卓 App）

| 桌面控制台能力 | 安卓 App | 说明 |
| --- | --- | --- |
| 一次扫描发现蓝牙 + WiFi 两种模式设备 | ✅ | BLE 扫描（5 s）与 UDP 8766 发现（1.6 s）并行 |
| 自动连接（优先 WiFi 局域网/AP，其次蓝牙） | ✅ | 扫描后自动接入，空闲 12 s 重扫 |
| 远程模式徽标 / 按模式自适应界面 | ✅ | 顶部连接条 + 模式徽标；蓝牙模式隐藏配网、显示说明卡 |
| 补光灯：开关 / 色温 2700–6500 K / 亮度 / 暖中冷预设 | ✅ | 大滑块 + 预设按钮 |
| 氛围灯：开关 / 亮度 / 7 种效果 / 主色 / 呼吸周期 / 常亮轮换 | ✅ | 效果宫格 + 色板 + RGB 滑块 |
| 旋转底座：正转 / 停止 / 反转 | ✅ | 三个大按钮 |
| 场景 1–4 保存 / 应用 | ✅ | 场景页 |
| 息屏模式 0–3 / 息屏时间 / 软开关 | ✅ | 分段选择 + picker + 电源大按钮 |
| WiFi 配网：扫描 2.4 GHz / 选网 / SSID+密码 / 连接 / 忘记 | ✅ | 仅 WiFi 模式（LAN 通道）显示 |
| 状态总览 + 控制日志 | ✅ | 状态页，日志按命令/OK/ERR 着色 |
| 乐观更新 + 防抖 + 状态代际守卫 | ✅ | 完整移植，见下文 |
| Windows 附近热点提示（`netsh`） | ⚠️ 改引导 | 安卓无等价免权限能力，改为「AP 热点配网」引导卡 |
| 逐像素手动调试 | ❌ 移除 | 固件 v2.1.0 已删 `/px`，桌面面板本身也不支持 |

**数据接口完全兼容**：BLE GATT UUID、命令语法、HTTP `/api/*` 路径与参数、UDP 发现协议、
状态 JSON 字段均与固件 v2.2.0 一致（见 [ble.md](ble.md)、[api.md](api.md)），固件无需任何改动。

---

## 二、架构与移植映射

桌面控制台是「Python 后端（bleak + HTTP 服务）+ 浏览器前端」两层；安卓端把这两层**合并进
一个 Vue 工程**，用平台原生能力替代 Python 依赖：

```
mini-program/src/
├── utils/
│   ├── protocol.js      # 协议常量 + 纯函数（UUID/命令/UTF-8/防抖键），可 Node 单测
│   ├── ble.js           # BLE 通道：uni BLE API（替代 bleak）
│   ├── lan.js           # WiFi 通道：uni.request（HTTP）+ Native.js DatagramSocket（UDP 发现）
│   └── permissions.js   # 安卓运行时权限 / 系统设置跳转（Native.js）
├── store/console.js     # 状态仓库：合并桌面 Worker + 前端乐观更新逻辑（Vue reactive）
├── components/          # conn-header（连接条）/ notice-bar（引导提示）
└── pages/
    ├── control/         # 控制：补光 / 氛围 / 底座
    ├── scene/           # 场景：场景预设 / 息屏 / 软开关
    ├── device/          # 设备：扫描连接 / WiFi 配网 / AP 引导 / 手动 IP
    └── status/          # 状态：状态总览 / 控制日志
```

| 桌面模块 | 安卓替代 | 原因 |
| --- | --- | --- |
| `bleak`（WinRT BLE） | `uni.openBluetoothAdapter` / `createBLEConnection` / `writeBLECharacteristicValue` 等 | 浏览器/WebView 无 bleak，用 uni 封装的安卓 BLE |
| `http.client` + `ThreadingHTTPServer` | `uni.request` | 无需本机 HTTP 中转，App 直接请求设备 |
| `socket` UDP 广播 + `ipconfig` 解析子网 | Native.js `java.net.DatagramSocket` + `WifiManager` 读 IP/掩码 | WebView 无 UDP，用安卓原生 socket |
| `netsh wlan show networks`（附近热点） | 「AP 热点配网」引导卡 + 跳转系统 WiFi 设置 | 安卓 10+ 扫描 WiFi 需定位权限且受限，改为引导手动连接 |
| `pywebview` / WebView2 桌面窗口 | uni-app `app-plus` 原生壳 | 平台壳不同 |
| `panel.html` 三栏 grid + hover 微动效 | 底部 tabBar 四页 + flex-wrap 响应式卡片 | 小屏/触屏重排，见第四节 |
| `asyncio` 独立线程 + 锁 | JS 单线程事件循环 + Promise | 无需线程锁；竞态用代际守卫处理 |

---

## 三、无法直接复用的模块与关键改动

### 无法直接复用（已重写或移除）

1. **整个 Python 后端**（`ble_panel.py`）：bleak、本机 HTTP 服务、asyncio 线程、`ipconfig`/
   `netsh` 子进程、PyInstaller/pywebview 打包——安卓上全部不存在，用 uni API + Native.js 重写。
2. **桌面 CSS/布局**（`panel.html` 的 `<style>`）：1400px 三栏 grid、`hover` 发光、`<input type=color>`、
   `<select>`、`confirm()`、`toast` DOM——触屏端不适用，重写为移动组件。
3. **`<input type="color">` 取色器**：安卓 WebView 支持差，改为**色板 + RGB 三滑块**（固件要求
   `cr/cg/cb` 同时给出，已保证原子下发）。
4. **旧 App 的 `/px`、`/pixels_state` 逐像素页**：固件 v2.1.0 已删除这些路由（返回 404），移除。
5. **`netsh` 附近热点自动提示**：安卓无免权限等价能力，改为引导卡。

### 关键改动（保留业务语义）

- **状态代际守卫**（移植 `_state_gen`）：LAN 每次下发命令 `gen+1`；轮询/刷新发起前记录代际，
  返回时若代际已变则丢弃旧快照；只有最新命令的响应可写状态。**修复了桌面版曾出现的
  「切换后 UI 短暂回退旧值」竞态**，已用 Node mock 测试复现并验证（见第六节）。
- **乐观 hold**（移植 `panel.html`）：滑块 500 ms、离散控件 2 s、软关机 3 s、颜色/预设 1.5 s；
  设备确认乐观值即提前释放；命令失败或设备回 `ERR` 时立即放弃乐观值并回读真实状态。
- **灯光防抖**：140 ms 内多个滑块补丁合并为一条 `light?` 命令，避免高频写满 BLE 4 槽队列。
- **BLE 事件链路**：订阅 Event 通知，`OK/ERR/CHG` 触发 30 ms 合并读 State；连接 3 次重试、
  MTU 协商 247（长读取由安卓 BLE 栈自动分片）。
- **LAN 轮询**：0.45 s 读 `/api/status` + ≥1 s 读 `/api/wifi/status`；`wifi/scan` 期间暂停轮询
  （15 s 超时）；连续 3 次失败判掉线并按自动连接策略重扫。
- **命令长度校验**：BLE ≤240 字节、LAN ≤600 字节，与固件一致。
- **软关灯锁定**：`softOff` 时锁定灯光/底座/场景/息屏，仅电源可操作（对齐固件 409 / `ERR:soft_off`）。

---

## 四、移动端交互与屏幕适配

- **导航**：底部原生 tabBar 四页（控制 / 场景 / 设备 / 状态），替代桌面三栏平铺；未连接时
  顶部连接条可点按直达「设备」页。
- **触屏目标**：按钮/开关/效果格 ≥44 px，滑块 thumb 24 px；`hover` 微动效改为 `active` 高亮。
- **输入体验**：`<select>` → uni `picker`（息屏时间、WiFi 列表）；`confirm()` → `uni.showModal`
  （忘记配网二次确认）；`toast` → `uni.showToast`；SSID/密码输入框带 `maxlength` 与字节校验。
- **小屏布局**：卡片 `flex: 1 1 330px` + `flex-wrap`——竖屏单列、横屏/平板自动双列或多列；
  `rpxCalcMaxDeviceWidth: 960` 防止大屏 rpx 过度放大。
- **横竖屏切换**：manifest `screenOrientation` 允许四个方向；布局随宽度自适应重排，无需重启。
- **亮屏保持**：连接时可选 `uni.setKeepScreenOn`，方便边看手办边调光（可关）。

---

## 五、安卓权限与后台运行机制

### 权限（按系统版本分流，targetSdk 33）

| 权限 | 用途 | 触发 |
| --- | --- | --- |
| `BLUETOOTH_SCAN` / `BLUETOOTH_CONNECT` | Android 12+（API 31+）扫描/连接 BLE | 运行时弹窗（「附近的设备」） |
| `ACCESS_FINE_LOCATION`（maxSdk 30） | Android 6–11 BLE 扫描结果依赖定位 | 运行时弹窗；多数机型还需系统位置服务开启 |
| `INTERNET` / `ACCESS_NETWORK_STATE` / `ACCESS_WIFI_STATE` | 局域网 HTTP / UDP 发现 | 安装期授予，无弹窗 |
| `CHANGE_WIFI_STATE` | UDP 广播 `MulticastLock` | 安装期授予 |
| `usesCleartextTraffic: true` | 允许 `http://内网IP` 明文请求 | Android 9+ 默认禁明文，必须开启 |

- 权限被永久拒绝时引导跳转「系统设置 → 应用 → 权限」；`BLUETOOTH_SCAN` 带 `neverForLocation`
  声明（不推导物理位置）。
- **AP 热点配网**：Android 10+ 应用**不能静默加入任意 WiFi**，引导用户到系统 WiFi 设置手动连接
  开放热点 `ShowBox_XXXX`，再回 App 连接 `192.168.4.1` 下发凭据。

### 后台运行

- **退后台**（`App.onHide` → `store.pause()`）：停止 LAN 轮询与自动重扫、立即发出积压灯光命令；
  BLE 连接交由系统维持。**不做常驻前台服务**——控制器类 App 无需后台保活，省电且避免安卓
  后台限制。
- **回前台**（`App.onShow` → `store.resume()`）：刷新设备真实状态、恢复轮询；后台期间 BLE 若被
  系统断开则按自动连接策略重扫重连。
- 已知取舍：后台期间不实时同步状态（回前台立即补齐），见第七节限制。

---

## 六、构建、打包与验证

### 本地编译验证（无需安卓 SDK）

```bash
cd mini-program
npm install
npm run build:app     # 编译 app-plus 资源 → dist/build/app（验证安卓条件代码）
npm run build:h5      # 编译 H5 → dist/build/h5（浏览器预览，仅局域网手动 IP）
npm test              # Node mock 回归测试：竞态/乐观 hold/防抖/BLE 事件/长度校验
```

`npm test` 覆盖 8 项：LAN 两类竞态、乐观 hold 释放、ERR 回读、灯光防抖、wifi/scan、
BLE 事件链路、命令长度校验，全部通过。

### 打出 APK（需 HBuilderX / DCloud）

本仓库只提供源码与编译产物，**APK 需 DCloud 云打包或本地安卓打包环境**（本机无安卓 SDK）：

1. HBuilderX 导入 `mini-program/`（或 `dist/build/app`）；
2. 「发行 → 原生 App-云打包」，选 Android，使用 `manifest.json` 的权限与图标配置；
3. 打包产物即 `ShowBox 控制台` APK，作为 Release 附件发布（二进制不入库）。

图标由 `tools/icon/ShowBox_1024.png` 生成各密度（`src/static/icons/android-{72,96,144,192}.png`）。

---

## 七、已知限制

- **APK 依赖 DCloud 云打包**：本环境无安卓 SDK/HBuilderX，无法直接产出 APK；已验证 app-plus
  资源编译通过，打包步骤见上。
- **UDP 发现需真机验证**：Native.js `DatagramSocket` 已编译进产物，但广播收发受机型/路由器
  （AP 隔离、组播过滤）影响；扫描不到时用「手动连接」输入 IP 兜底。
- **后台不实时同步**：退后台停轮询（省电），回前台才刷新；非常驻前台服务。
- **AP 热点需手动加入**：Android 10+ 无法静默连接任意 WiFi，需用户在系统设置手动连接热点。
- **Android 11- 扫描需定位**：部分机型还需系统位置服务开启，否则 BLE 扫描结果为空。
- **蓝牙单连接**：固件按一个中心设备维护，若电脑面板/其他手机已连接，App 连接会失败。
- **仅 2.4 GHz、无鉴权**：与固件同一安全模型，仅限可信局域网，勿做公网映射。
- **iOS 未适配**：Native.js UDP/权限为安卓专属；iOS 需另行实现（uni BLE 可跨平台，UDP 需插件）。
- **H5 预览受限**：浏览器无 BLE/UDP，仅支持局域网手动 IP 控制，用于界面预览。

---

## 八、与微信小程序的关系

- 微信小程序（`mp-weixin` 构建）**未完成微信认证，正式版不可用**；且小程序无法直连
  `http://内网IP`（域名白名单）、无 UDP/BLE 原生桥接受限。
- 本安卓 App 是同一套工程按 `app-plus` 平台打包的结果，**不受微信域名白名单限制**，
  是当前推荐的手机端方案。小程序构建细节见 [mini-program.md](mini-program.md)。