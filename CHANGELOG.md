# 变更记录

格式参考 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/)，
版本号遵循 [语义化版本](https://semver.org/lang/zh-CN/)。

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