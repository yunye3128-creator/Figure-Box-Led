# 开发与发版

## 环境

| 工具 | 版本建议 | 备注 |
| --- | --- | --- |
| PlatformIO Core | 6.x | `pip install -U platformio` 或 IDE 插件自带 |
| espressif32 平台 | 6.12.x | 由 `platformio.ini` 的 `platform` 决定 |
| VS Code | 最新 | 可选 |
| Node.js | 18 LTS+ | 仅在改小程序时需要 |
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

小程序：

```bash
cd mini-program && npm install && npm run dev:mp-weixin
```

## 代码约定

- `src/main.cpp` 只做引脚定义与组装，业务逻辑放 `lib/BoxLedCore`；
- 新硬件 → 新建 `HalXxx` 类，风格参考 `HalTurntable.h`；需要跟随状态变化就在
  `begin()` 里订阅事件，而不是在主循环里轮询；
- 新状态字段 → `SystemState` + `StateManager` 的 load/save + setter，并在
  `main.cpp` 的 `applySystemStateToHardware()` 里落地（灯光类）或订阅事件（开关类）；
- 新效果 → `EffectMode` 末尾追加，同步网页下拉、菜单文案与小程序选项；
- 新接口 → `WebRouter::begin()` 注册 + `handleXxx()` 实现 + 更新
  [docs/api.md](api.md) 与小程序调用。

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
4. 提交：`git commit -m "chore(release): v2.0.1"`；
5. 打标签并推送：`git tag -a v2.0.1 -m "v2.0.1" && git push --follow-tags`；
6. Release 工作流自动构建固件并附到 Release。

本地手动出包：`pio run` 后取 `.pio/build/esp32c3/firmware.bin`（OTA 只需这一个文件）。

## 常见问题

**上传失败 / 找不到串口**

- 确认 `UPLOAD_PORT` 与 `pio device list` 一致；
- ESP32-C3 多为 USB-JTAG，驱动异常时按住 BOOT 再点 RST 进下载模式；
- 关掉占用串口的工具。

**连不上 WiFi**

- 仅支持 2.4 GHz，5 GHz 不会出现在扫描结果里；
- 不支持 WPA2-Enterprise；
- 路由器开 AP 隔离时，手机能连但访问不到设备。

**网页空白或样式错乱**

- 前端是 `WebRouter.cpp` 里的压缩单文件，注意 `R"HTML(...)HTML"` 分隔符不要被内容
  意外闭合；
- 强制刷新（Ctrl+F5）清缓存。

**OLED 不亮**

- 本版为 128×32 SSD1306，接 GPIO8/9，地址 0x3C；
- 供电 3.3 V，不要接 5 V。

**编译报分区空间不足**

- `min_spiffs.csv` 的 App 槽约 1.9 MB；需要更大空间时自定义 `partitions.csv`
  （放弃 OTA 可给单 App 更多空间）。

**改了枚举后老设备状态错乱**

- `EffectMode`、`TurntableMode` 以整数存 NVS，插入新值会改变既有含义，只能追加；
  确需重排请在 `StateManager::load()` 做版本迁移。

**电机一转就重启**

- 电机启动电流拉低供电母线（12 V 或降压后的 5 V），主控复位；给电机端加电容、
  单独供电或提高电源功率。
