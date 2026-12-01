# 架构说明

固件是单线程 Arduino 程序：所有模块在 `loop()` 中顺序推进，没有 RTOS 任务，也没有
中断驱动的业务逻辑。理解这一点是读懂代码的前提。

## 分层

```
┌──────────────────────────── 入口层 ────────────────────────────┐
│ src/main.cpp  引脚定义 · 模块实例化 · setup()/loop() 编排        │
└───────────────┬───────────────────────────────┬────────────────┘
                │                               │
┌───────────────▼──────────┐   ┌────────────────▼───────────────┐
│ 交互层                    │   │ 硬件抽象层                      │
│ WebRouter   HTTP/SSE/OTA  │   │ HalLed        PWM + WS2812      │
│ MenuUI      OLED 菜单状态机│   │ HalTurntable  底座方向控制       │
│                           │   │ HalDisplay    U8g2 OLED          │
│                           │   │ HalInput      按键消抖/长按/连发  │
└───────────────┬──────────┘   └────────────────┬───────────────┘
                │                               │
┌───────────────▼───────────────────────────────▼───────────────┐
│ 领域层                                                          │
│ StateManager  全局状态 · 事件订阅 · NVS 持久化                   │
│ Effects       效果引擎（读 HalLed，按 millis() 推进）            │
│ WSBreath      呼吸曲线工具                                      │
└────────────────────────────────────────────────────────────────┘
```

依赖方向自上而下：`WebRouter`／`MenuUI` 可以调用 `StateManager` 与 `Effects`，`Hal*`
不认识上层，`StateManager` 只依赖 `Effects.h` 里的枚举。

`HalTurntable` 是唯一"被动"的硬件模块：它在 `begin()` 里订阅 `TOPIC_CONFIG_CHANGE`，
状态变化时由 `StateManager` 回调驱动，而不是在主循环里轮询。

## 启动流程

`setup()`（见 `src/main.cpp`）：

1. `led.begin()` 初始化 LEDC 与灯带缓冲区；
2. `StateManager::begin()` 从 NVS 读取上次状态；
3. `applySystemStateToHardware()` 把灯光／效果刷到硬件；
4. `turntable.begin()` 配置方向引脚并订阅配置事件（默认停止）；
5. `web.begin("ShowBox", "")` 启动 AP 配网或 STA 连接；
6. `input.begin()` + `setTiming(25, 500, 450, 100)` 配置消抖 25 ms、长按 500 ms、
   连发 450 ms 后每 100 ms 一次；
7. 把硬件实际状态回写进 `StateManager`，避免状态与硬件不一致；
8. `menu.begin()` 进入本地菜单首页。

## 主循环

```cpp
void loop() {
  web.handle();        // HTTP 请求、SSE 心跳、DNS 兜底、OTA
  effects.update(millis());
  menu.update(millis());
  StateManager::instance().loop(millis());
}
```

要点：

- **同步 HTTP**：`web.handle()` 用的是 `WebServer`，一次请求期间会阻塞主循环，
  前端轮询／SSE 频率直接影响动画流畅度。
- **状态是唯一真相**：灯光与效果每轮由 `applySystemStateToHardware()` 按 `SystemState`
  重刷；底座则由 `TOPIC_CONFIG_CHANGE` 事件推动，避免无谓的 `digitalWrite`。
- **持久化防抖**：`StateManager::loop()` 检查脏标记，最后一次变更 5 s 后才写 NVS。

## 状态与事件

`SystemState` 是一个值结构体（`StateManager.h`）：

| 分组 | 字段 | 持久化 |
| --- | --- | --- |
| 灯光 | `kelvin`、`cctBrightness`、`cctOn`、`wsBrightness`、`wsOn` | ✅ |
| 效果 | `effect`、`breatheRGB`、`breatheHalfMs`、`solidCycleOn/Ms` | ✅ |
| 系统 | `screenTimeoutSec`、`screenSaverMode`、`turntableMode` | ✅ |
| 运行时 | `provisioning`、`staConnected`、`staIp`、`apSsid`、`softOff` | ❌ |

NVS 命名空间 `sysstate`，键名如 `kelvin`、`cctB`、`fx`、`tt`（见 `StateManager.cpp`
的 `load()`／`save()`）。**改名会导致老设备配置丢失**，需要兼容时新增键而不是改名。

事件模型是极简的发布／订阅：

```cpp
StateManager::instance().subscribe(TOPIC_CONFIG_CHANGE, HalTurntable::onEvent, this);
```

5 个主题：`TOPIC_LIGHT_CHANGE`、`TOPIC_EFFECT_CHANGE`、`TOPIC_WIFI_CHANGE`、
`TOPIC_CONFIG_CHANGE`、`TOPIC_SCENE_CHANGE`，最多 12 个订阅者。

## 旋转底座

- 状态：`TURNTABLE_STOP` / `TURNTABLE_CW` / `TURNTABLE_CCW`，经
  `/api/turntable`、菜单或场景修改。
- 软关灯（`softOff`）时强制停止；退出软关灯后按当前 `turntableMode` 恢复。
- 写入引脚前会先把 A/B 拉低再置位，避免切换瞬间出现 `A=B=1` 的直通状态。
- 无 PWM，只有方向，因此没有调速能力。

## Web 层

- 同步 `WebServer`，端口 80，路由集中在 `WebRouter::begin()` 注册。
- 前端是内嵌在 `WebRouter.cpp` 的 `PROGMEM` 单文件 HTML／CSS／JS：`/` 控制面板，
  `/manual` 逐像素调试页。
- `/events` 为 SSE：状态变化时推送完整 JSON 快照（全量覆盖，非增量），无变化时每 15 s
  发 `: ping` 保活。
- 配网完成后启动 mDNS，可用 `http://esp32c3-led.local/` 访问。
- OTA 用 `HTTPUpdateServer`，`/update` 页面上传 `firmware.bin`。
- `/api/*` 响应带 CORS 头，允许同网段的网页或调试工具直接调用。

## 手机客户端

`mini-program/` 是独立的 uni-app（Vue 3）项目，同一套页面可以编译成微信小程序
（`mp-weixin`）或安卓 App（`app-plus`）。当前发布的是 App 形态（见
[app.md](app.md)）；小程序因未完成微信认证暂不可用。客户端不依赖固件内嵌页面，而是
直接请求设备的 HTTP 接口：

1. 用户在首页输入设备 IP（可带端口）；
2. 小程序用 `uni.request` 轮询 `/api/status` 获取状态；
3. 操作时调用对应的 `/api/light`、`/api/effect`、`/api/turntable` 等接口。

因此固件与客户端之间唯一的契约就是 [docs/api.md](api.md)。改接口时要同时改客户端。

## 资源占用

| 项 | 数值 |
| --- | --- |
| App 分区 | 1966 KB（`min_spiffs`），固件占用约 58% |
| 前端页面 | 约 126 KB，全在 Flash（`PROGMEM`） |
| 灯带缓冲 | 47 × 3 B ≈ 141 B |
| NVS | 十余个键，几 KB |

## 扩展建议

- **加新效果**：在 `EffectMode` **末尾**追加枚举（NVS 存数值），在 `Effects::update()`
  加分支，同步网页下拉与菜单文案。
- **加新接口**：`WebRouter::begin()` 注册路由 → 实现 `handleXxx()` → 更新
  [docs/api.md](api.md) 与小程序 `pages/index/index.vue` 的调用。
- **加新外设**：新建 `HalXxx` 类，接口风格参考 `HalTurntable.h`；需要联动状态就在
  `begin()` 里订阅对应主题，而不是在主循环里轮询。
