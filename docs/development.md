# 开发与发版

## 环境

| 工具 | 版本建议 | 备注 |
| --- | --- | --- |
| PlatformIO Core | 6.x | `pip install -U platformio` 或 IDE 插件自带 |
| espressif32 平台 | 6.12.x | 由 `platformio.ini` 的 `platform` 决定 |
| VS Code | 最新 | 可选 |
| clang-format | 15+ | 可选，格式化 |

首次构建会自动下载工具链（数百 MB）。

## 常用命令

```bash
pio run                                   # 编译
pio run -t clean                          # 清理
pio run -t upload                         # 烧录（需 UPLOAD_PORT）
pio device monitor                        # 串口日志 115200
pio debug                                 # 板载 USB-JTAG 调试
```

`upload_port` 由环境变量提供，避免把 COM 口号写进仓库：

```powershell
$env:UPLOAD_PORT = "COM3"; pio run -t upload
```

```bash
UPLOAD_PORT=/dev/ttyUSB0 pio run -t upload
```

未设置时会因 `${sysenv.UPLOAD_PORT}` 解析失败而报“environment variables were not
found”，这是预期行为。

本机控制面板（电脑端）：

```bash
pip install bleak
python tools/ble_panel.py --no-browser     # 本机服务 127.0.0.1:8765
python tools/ble_ctl.py scan               # 仅 BLE 命令行联调
```

## 代码约定

- `src/main.cpp` 只做引脚定义与组装，业务逻辑放 `lib/BoxLedCore`；
- 新硬件 → 新建 `HalXxx` 类，风格参考 `HalTurntable.h`；需要跟随状态变化就在
  `begin()` 里订阅事件，而不是在主循环里轮询；
- 新状态字段 → `SystemState` + `StateManager` 的 load/save + setter，并在
  `main.cpp` 的 `applySystemStateToHardware()` 里落地（灯光类）或订阅事件（开关类）；
- 新效果 → `EffectMode` 末尾追加，同步菜单文案、`BleControl` 校验与本机面板下拉；
- 新接口 → `WebRouter::begin()` 注册 + `handleXxx()` 实现 + 更新
  [docs/api.md](api.md) 与 `tools/ble_panel.py` 的局域网转发（`panel.html` 对应控件）；
- 新增显示/配网逻辑注意单线程约束：避免同步长阻塞；WiFi 扫描目前仍为同步实现。

## 性能诊断

固件内置微秒级诊断计数，不需要烧录串口采集，直接通过 HTTP 读取：

```bash
curl http://192.168.1.50/api/diag                 # 查看自启动以来的统计
curl "http://192.168.1.50/api/diag?reset=1"      # 清零后开始新一轮采样
```

字段说明见 [api.md](api.md) 的「性能诊断」一节。常用判读方式：

- `show.avg_us/max_us`：WS2812 单帧发送耗时，47 颗理论上至少约 1410 µs；
- `frame.avg_interval_us` 与 `frame.fps_x10`：实际刷新间隔与帧率；
- `frame.missed`：相对 `target_frame_us`（默认 10000）累计丢掉的帧槽位；
- `loop.max_us` 与 `stages.*.max_us`：哪一轮主循环被 HTTP、OLED 菜单等阻塞。

注意：

- GPIO20/21 已被旋转底座占用，UART0 不能同时作为调试串口，因此本固件未启用
  `Serial` 日志；若通过 USB 原生串口查看，需要另行启用 USB CDC/JTAG 构建选项。
- `/api/diag` 本身会带来数微秒的测量开销；`effects` 阶段包含 `show()` 等待时间。
- `frame.missed` 只在 RGB 输出开启期间统计，关灯期间不计；建议每次测量前先
  `reset=1`，等待 10 s 左右再读取，以减少开机阶段和长期平均值的影响。

## 代码风格

```bash
clang-format -i lib/BoxLedCore/src/*.cpp lib/BoxLedCore/include/*.h src/main.cpp
```

风格见 [.clang-format](../.clang-format)（Google 基础、2 空格、行宽 100、指针左对齐）；
行尾与缩进由 [.editorconfig](../.editorconfig) 统一为 LF + 空格。

## 发版流程

1. `pio run` 通过；
2. 更新 [CHANGELOG.md](../CHANGELOG.md)：`Unreleased` → 新版本 + 日期；
3. 同步版本号：`lib/BoxLedCore/library.json` 的 `version`（当前规则是与固件同号）；
4. 提交：`git commit -m "chore(release): v2.2.0"`；
5. 打标签并推送：`git tag -a v2.2.0 -m "v2.2.0" && git push --follow-tags`；
6. Release 工作流自动构建固件并附到 Release。

本地手动出包：`pio run` 后取 `.pio/build/esp32c3/firmware.bin`，通过 USB 线烧录；
固件不再提供 OTA 页面。

## 常见问题

**上传失败 / 找不到串口**

- 确认 `UPLOAD_PORT` 与 `pio device list` 一致；
- ESP32-C3 多为 USB-JTAG，驱动异常时按住 BOOT 再点 RST 进下载模式；
- 关掉占用串口的工具。

**连不上 WiFi**

- 仅支持 2.4 GHz，5 GHz 不会出现在扫描结果里；
- 不支持 WPA2-Enterprise / 需要网页门户认证的校园网/企业网，部分 OWE 网络也不支持；
- 路由器开 AP 隔离时，设备联网后电脑无法通过 UDP 发现或 HTTP 访问设备；
- WiFi 模式配网时电脑先连设备热点 `ShowBox_XXXX`，成功后热点关闭，需把电脑 WiFi
  切回原网络再扫描局域网设备；
- 蓝牙模式与 WiFi 模式已完全解耦：蓝牙模式不初始化 WiFi（无热点/HTTP/UDP 发现，也不
  提供 WiFi 配网）；如需 WiFi 控制请在 OLED 菜单「连接方式」切换为 WiFi 模式并重启。

**HTTP 根路径或旧页面 404**

- v2.1.0 移除了内嵌 HTML、`/manual`、`/update`、`/events` 等页面，根路径 `/` 只返回
  JSON 简介，属预期行为；控制请使用 `python tools/ble_panel.py`；
- 若设备处于蓝牙模式，未初始化 WiFi，HTTP 不可达属正常，请用蓝牙模式连接面板或切换
  为 WiFi 模式。

**OLED 不亮**

- 本版为 128×32 SSD1306，接 GPIO8/9，地址 0x3C；
- 供电 3.3 V，不要接 5 V。

**编译报分区空间不足**

- `min_spiffs.csv` 的 App 槽约 1.9 MB（v2.2.0 固件占约 64.0%）；需要更大空间时
  自定义 `partitions.csv`。

**改了枚举后老设备状态错乱**

- `EffectMode`、`TurntableMode` 以整数存 NVS，插入新值会改变既有含义，只能追加；
  确需重排请在 `StateManager::load()` 做版本迁移。

**电机一转就重启**

- 电机启动电流拉低供电母线（12 V 或降压后的 5 V），主控复位；给电机端加电容、
  单独供电或提高电源功率。
