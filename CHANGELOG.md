# 变更记录

格式参考 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/)，
版本号遵循 [语义化版本](https://semver.org/lang/zh-CN/)。

## [未发布]

### 新增

- **安卓 App 移植桌面控制台 v2.2.0**（`mini-program/`，uni-app `app-plus`，应用名
  「ShowBox 控制台」2.2.0 / versionCode 220）：蓝牙模式 BLE + WiFi 模式局域网/AP 双通道，
  一次扫描发现两种模式设备、自动连接、按模式自适应界面；补光/氛围/底座/场景/息屏/软开关、
  WiFi 配网、状态总览与控制日志全部对齐桌面面板。底部 tabBar 四页（控制/场景/设备/状态），
  触屏目标 ≥44px、flex-wrap 响应式适配横竖屏与平板。
- 移植桌面版**状态代际守卫 + 乐观 hold + 140ms 灯光防抖**，修复「切换后 UI 短暂回退旧值」
  竞态；新增 `mini-program/test/store.test.mjs` Node mock 回归测试（8 项全过）。
- 安卓权限按版本分流（12+ 附近设备 / 11- 定位）、`usesCleartextTraffic` 明文放行、
  退后台停轮询/回前台刷新重连；AP 热点配网改为系统 WiFi 设置引导。

### 变更

- 重写 `docs/app.md` 为完整移植说明（功能对照、无法复用模块、关键改动、权限/后台、已知限制）；
  更新 `docs/mini-program.md`、`mini-program/README.md`、README 手机端描述。

### 修复

- **安卓 BLE 连接成功后控制页一直置灰**：部分机型连接/开启 notify 后立即发起首次 GATT 状态读取会
  丢失，需锁屏再解锁触发 `resume()` 重新读取才恢复。`_bleReadState()` 现支持重试；BLE 连接建立后
  延时 300 ms 再读，失败自动重试 3 次（每次 2 s 超时、间隔 500 ms），不再依赖锁屏/解锁。版本升
  2.2.6/226。
- **安卓 App 蓝牙扫描始终无结果**：`BleTransport.scan()` 每次扫描结束都会调用
  `uni.offBluetoothDeviceFound()` 注销监听，但 uni-app App（`uni-app-plus`）运行时并未实现该
  API（`plus.bluetooth` 也无对应 off 方法），调用会抛 `TypeError`，导致已经扫到的设备在返回前
  被整体丢弃。改为**只注册一次**持久设备发现监听、扫描时切换处理器；同时兼容回调参数的
  `{devices}`/数组两种形态，并用 `uni.getBluetoothDevices()` 兜底合并漏报设备。扫描异常现在
  会写入 `lastError` 并在手动扫描时 toast 提示。版本升 2.2.5/225。
- **安卓真机「无法授权位置权限」**：`sdkInt()` 早先用 `plus.android.getAttribute` 读
  `Build.VERSION.SDK_INT` 静态字段取不到值而返回 0，使 Android 12+ 误走旧分支请求
  `ACCESS_FINE_LOCATION`；该权限在清单中带 `maxSdkVersion="30"`，于 12+（API 31+）被系统
  剥离，运行时请求未声明权限导致无法授予。改为 importClass 后直接读静态属性（多重兜底+缓存），
  12+ 正确请求「附近的设备」(BLUETOOTH_SCAN/CONNECT)；并去掉位置权限的 maxSdkVersion 上限、
  补 `ACCESS_COARSE_LOCATION` 作兜底，权限失败提示附带检测到的 API 级别便于排查。
- **安卓真机「打包时未添加 bluetooth 模块」**：uni-app App 端 BLE API 需在 `manifest.json`
  的 `app-plus.modules` 启用 `"Bluetooth": {}`（原为空），补上后 BLE 扫描可用。
- **云打包「Manifest merger failed / 权限重复」**：Bluetooth 模块会自动声明
  BLUETOOTH/BLUETOOTH_ADMIN/BLUETOOTH_SCAN，与手动声明冲突致 gradle 合并失败；移除手动
  声明的这三条交由模块提供，保留 BLUETOOTH_CONNECT 与定位/网络权限。App 版本随之升至 2.2.3/223。
- **安卓蓝牙模式扫描不到 ShowBox**：BLE 扫描结果在多数机型（尤其国产 ROM）依赖定位权限+
  位置服务。改为所有安卓版本扫描均请求定位权限（12+ 附近设备+精/粗定位，11- 精/粗定位），
  授权后校验系统位置服务开关并提供「打开定位设置」跳转；扫描改 `allowDuplicatesKey:true`+
  `powerLevel:high`、名称大小写不敏感、新增「附近蓝牙设备数/ShowBox 数」诊断。设备页补充
  「ShowBox 为 BLE 设备无需系统配对（已配对请取消），由 App 直接扫描连接」引导。版本升 2.2.4/224。

### 移除

- 旧安卓 App（v1.0.0）调用的 `/px`、`/pixels_state` 逐像素接口（固件 v2.1.0 已删除，返回 404）。

### 已知限制

- APK 需 HBuilderX/DCloud 云打包（本环境无安卓 SDK），已验证 `build:app`/`build:h5` 编译通过；
  UDP 发现与 BLE 需真机验证；后台不实时同步、AP 热点需手动加入、iOS 未适配。详见 docs/app.md。

## [2.2.0] - 2026-12-23

### 破坏性变更

- **蓝牙模式与 WiFi 模式完全解耦，二选一**：首次开机在 OLED 菜单选择（NVS
  `wifi/mode`，老设备无需重新配置），切换时清除已保存 WiFi 凭据并重启生效。
  - 蓝牙模式只启用 BLE GATT，不初始化 WiFi（无热点、无 HTTP、无 UDP 发现）；
  - WiFi 模式只启用 WiFi（AP 配网 + 局域网 HTTP + UDP 发现），不启用 BLE。
- 移除 BLE Data 特征（`6f1a0004-…`）与 `wifi/*` 命令（返回 `ERR:not_supported`）；
  WiFi 扫描与配网只在 WiFi 模式经 HTTP `/api/wifi/*` 完成。
- 状态 JSON `connMode` 取值改为 `ble`/`wifi`，新增 `wifiEnabled`。
- OLED 菜单「重新配网」更名为「连接方式」。

### 新增

- 本机控制面板按远程模式自适应：蓝牙模式隐藏 WiFi 配网并显示模式说明，
  WiFi 模式保留扫描配网与局域网控制；标题栏显示远程模式徽标。
- 控制台支持打包为免 Python 单文件 exe（PyInstaller + pywebview 桌面窗口，
  随 Release 发布），`tools/build_panel_exe.bat` 可重新打包。

### 修复

- 控制台切换状态后 UI 短暂回退旧值：WiFi 通道在途状态轮询可能用旧快照覆盖
  命令响应的新状态。后端状态更新加代际守卫（只接受最新命令的结果，丢弃过期
  轮询快照），前端乐观更新改为「设备确认即释放」，失败时立即回读真实状态。

### 变更

- 固件体积降至 1,257,808 B（App 分区约 64.0%，较 v2.1.0 减少约 51 KB）。

## [2.1.0] - 2026-12-23

### 破坏性变更

- **移除固件内嵌 HTML 前端**：删除内嵌页面、SSE 与 OTA 页面，固件只保留
  JSON API；根路径 `/` 返回 JSON 简介。
- **连接方式二选一**：NVS 新增 `wifi/mode`；蓝牙连接不启动 AP，AP 模式不启用
  BLE，无凭据时开启 `ShowBox_XXXX` 开放热点，配网成功后关闭，连接失败 60 s
  回退热点。

### 新增

- **BLE 控制**（NimBLE-Arduino）：广播 `ShowBox-BLE-XXXX`，GATT
  Command/State/Event 三特征；命令入队、主循环串行执行；支持灯光、效果、
  旋转底座、软开关、息屏与场景。附命令行工具 `tools/ble_ctl.py`。
- **BLE WiFi 配网**（v2.2.0 已移除）：`wifi/scan|status|config|forget` 命令。
- **本机控制面板**：`tools/ble_panel.py` + `tools/panel.html`，BLE 与局域网
  双通道扫描/控制，含 WiFi 配网卡片。
- **UDP 局域网发现**：8766 端口应答 `SHOWBOX_DISCOVER`，联网后无需 BLE 即可
  被发现与控制。
- 首次开机 OLED 选择连接方式；AP 配网热点引导显示。
- `/api/diag` 性能诊断接口（主循环/阶段耗时、帧率与丢帧统计）。

### 修复

- WiFi 初始化顺序导致的 `tcpip_send_msg_wait_sem` 断言重启；WebServer、UDP、
  mDNS、DNS 均在网络就绪后启动。
- NTP 改为非阻塞轮询；`/api/*` 错误码统一（软关灯 409、非法枚举 400）。
- `applyScene()` 同步写入 StateManager，应用场景后各通道状态一致。

## [2.0.0] - 2026-06-16

旋转底座版本，提供网页与手机客户端两种控制方式。

### 新增

- **旋转底座控制**：`HalTurntable` 模块，正转/反转/停止，软关灯自动停转；
  HTTP 接口 `/api/turntable`。
- **手机客户端**：`mini-program/`（uni-app 3 + Vue 3），同一套页面可打包为
  Android App「展示盒控制器」（见 [docs/app.md](docs/app.md)）。
- 开源配套：LICENSE、README、docs/、CONTRIBUTING、SECURITY、
  CODE_OF_CONDUCT、CHANGELOG；GitHub Actions 构建与 Release 工作流、
  Issue/PR 模板、源码 SPDX 头。

### 变更

- 灯珠数量 60 → **47**；OLED 128×64 → **128×32**（SSD1306 硬件 I²C）。
- 底座控制从 `main.cpp` 直写 GPIO 改为独立 `HalTurntable` 模块。
- 固件与 `lib/BoxLedCore` 版本号统一。

### 已知问题

- BLE 未启用（v2.1.0 恢复）。
- 微信小程序未完成认证，正式版不可用；源码保留，手机端改用 Android App。

[2.2.0]: https://github.com/yunye3128-creator/Figure-Box-Led/compare/v2.0.0...v2.2.0
[2.0.0]: https://github.com/yunye3128-creator/Figure-Box-Led/releases/tag/v2.0.0