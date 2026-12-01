# 变更记录

格式参考 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/)，
版本号遵循 [语义化版本](https://semver.org/lang/zh-CN/)。

## [Unreleased]

### 计划中

- Web 控制面口令与 OTA 密码（见 [SECURITY.md](SECURITY.md) 加固路线）
- 配网完成后自动关闭 AP 热点
- 底座转速控制（需改为 PWM 驱动 H 桥使能端）
- 补充单元测试（`test/` 目前未包含，`EffectMode` 等枚举与钳位逻辑值得覆盖）
- 把内嵌前端拆成独立资源，减小固件体积

### 文档

- 用实际采购清单替换 `docs/hardware.md` 中估算的物料表，附 `docs/BOM.xlsx`；
  补全紧固件、亚克力板、外壳与供电模块的规格和参考价。
- 修正 BOM 疏漏：补光为 **12 V 双色温灯带**（配 12 V 3 A 适配器）、WS2812 为 1 米
  5 V 灯带，合计约 ¥91；相应改写供电拓扑与功率预算说明。
- README 增加效果预览配图（`docs/images/`，取自 B 站演示视频）、结构与外观说明、
  演示视频链接与路线图。

## [2.0.0] - 2026-06-16

旋转底座版本，同时提供网页与微信小程序两种控制方式。

### 新增

- **旋转底座控制**：新增 `HalTurntable`，GPIO20／21 输出方向信号，支持正转、反转、
  停止；通过 `TOPIC_CONFIG_CHANGE` 事件驱动，软关灯时自动停转。
- **HTTP 接口 `/api/turntable`**：`state=cw|ccw|stop`。
- **微信小程序**：`mini-program/`（uni-app 3 + Vue 3），输入设备 IP 即可控制补光、
  氛围灯、效果与底座旋转。
- 网页控制面板新增「旋转底座」区块，状态经 SSE 实时同步。
- 完整的开源配套：`LICENSE`、`README`、`docs/`（硬件、架构、接口、小程序、开发）、
  `CONTRIBUTING`、`SECURITY`、`CODE_OF_CONDUCT`、`CHANGELOG`。
- 工程规范：`.clang-format`、`.editorconfig`、`.gitattributes`、`.gitignore`、
  GitHub Actions 构建与 Release 工作流、Issue／PR 模板、源码 SPDX 头。

### 变更

- 灯珠数量由 60 改为 **47**。
- OLED 由 128×64 改为 **128×32**（SSD1306 硬件 I²C）。
- 底座控制从 `main.cpp` 里的直写 GPIO 改为独立 `HalTurntable` 模块。
- 固件与 `lib/BoxLedCore` 版本号统一为 `2.0.0`。
- `platformio.ini` 明确 `default_envs`、固定 `espressif32@^6.12.0`、补充注释。
- 底盘方向切换改为"先拉低再置位"，避免瞬态出现 `A=B=1` 直通（预防性改动）。

### 移除

- **BLE 配网**（NimBLE）：v2.0 起只保留 AP 热点 + Captive Portal 配网，
  依赖 `NimBLE-Arduino` 的代码与依赖一并移除。
- v1.x 遗留的 `/set?…`、`/scene/apply?slot=` 旧前端路径。

[Unreleased]: https://github.com/yunye3128-creator/Figure-Box-Led/compare/v2.0.0...HEAD
[2.0.0]: https://github.com/yunye3128-creator/Figure-Box-Led/releases/tag/v2.0.0
