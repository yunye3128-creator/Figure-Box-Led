# Figure Box Studio · 旋转底座手办盒

[![Build](https://github.com/yunye3128-creator/Figure-Box-Led/actions/workflows/build.yml/badge.svg)](https://github.com/yunye3128-creator/Figure-Box-Led/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-ESP32--C3-orange.svg)](docs/hardware.md)
[![Framework](https://img.shields.io/badge/framework-Arduino-teal.svg)](platformio.ini)
[![Firmware](https://img.shields.io/badge/firmware-v2.0.0-informational.svg)](CHANGELOG.md)

<p align="center">
  <img src="docs/images/hero.jpg" alt="旋转底座手办盒：手机网页控制、旋转底座、双色温补光与氛围灯" width="880">
</p>

基于 **ESP32-C3** 的旋转底座手办展示盒：双色温主灯为手办补光，底部 WS2812 灯带做
氛围效果，底座约 **3 转/分钟**低速旋转。外壳为 3D 打印件，正面是**侧滑亚克力门**，
取放手办不用拆壳。设备自带 OLED 菜单与三键操作，同时提供**内置网页**与
**安卓 App（展示盒控制器，14 MB）**两种无线控制方式 —— 浏览器打开就能用，也可以装
App 用起来更顺手。

🎬 **演示视频**：[让手办"活"起来：我做了一个会转的智能展示盒（3D打印版）](https://www.bilibili.com/video/BV1QnE16cE2G)
（B 站，3 分 13 秒，UP：Y叶筠Y）

> 当前版本 **v2.0.0**。相比 v1.x，新增旋转底座控制、47 颗灯珠灯带与手机客户端；
> **BLE 配网在开发中遇到问题，本期没有启用**（先用 AP 热点配网兜底，后续版本会补回来）。
>
> 这一版由上一代**雪弗板手工版**迭代而来：改用 SolidWorks 建模 + 3D 打印，精度、
> 强度和装配一致性都更好，也才有可能做出侧滑门这种结构。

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
- **旋转底座**：300 减速电机 + MX1508 双 H 桥，GPIO20／21 输出方向信号，支持正转、
  反转、停止，约 **3 转/分钟**（低速，适合展示）；软关灯时自动停转。
- **3D 打印外壳 + 侧滑亚克力门**：PETG 打印，正面 3 mm 亚克力侧滑门，日常取放手办
  不用拆壳；内部空间 **15×15×15 cm**。
- **内置网页控制**：设备联网后访问 `http://<设备IP>/`，含 SSE 实时状态、4 组场景
  保存／应用、手动像素调试页与 OTA 升级页。
- **安卓 App 控制**：`展示盒控制器` APK（14 MB，uni-app 打包）输入设备 IP 即可控制
  补光、氛围灯、效果与旋转方向，和网页共用同一套 HTTP 接口。微信小程序源码也留在
  `mini-program/`，但因未完成微信认证，正式版已不可用。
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

## 结构设计

- **外壳**：SolidWorks 建模，PETG 打印（白色 + 透明），分件打印后用 M3 螺丝 +
  热熔螺母装配；15×15×15 cm 的壳体 M3 螺丝／螺母各需 36 颗。
- **门**：3 mm 亚克力侧滑门，M2 螺丝固定滑轨，推拉取放，不用拆壳。
- **底座**：300 减速电机直连转盘，MX1508 驱动；转盘与灯带之间留走线过孔，避免旋转
  时缠线。
- **内腔**：**15×15×15 cm**，这个尺寸 M3 螺丝与热熔螺母各需 36 颗；模型可自行改尺寸，
  放之前先量一下手办含底座的净高。
- STEP 模型与打印参数目前放在项目归档里，尚未随仓库发布；后续计划做成**参数化外壳**，
  输入手办的长宽高即自动生成对应尺寸的模型。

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

连接成功后 OLED 与网页都会显示设备 IP，记下它，App 和浏览器都用这个地址。

### 用网页控制

同一局域网访问 `http://<设备IP>/`：

| 页面 | 路径 | 用途 |
| --- | --- | --- |
| 控制面板 | `/` | 补光、氛围灯、效果、旋转、场景、WiFi、系统设置 |
| 手动像素 | `/manual` | 逐颗调色，用于校准灯序与排查坏点 |
| OTA 升级 | `/update` | 上传 `firmware.bin` |

### 用安卓 App 控制

`展示盒控制器` 是打包好的 Android 安装包（v1.0.0，约 14 MB），不需要微信认证，装上
就能用。安装包作为 Release 附件发布，不进 Git 仓库：

1. 打开 [Releases](https://github.com/yunye3128-creator/Figure-Box-Led/releases)，在
   v2.0.0 的 Assets 里下载 `showbox-control-v1.0.0.apk`；
2. 手机允许「安装未知来源应用」后安装；
3. 手机连上与设备同一 WiFi，打开 App，输入设备 IP（如 `192.168.1.50`）即可。

界面与网页端一致：补光／色温、氛围灯与效果、旋转底座正反转、场景记忆、运行信息。
App 版本、SHA-256 校验与重新打包方法见 [docs/app.md](docs/app.md)。

### 微信小程序（暂不可用）

`mini-program/` 里的 uni-app 源码保留着，但**未能在期限内完成微信认证，正式版已无法
使用**；APK 就是同一套页面按 `app-plus` 重新打包的产物。除非你用自己的账号重新认证
并发布，否则请直接用上面的 App 或网页端。构建步骤见
[docs/mini-program.md](docs/mini-program.md)。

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
├── mini-program/                # 手机客户端源码（uni-app + Vue3，App/小程序共用）
├── docs/                        # 硬件、架构、接口、App、小程序、开发文档 + 配图
└── platformio.ini
```

## 文档

| 文档 | 内容 |
| --- | --- |
| [docs/hardware.md](docs/hardware.md) | 引脚、BOM、供电与接线注意 |
| [docs/architecture.md](docs/architecture.md) | 模块职责、启动与主循环、状态与事件模型 |
| [docs/api.md](docs/api.md) | HTTP 接口索引与 curl 示例 |
| [docs/app.md](docs/app.md) | 安卓 App 安装、校验与使用 |
| [docs/mini-program.md](docs/mini-program.md) | 小程序构建与接口对接（正式版暂不可用） |
| [docs/development.md](docs/development.md) | 构建、调试、发版与常见问题 |
| [CHANGELOG.md](CHANGELOG.md) | 版本变更 |
| [SECURITY.md](SECURITY.md) | 安全模型与漏洞报告 |
| [CONTRIBUTING.md](CONTRIBUTING.md) | 贡献流程 |

## 已知限制

- **仅支持 2.4 GHz WiFi**（ESP32-C3 硬件限制）。
- **无鉴权**：网页与 HTTP 接口均为明文、无登录，OTA 无密码。只应部署在可信局域网，
  不要做端口映射到公网。
- **BLE 配网暂未启用**：开发中遇到问题，本期没带上，只能先用 AP 热点配网；已有 WiFi
  凭据时设备直接连入局域网。后续版本会恢复 BLE 配网。
- **微信小程序已不可用**：未在期限内完成微信认证，正式版无法使用；手机端请用安卓
  App（[docs/app.md](docs/app.md)）。
- **转速固定**：固件只输出方向电平，不输出 PWM，转速约 3 转/分钟由电机与减速比决定，
  无法在软件里调速。
- 单线程 `WebServer` 与动画共用主循环，SSE 长连接多、灯珠数量大时建议降低刷新频率。
- 内嵌前端是 `WebRouter.cpp` 里的单文件 HTML（约 126 KB），改动后需重新编译固件。
- 固件约占 App 分区 58%（`min_spiffs`，槽位 1966 KB，固件约 1120 KB），继续加字库或
  图片前先看余量。

## 路线图

- [ ] **恢复 BLE 配网**：把开发中卡住的 BLE 方案修完再放回来
- [ ] **参数化外壳**：输入手办长宽高，自动生成对应尺寸的展示盒模型
- [ ] 底座转速可调（改用带使能端的 H 桥，固件输出 PWM）
- [ ] Web 控制面口令与 OTA 密码（见 [SECURITY.md](SECURITY.md)）
- [ ] 配网完成后自动关闭 AP 热点
- [ ] 补充单元测试与内嵌前端的独立资源化

## 贡献

欢迎 Issue 与 PR。硬件相关改动请附接线说明与实测结果；提 PR 前请阅读
[CONTRIBUTING.md](CONTRIBUTING.md) 并确保 `pio run` 通过。

## 许可证

[MIT License](LICENSE)。第三方依赖遵循各自许可证：

- [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) — LGPL-3.0
- [U8g2](https://github.com/olikraus/u8g2) — BSD-2-Clause
- [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) — LGPL-2.1
- 手机客户端（App / 小程序）基于 [uni-app](https://uniapp.dcloud.net.cn/)（Apache-2.0）
  与 Vue 3（MIT）模板

## 致谢

感谢 PlatformIO、arduino-esp32 与上述开源库的作者；U8g2 的 `wqy16` 中文字库让 OLED
菜单得以显示中文。

外壳建模与结构方案来自作者本人的上一代雪弗板版本迭代；README 中的实拍图与界面截图
取自 B 站演示视频 [《让手办"活"起来：我做了一个会转的智能展示盒（3D打印版）》](https://www.bilibili.com/video/BV1QnE16cE2G)（UP：Y叶筠Y），
如需转载图片请注明出处。
