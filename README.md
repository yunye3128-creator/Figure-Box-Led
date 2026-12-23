# Figure Box Studio · 旋转底座手办盒

[![Build](https://github.com/yunye3128-creator/Figure-Box-Led/actions/workflows/build.yml/badge.svg)](https://github.com/yunye3128-creator/Figure-Box-Led/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-ESP32--C3-orange.svg)](docs/hardware.md)
[![Framework](https://img.shields.io/badge/framework-Arduino-teal.svg)](platformio.ini)
[![Firmware](https://img.shields.io/badge/firmware-v2.2.0-informational.svg)](CHANGELOG.md)

<p align="center">
  <img src="docs/images/hero.jpg" alt="旋转底座手办盒：本机控制面板、旋转底座、双色温补光与氛围灯" width="880">
</p>

基于 **ESP32-C3** 的旋转底座手办展示盒：双色温主灯为手办补光，底部 WS2812 灯带做
氛围效果，底座约 **3 转/分钟**低速旋转。外壳为 3D 打印件，正面是**侧滑亚克力门**，
取放手办不用拆壳。设备自带 OLED 菜单与三键操作；远程控制可用电脑上的
**本机控制面板**或手机上的**安卓 App**（同一套 v2.2.0 功能），首次开机在 OLED 菜单
选择**蓝牙模式**或 **WiFi 模式**（二选一）。

🎬 **演示视频**：[让手办"活"起来：我做了一个会转的智能展示盒（3D打印版）](https://www.bilibili.com/video/BV1QnE16cE2G)
（B 站，3 分 13 秒，UP：Y叶筠Y）

> 当前版本 **v2.2.0**，由上一代雪弗板手工版迭代而来（SolidWorks 建模 + 3D 打印）。
> 版本变更见 [CHANGELOG.md](CHANGELOG.md)。

## 效果预览

| 成品 | 底部灯效与 OLED | 手机控制面板 |
| :---: | :---: | :---: |
| <img src="docs/images/product.jpg" width="230"> | <img src="docs/images/detail.jpg" width="330"> | <img src="docs/images/ui.jpg" width="190"> |

> 图片取自演示视频的封面与截图，作者 B 站 **@Y叶筠Y**。

---

## 特性

- **双色温补光**：2700–6500 K 连续可调，亮度 0–100%，双路 LEDC PWM
  （1 kHz / 12 bit）线性混合暖白与冷白。
- **WS2812 氛围灯**：47 颗灯珠，7 种效果（关闭／彩虹／呼吸／呼吸变色／常亮／跑点／
  手动逐像素），常亮模式支持颜色自动轮换。
- **旋转底座**：300 减速电机 + MX1508 双 H 桥，正转／反转／停止，约 **3 转/分钟**；
  软关灯时自动停转。
- **3D 打印外壳 + 侧滑亚克力门**：PETG 打印，3 mm 亚克力侧滑门，内部空间
  **15×15×15 cm**。
- **远程模式二选一，完全解耦**：首次开机在 OLED 菜单选择，之后可在「连接方式」
  菜单切换（切换会清除已保存 WiFi 凭据并重启）：
  - **蓝牙模式**：仅 BLE GATT（Command/State/Event 三特征），广播
    `ShowBox-BLE-XXXX`；不初始化 WiFi，无热点／HTTP／UDP 发现。详见 [docs/ble.md](docs/ble.md)。
  - **WiFi 模式**：仅 WiFi，不启用 BLE。无凭据时开启开放热点 `ShowBox_XXXX`
    （`192.168.4.1`）供配网；联网后经 UDP 8766 发现、HTTP 控制；保存凭据连不上
    时 60 s 自动回退热点。详见 [docs/api.md](docs/api.md)。
- **本机控制面板（电脑端）**：`tools/ble_panel.py` + `tools/panel.html`，一次扫描
  同时发现两种模式的设备，界面按远程模式自适应，统一控制补光、氛围灯、旋转底座、
  场景、息屏与软开关；提供免 Python 单文件 exe（见 [Releases](https://github.com/yunye3128-creator/Figure-Box-Led/releases)）。
- **安卓 App（手机端）**：`mini-program/`（uni-app `app-plus`，「ShowBox 控制台」），
  把桌面控制台完整移植到手机：蓝牙 BLE + WiFi 局域网/AP 双通道、底部四页导航、
  触屏/横竖屏适配，接口与固件 v2.2.0 一致。详见 [docs/app.md](docs/app.md)。
- **板载本地控制**：128×32 OLED + 左／右／确认三键菜单。
- **状态持久化**：灯光、效果、息屏、场景与连接方式写入 NVS，断电恢复；变更后
  5 s 合并落盘，减少 Flash 擦写。

## 硬件需求

| 组件 | 型号／规格 | 说明 |
| --- | --- | --- |
| 主控 | ESP32-C3 **SuperMini**，4 MB Flash | 编译目标 `esp32-c3-devkitm-1`，同芯片通用 |
| 补光灯 | **12 V** 双色温 LED 灯带（暖白 + 冷白） | AOD4184A 低边驱动，两路 PWM |
| 氛围灯 | WS2812／WS2812B，**47 颗** | 单线数据，5 V 供电 |
| 显示屏 | 0.91″ SSD1306 **128×32** I²C OLED | U8g2 硬件 I²C，中文字库 |
| 按键 | 轻触开关 ×3 | 内部上拉，低电平有效 |
| 旋转底座 | 300 减速电机（3V3）+ MX1508 双 H 桥 | 两路方向信号，无调速 |
| 供电 | 12 V 3 A 适配器 + 5.5×2.5 DC 座 + Mini DC-DC 3 A | 12 V 直供补光灯带，降压出 5 V／3.3 V |

完整物料清单（含参考价）与接线、供电说明见 [docs/hardware.md](docs/hardware.md)。

## 结构设计

- **外壳**：SolidWorks 建模，PETG 打印（白色 + 透明），M3 螺丝 + 热熔螺母装配
  （15 cm 壳体螺丝／螺母各 36 颗）；内腔 **15×15×15 cm**，放之前先量手办含底座的净高。
- **门**：3 mm 亚克力侧滑门，M2 螺丝固定滑轨，推拉取放不用拆壳。
- **底座**：300 减速电机直连转盘，转盘与灯带之间留走线过孔，避免旋转缠线。
- STEP 模型暂未随仓库发布；后续计划做成**参数化外壳**（输入手办尺寸自动生成模型）。

## 快速开始

### 编译与烧录

```bash
pio run                                   # 编译
$env:UPLOAD_PORT = "COM3"                 # PowerShell；bash 为 export UPLOAD_PORT=...
pio run -t upload                         # 烧录
pio device monitor                        # 串口日志 115200
```

需要 PlatformIO Core 6.x；首次构建会自动下载 espressif32 工具链。

### 首次开机：选择远程模式

全新设备（NVS 无 `wifi/mode`）上电后，OLED 显示「首次开机 选择连接方式」：
左右键切换「蓝牙模式 / WiFi 模式」，确认键保存并重启生效。已有配置的设备可在
OLED 菜单「连接方式」重新选择（确认时清除已保存 WiFi 凭据）。

### 本机控制面板（电脑端）

**免 Python（推荐）**：从 [Releases](https://github.com/yunye3128-creator/Figure-Box-Led/releases)
下载 `ShowBoxPanel_v2.2.0.exe`（ShowBox 控制台），双击在独立桌面窗口打开
（Win10/11，基于系统 WebView2，无需外部浏览器）。本地重新打包：
`tools/build_panel_exe.bat`。

从源码运行（Python 3.9+）：

```bash
pip install bleak pywebview
python tools/ble_panel.py                 # 默认弹出桌面窗口
python tools/ble_panel.py --no-desktop    # 改用浏览器打开
```

扫描后选择设备并「连接」，界面按设备模式自适应：

- **蓝牙模式设备**：`ShowBox-BLE-XXXX · 蓝牙模式`，经 BLE GATT 控制，无 WiFi 配网入口；
- **WiFi 模式设备**：`· WiFi 模式 · 局域网`（配网后同网段 UDP 发现）或
  `· WiFi 模式 · AP 热点`（需先把电脑 Wi-Fi 连到 `ShowBox_XXXX`，配网成功后
  切回原网络再扫描）。WiFi 模式提供「WiFi 配网」卡片：扫描 2.4 GHz 网络、
  输入密码下发。

### 安卓 App（手机端）

`mini-program/` 把上述桌面控制台完整移植为安卓 App「ShowBox 控制台」（uni-app `app-plus`），
功能与接口一致，底部四页导航、触屏与横竖屏适配。本地编译验证：

```bash
cd mini-program
npm install
npm run build:app     # 编译安卓资源 → dist/build/app
npm test              # 回归测试（竞态/乐观更新/防抖/BLE 事件）
```

APK 需 HBuilderX「发行 → 原生 App-云打包」（DCloud 账号），随 Release 发布。
移植说明、权限/后台机制与已知限制见 [docs/app.md](docs/app.md)。

### 蓝牙命令行联调

```bash
python tools/ble_ctl.py scan      # 扫描 ShowBox-BLE-*
python tools/ble_ctl.py status
python tools/ble_ctl.py send "effect?name=breathe"
python tools/ble_ctl.py shell
```

也可用 nRF Connect / LightBlue 按 [docs/ble.md](docs/ble.md) 的 UUID 手动读写。

### 局域网 HTTP 接口

固件只提供 JSON API（无内嵌 HTML、无 SSE、无 OTA 页面）；根路径 `/` 返回
`{"ok":true,"name":"ShowBox","api":"/api/status"}`，UDP 8766 应答
`SHOWBOX_DISCOVER` 广播。接口列表见 [docs/api.md](docs/api.md)。
**所有接口与 UDP 发现都没有鉴权**，仅限可信局域网。

### 本地菜单

左／右键切换与调值，确认键进入／返回，长按确认键退出当前层级。菜单项：补光灯、
氛围灯、旋转方向、息屏时间、IP 地址、连接方式、场景预设。

## 目录结构

```
.
├── src/main.cpp                 # 引脚定义、模块组装、主循环
├── lib/BoxLedCore/              # 核心固件库
│   ├── include/                 # 头文件（中文 Doxygen 注释）
│   └── src/
│       ├── HalLed.cpp           # 双色温 PWM + WS2812
│       ├── HalTurntable.cpp     # 旋转底座方向控制
│       ├── HalDisplay.cpp       # U8g2 OLED 封装
│       ├── HalInput.cpp         # 按键消抖／长按／连发
│       ├── Effects.cpp          # 效果引擎
│       ├── WebRouter.cpp        # HTTP JSON API、WiFi 状态机、UDP 发现
│       ├── BleControl.cpp       # NimBLE GATT：命令队列 + 状态/事件同步
│       ├── MenuUI.cpp           # OLED 菜单状态机（含首次模式选择）
│       ├── StateManager.cpp     # 全局状态 + 事件订阅 + NVS
│       └── Diag.cpp             # 性能诊断计数
├── tools/                       # 本机控制面板与命令行工具
│   ├── ble_panel.py             # 面板后端：BLE + WiFi 局域网/AP 通道（127.0.0.1:8765）
│   ├── panel.html               # 控制面板页面
│   ├── ble_ctl.py               # 命令行 BLE 扫描/发送/交互工具
│   ├── start_ble_panel.bat      # 从源码启动面板
│   ├── build_panel_exe.bat      # 打包单文件 exe（PyInstaller onefile）
│   └── icon/                    # exe 图标源文件
├── mini-program/                # 安卓 App / 微信小程序源码（uni-app，移植桌面控制台，见 docs/app.md）
├── docs/                        # 硬件、架构、接口、BLE、开发文档 + 配图
└── platformio.ini
```

> 打包产物 `tools/dist/*.exe` 不入库，从 Releases 下载。

## 文档

| 文档 | 内容 |
| --- | --- |
| [docs/hardware.md](docs/hardware.md) | 引脚、BOM、供电与接线注意 |
| [docs/architecture.md](docs/architecture.md) | 模块职责、启动与主循环、配网与局域网发现 |
| [docs/api.md](docs/api.md) | HTTP 接口索引、局域网发现、curl 示例 |
| [docs/ble.md](docs/ble.md) | 蓝牙模式 GATT 服务、命令协议与错误码 |
| [docs/development.md](docs/development.md) | 构建、调试、发版与常见问题 |
| [docs/app.md](docs/app.md) | 安卓 App 移植说明（功能对照、权限/后台、已知限制） |
| [CHANGELOG.md](CHANGELOG.md) | 版本变更 |
| [SECURITY.md](SECURITY.md) | 安全模型与漏洞报告 |
| [CONTRIBUTING.md](CONTRIBUTING.md) | 贡献流程 |

## 已知限制

- **仅支持 2.4 GHz WiFi**（ESP32-C3 硬件限制）；部分需门户认证／OWE／客户端隔离
  的校园/企业网络可能无法接入或发现设备，建议家用 2.4 GHz 路由。
- **无鉴权**：设备 HTTP、UDP 发现与 BLE 通道均无登录/加密，只应部署在可信局域网，
  不要做端口映射到公网；本机面板只监听 `127.0.0.1`。
- **两种远程模式互斥**：切换需重启并清除 WiFi 凭据；蓝牙模式下无 WiFi 配网入口。
- **转速固定**：固件只输出方向电平，约 3 转/分钟由电机与减速比决定，软件不可调速。
- 单线程主循环：WiFi 扫描会阻塞约数秒；多客户端高频操作会互相排队。
- 固件约占 App 分区 64.0%（`min_spiffs`），加字库或协议功能前先看余量。

## 路线图

- [x] BLE 控制（GATT 命令 / 状态 / 事件）
- [x] 移除内嵌 HTML / SSE / OTA 页面，仅保留 JSON API 与本机控制面板
- [x] 首次开机远程模式菜单，蓝牙 / WiFi 模式完全解耦
- [x] 本机面板多通道扫描与局域网控制（UDP 8766 发现）
- [ ] 参数化外壳：输入手办长宽高，自动生成对应尺寸的展示盒模型
- [ ] 底座转速可调（改用带使能端的 H 桥，固件输出 PWM）
- [ ] 设备/面板配对与鉴权（见 [SECURITY.md](SECURITY.md)）
- [ ] 补充单元测试；BLE 与 WiFi 扫描改异步，减少主循环阻塞

## 贡献

欢迎 Issue 与 PR。硬件相关改动请附接线说明与实测结果；提 PR 前请阅读
[CONTRIBUTING.md](CONTRIBUTING.md) 并确保 `pio run` 通过。

## 许可证

[MIT License](LICENSE)。第三方依赖遵循各自许可证：

- [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) — LGPL-3.0
- [U8g2](https://github.com/olikraus/u8g2) — BSD-2-Clause
- [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) — Apache-2.0
- [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) — LGPL-2.1

## 致谢

感谢 PlatformIO、arduino-esp32 与上述开源库的作者；U8g2 的 `wqy16` 中文字库让 OLED
菜单得以显示中文。

外壳建模与结构方案来自作者本人的上一代雪弗板版本迭代；README 中的实拍图与界面截图
取自 B 站演示视频 [《让手办"活"起来：我做了一个会转的智能展示盒（3D打印版）》](https://www.bilibili.com/video/BV1QnE16cE2G)（UP：Y叶筠Y），
如需转载图片请注明出处。