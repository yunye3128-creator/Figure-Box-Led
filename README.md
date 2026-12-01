# Figure Box Studio · 旋转底座手办盒

[![Build](https://github.com/yunye3128-creator/Figure-Box-Led/actions/workflows/build.yml/badge.svg)](https://github.com/yunye3128-creator/Figure-Box-Led/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-ESP32--C3-orange.svg)](docs/hardware.md)
[![Framework](https://img.shields.io/badge/framework-Arduino-teal.svg)](platformio.ini)
[![Firmware](https://img.shields.io/badge/firmware-v2.0.0-informational.svg)](CHANGELOG.md)

基于 **ESP32-C3** 的旋转底座手办展示盒：双色温主灯为手办补光，底部 WS2812 灯带做
氛围效果，底座可正转／反转／停止。设备自带 OLED 菜单与三键操作，并同时提供
**内置网页**与**微信小程序（uni-app）**两种无线控制方式。

> 当前版本 **v2.0.0**。相比 v1.x，新增旋转底座控制、47 颗灯珠灯带与小程序客户端；
> 移除了 BLE 配网，改为 AP 热点配网 + 网页/小程序直连。

---

## 特性

- **双色温补光**：2700–6500 K 连续可调，亮度 0–100%，双路 LEDC PWM
  （1 kHz / 12 bit）线性混合暖白与冷白。
- **WS2812 氛围灯**：47 颗灯珠，7 种效果（关闭／彩虹／呼吸／呼吸变色／常亮／跑点／
  手动逐像素），常亮模式支持颜色自动轮换。
- **旋转底座**：GPIO20／21 输出方向信号驱动 H 桥，支持正转、反转、停止；软关灯时
  自动停转。
- **内置网页控制**：设备联网后访问 `http://<设备IP>/`，含 SSE 实时状态、4 组场景
  保存／应用、手动像素调试页与 OTA 升级页。
- **微信小程序控制**：`mini-program/` 内含 uni-app（Vue 3）源码，输入设备 IP 后即可
  控制补光、氛围灯、效果与旋转方向，与网页共用同一套 HTTP 接口。
- **板载本地控制**：128×32 OLED + 左／右／确认三键菜单，可调补光、氛围灯、旋转方向、
  息屏时间、场景预设、重新配网，并显示 IP。
- **状态持久化**：灯光、效果、息屏、场景参数写入 NVS，断电重启后恢复；变更后 5 s
  合并落盘，减少 Flash 擦写。
- **OTA 升级**：`min_spiffs` 双 App 分区，网页上传 `firmware.bin` 即可升级。
- **配网兜底**：无已保存 WiFi 时开启 AP 热点 + Captive Portal，手机连上即可配网。

## 硬件需求

| 组件 | 型号／规格 | 说明 |
| --- | --- | --- |
| 主控 | ESP32-C3 **SuperMini**，4 MB Flash | 编译目标为 `esp32-c3-devkitm-1`，同芯片通用 |
| 补光灯 | **12 V** 双色温 LED 灯带（暖白 + 冷白） | AOD4184A 低边驱动，两路 PWM |
| 氛围灯 | WS2812／WS2812B，**47 颗** | 单线数据，5 V 供电 |
| 显示屏 | 0.91″ SSD1306 **128×32** I²C OLED | U8g2 硬件 I²C，中文字库 |
| 按键 | 轻触开关 ×3 | 内部上拉，低电平有效 |
| 旋转底座 | 300 减速电机（3V3）+ MX1508 双 H 桥 | 两路方向信号，无调速 |
| 供电 | 12 V 3 A 适配器 + 5.5×2.5 DC 座 + Mini DC-DC 3 A | 12 V 直供补光灯带，降压出 5 V／3.3 V |

完整物料清单（含参考价与紧固件、亚克力、外壳）与接线、供电说明见
[docs/hardware.md](docs/hardware.md)。

## 快速开始

### 编译与烧录

```bash
pio run                                   # 编译
$env:UPLOAD_PORT = "COM3"                 # PowerShell；bash 为 export UPLOAD_PORT=...
pio run -t upload                         # 烧录
pio device monitor                        # 串口日志 115200
```

需要 PlatformIO Core 6.x；首次构建会自动下载 espressif32 工具链。

### 首次配网

设备上电后若没有保存的 WiFi，会广播开放热点 `ShowBox_XXXX`（`XXXX` 为 MAC 后四位）：

1. 手机连接该热点；
2. 浏览器通常自动跳转配网页，未跳转则访问 `192.168.4.1`；
3. 选择或输入 2.4 GHz WiFi 名称与密码，保存后设备重启并连接。

连接成功后 OLED 与网页都会显示设备 IP，记下它，小程序和浏览器都用这个地址。

### 用网页控制

同一局域网访问 `http://<设备IP>/`：

| 页面 | 路径 | 用途 |
| --- | --- | --- |
| 控制面板 | `/` | 补光、氛围灯、效果、旋转、场景、WiFi、系统设置 |
| 手动像素 | `/manual` | 逐颗调色，用于校准灯序与排查坏点 |
| OTA 升级 | `/update` | 上传 `firmware.bin` |

### 用小程序控制

小程序源码在 [mini-program/](mini-program/)，构建步骤见
[docs/mini-program.md](docs/mini-program.md)：

```bash
cd mini-program
npm install
npm run dev:mp-weixin      # 用微信开发者工具打开 dist/dev/mp-weixin
```

打开后在首页输入设备 IP（如 `192.168.1.50`），即可与控制面板同权操作。

> ⚠️ 微信发布版小程序只允许 HTTPS 且域名需备案，直连 `http://内网IP` 在正式版会被
> 拦截；请在开发者工具中勾选「不校验合法域名」，或用体验版调试。详见
> [已知限制](#已知限制)。

### 本地菜单

左／右键切换与调值，确认键进入／返回，长按确认键退出当前层级。菜单项：补光灯、
氛围灯、旋转方向、息屏时间、IP 地址、重新配网、场景预设。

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
│       ├── WebRouter.cpp        # HTTP/SSE/OTA + 内嵌前端页面
│       ├── MenuUI.cpp           # OLED 菜单状态机
│       └── StateManager.cpp     # 全局状态 + 事件订阅 + NVS
├── mini-program/                # 微信小程序（uni-app + Vue3）
├── docs/                        # 硬件、架构、接口、小程序、开发文档
├── test/test_core/              # Unity 单元测试
└── platformio.ini
```

## 文档

| 文档 | 内容 |
| --- | --- |
| [docs/hardware.md](docs/hardware.md) | 引脚、BOM、供电与接线注意 |
| [docs/architecture.md](docs/architecture.md) | 模块职责、启动与主循环、状态与事件模型 |
| [docs/api.md](docs/api.md) | HTTP 接口索引与 curl 示例 |
| [docs/mini-program.md](docs/mini-program.md) | 小程序构建、真机调试与接口对接 |
| [docs/development.md](docs/development.md) | 构建、调试、发版与常见问题 |
| [CHANGELOG.md](CHANGELOG.md) | 版本变更 |
| [SECURITY.md](SECURITY.md) | 安全模型与漏洞报告 |
| [CONTRIBUTING.md](CONTRIBUTING.md) | 贡献流程 |

## 已知限制

- **仅支持 2.4 GHz WiFi**（ESP32-C3 硬件限制）。
- **无鉴权**：网页与 HTTP 接口均为明文、无登录，OTA 无密码。只应部署在可信局域网，
  不要做端口映射到公网。
- **小程序正式版无法直连内网 IP**：微信要求 HTTPS + 已备案域名，局域网 HTTP 调用
  仅能在开发版／体验版（关闭域名校验）下工作。
- **无 BLE 配网**：v2.0 移除了 BLE，只能通过 AP 热点配网；已有 WiFi 凭据时设备直接
  连入局域网。
- **底座不能调速**：固件只输出方向电平，转速由电机与供电决定。
- 单线程 `WebServer` 与动画共用主循环，SSE 长连接多、灯珠数量大时建议降低刷新频率。
- 内嵌前端是 `WebRouter.cpp` 里的单文件 HTML（约 126 KB），改动后需重新编译固件。
- 固件约占 App 分区 58%（`min_spiffs`，槽位 1966 KB，固件约 1120 KB），继续加字库或
  图片前先看余量。

## 贡献

欢迎 Issue 与 PR。硬件相关改动请附接线说明与实测结果；提 PR 前请阅读
[CONTRIBUTING.md](CONTRIBUTING.md) 并确保 `pio run` 通过。

## 许可证

[MIT License](LICENSE)。第三方依赖遵循各自许可证：

- [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) — LGPL-3.0
- [U8g2](https://github.com/olikraus/u8g2) — BSD-2-Clause
- [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) — LGPL-2.1
- 小程序基于 [uni-app](https://uniapp.dcloud.net.cn/)（Apache-2.0）与 Vue 3（MIT）模板

## 致谢

感谢 PlatformIO、arduino-esp32 与上述开源库的作者；U8g2 的 `wqy16` 中文字库让 OLED
菜单得以显示中文。
