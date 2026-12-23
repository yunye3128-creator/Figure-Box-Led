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
│ WebRouter   HTTP API /    │   │ HalLed        PWM + WS2812      │
│             WiFi 状态机 /  │   │ HalTurntable  底座方向控制       │
│             UDP 发现      │   │ HalDisplay    U8g2 OLED          │
│ BleControl  NimBLE GATT   │   │ HalInput      按键消抖/长按/连发  │
│ MenuUI      OLED 菜单     │   └────────────────┬───────────────┘
└───────────────┬──────────┘                    │
                │                               │
┌───────────────▼───────────────────────────────▼───────────────┐
│ 领域层                                                          │
│ StateManager  全局状态 · 事件订阅 · NVS 持久化                   │
│ Effects       效果引擎（读 HalLed，按 millis() 推进）            │
│ WSBreath      呼吸曲线工具（保留，效果引擎自带呼吸实现）          │
└────────────────────────────────────────────────────────────────┘
```

依赖方向自上而下：`WebRouter`／`BleControl`／`MenuUI` 可以调用 `StateManager` 与 `Effects`，
`Hal*` 不认识上层，`StateManager` 只依赖 `Effects.h` 里的枚举。

`BleControl` 属于交互层：NimBLE 回调运行在协议栈 host 任务，只把命令复制进 4 槽环形队列
（自旋锁保护）并置连接标记；真正的解析、状态写入和通知都在主循环 `handle()` 中执行，
避免与 Effects/MenuUI/NVS 并发。GATT 定义与命令表见 [ble.md](ble.md)。

`WebRouter` 同时负责：HTTP JSON API（端口 80）、WiFi 配网状态机（STA/AP 切换、DNS
兜底、mDNS）、UDP 8766 局域网发现以及场景 NVS 读写。固件**不包含任何 HTML 页面**，
根路径 `/` 只返回 JSON 简介。

## 远程模式（蓝牙 / WiFi 解耦）与首次开机

远程模式保存在 NVS `wifi/mode` 键（`0` = 蓝牙模式 `CONN_MODE_BLE`，`1` = WiFi 模式
`CONN_MODE_WIFI`）。两种模式互斥且完全解耦，同一时刻只运行一条远程控制链路：

- **未保存 `mode`（全新设备/清空 NVS）**：`WebRouter::begin()` 不初始化 WiFi、不注册路由、
  不启动 WebServer；`main.cpp` 不调用 `ble.begin()`；`MenuUI` 首屏显示「首次开机 选择连接
  方式」，左右键切换「蓝牙模式 / WiFi 模式」，确认键写入 `mode` 并 `ESP.restart()`。
- **蓝牙模式**：`WebRouter::begin()` 直接跳过所有 WiFi / HTTP / UDP 初始化（不调用
  `WiFi.mode` / `WiFi.begin` / `softAP` / `WebServer::begin`），`WebRouter::handle()`
  立即返回；`main.cpp` 仅在 `connMode == CONN_MODE_BLE` 时调用 `ble.begin()` 广播
  `ShowBox-BLE-XXXX`。所有远程控制、场景与设置只走 BLE GATT，不含 WiFi 配网。
- **WiFi 模式**：不调用 `ble.begin()`；无凭据时直接 `startAp()` 启动开放热点
  `ShowBox_XXXX`、DNS 兜底与 WebServer；有凭据时先尝试 STA，失败 60 s 后回退热点；
  联网成功后延迟 3.5 s 关闭 AP（等待响应返回），并切回 `WIFI_STA`。HTTP、UDP 8766
  发现、mDNS 与 NTP 只在该模式运行。
- OLED 菜单「连接方式」会重新打开同一选择界面，确认时清空 WiFi 凭据并重启；取消
  （长按确认键）可返回菜单。IP 地址页在蓝牙模式显示「蓝牙模式」。

网络栈初始化顺序：仅在 WiFi 模式下，`WiFi.mode(...)` / `softAP` / `WiFi.begin(...)`
完成后才注册路由并调用 `WebServer::begin()`；UDP 发现要等到 `staConnected` 或 AP 就绪
后才在 `handle()` 中懒启动，避免在 lwIP 未初始化时触发 `tcpip_send_msg_wait_sem` 断言。

## 启动流程

`setup()`（见 `src/main.cpp`）：

1. `led.begin()` 初始化 LEDC 与灯带缓冲区；
2. `StateManager::begin()` 从 NVS 读取上次状态（不包含连接方式）；
3. `applySystemStateToHardware()` 把灯光／效果刷到硬件；
4. `turntable.begin()` 配置方向引脚并订阅配置事件（默认停止）；
5. `web.begin("ShowBox", "")` 读取 `wifi/mode` 与 WiFi 凭据：仅 WiFi 模式注册 JSON 路由、
   初始化 STA/AP、启动 WebServer 与场景恢复；蓝牙模式/未选择模式不触碰 WiFi；
6. `input.begin()` + `setTiming(25, 500, 450, 100)` 配置消抖 25 ms、长按 500 ms、
   连发 450 ms 后每 100 ms 一次；
7. 把硬件实际状态回写进 `StateManager`；
8. `menu.begin()`：若未选择远程模式则进入首次开机模式选择，否则进入菜单首页；
9. 仅在蓝牙模式且已选择远程模式时 `ble.begin("ShowBox")`。

## 主循环

```cpp
void loop() {
  if (gBleEnabled) ble.handle();   // 执行 BLE 命令队列、同步状态/事件通知
  web.handle();                    // HTTP 请求、UDP 发现、DNS 兜底、STA 状态推进
  effects.update(millis());
  menu.update(millis());
  StateManager::instance().loop(millis());
}
```

要点：

- **同步 HTTP（仅 WiFi 模式）**：`web.handle()` 使用 `WebServer`，一次请求期间会阻塞主循环；
  `/api/wifi/scan` 会同步扫描 2.4 GHz，阻塞约 2–5 s，动画会短暂停顿；蓝牙模式下
  `web.handle()` 直接返回，不产生任何 WiFi 开销。
- **UDP 发现（仅 WiFi 模式）**：收到 `SHOWBOX_DISCOVER` 后单播回复设备 JSON。WebServer
  与 UDP 均在网络就绪后启动，不在蓝牙模式下运行。
- **NTP 非阻塞**：STA 首次连上后仅 `configTime()` + 每轮 `getLocalTime(0)` 轮询，15 s
  未同步放弃，不再在 `handle()` 中忙等。
- **状态更新**：BLE 命令、HTTP API、菜单与场景都会写入 `StateManager`；BLE State 特征每
  250 ms 在 `ble.handle()` 中比对 JSON 并在变化时发 `CHG`，局域网面板则轮询 `/api/status`。
- **持久化防抖**：`StateManager::loop()` 检查脏标记，最后一次变更 5 s 后才写 NVS。

## 状态与事件

`SystemState` 是值结构体（`StateManager.h`）：

| 分组 | 字段 | 持久化 |
| --- | --- | --- |
| 灯光 | `kelvin`、`cctBrightness`、`cctOn`、`wsBrightness`、`wsOn` | ✅ |
| 效果 | `effect`、`breatheRGB`、`breatheHalfMs`、`solidCycleOn/Ms` | ✅ |
| 系统 | `screenTimeoutSec`、`screenSaverMode`、`turntableMode`、`softOff` | ✅ |
| 运行时 | `provisioning`、`staConnected/Connecting/Failed/FailCode`、`staIp`、`apSsid/IP`、`bleConnected` | ❌ |

NVS 命名空间 `sysstate`（灯光/效果/系统），`wifi`（`ssid`、`pwd`、`mode`），`scene`
（场景槽位）。**改名或改类型会导致老设备配置丢失**，需要兼容时新增键而不是改名。

事件模型是极简的发布／订阅：

```cpp
StateManager::instance().subscribe(TOPIC_CONFIG_CHANGE, HalTurntable::onEvent, this);
```

5 个主题：`TOPIC_LIGHT_CHANGE`、`TOPIC_EFFECT_CHANGE`、`TOPIC_WIFI_CHANGE`、
`TOPIC_CONFIG_CHANGE`、`TOPIC_SCENE_CHANGE`，最多 12 个订阅者。

## 旋转底座

- 状态：`TURNTABLE_STOP` / `TURNTABLE_CW` / `TURNTABLE_CCW`，经 `/api/turntable`、
  BLE 命令、菜单或场景修改；写入前先拉低 A/B 避免 H 桥直通。
- 软关灯（`softOff`）时停止并忽略灯效/底座命令；退出后按当前方向恢复。
- 无 PWM，只有方向，因此没有调速能力。

## Web 层（仅 WiFi 模式：JSON API + WiFi + UDP 发现）

- 同步 `WebServer`，端口 80；路由只在 WiFi 模式的 `WebRouter::begin()` 中注册，只提供
  `/api/*` 与根路径 JSON 简介，不存在 `/manual`、`/events`、`/update` 等页面。
- 配网状态机：`begin()` / `wifiConfigure()` / `wifiForget()` 在 WiFi 模式下使用
  `WIFI_AP_STA` 配网，STA 连接成功 3.5 s 后关闭 AP 并切到 `WIFI_STA`；失败 60 s 超时后
  自动启动/恢复 `ShowBox_XXXX` 热点与 DNS 兜底。非 WiFi 模式（蓝牙/未选择）下
  `wifiConfigure()` 返回 false、`wifiScanJson()` 返回空列表、`reprovision()` 不生效。
- STA 连上后启动 mDNS（`esp32c3-led.local`，尽力而为）；局域网发现依赖 UDP 8766。
- `/api/*` 响应带 CORS 头；软关灯、非法参数返回 409/400，成功返回完整状态 JSON（部分
  查询接口除外）。
- 蓝牙模式不初始化 WiFi 协议栈，因此没有任何 HTTP 监听、AP 热点或 UDP 8766 应答。

## 本机控制面板（tools/）

- `tools/ble_panel.py`：本机 HTTP 服务（仅 127.0.0.1:8765）+ 独立 asyncio 工作线程。
  - 蓝牙通道（蓝牙模式设备）：`bleak` 扫描/连接、GATT 读写与 Event 通知；不再读取
    Data 特征（固件已移除 BLE WiFi 配网）；
  - 局域网/AP 通道（WiFi 模式设备）：`http.client` 直接请求设备 `/api/*`，0.45 s 轮询
    `/api/status`，约 1 s 一次 `/api/wifi/status`；`wifi/scan` 等长命令期间暂停轮询避免
    误判断线；
  - 发现：BLE 扫描（约 5 s）与 UDP 8766 广播（向 `255.255.255.255`、`192.168.4.1`/
    `192.168.4.255` 及按 `ipconfig` 计算出的各网卡子网广播）并行，另用
    `netsh wlan show networks` 给出附近 `ShowBox_*` 热点提示；设备标签区分
    `· 蓝牙模式` 与 `· WiFi 模式 · AP 热点 / 局域网`；
  - 命令统一日志为 `-> <cmd>` 与 `<- OK ...` / `<- ERR:...`，页面据此更新状态。
- `tools/panel.html`：单页深色控制台（无外部前端依赖），轮询 `/api/snapshot`；标题栏
  显示「远程模式」徽标，蓝牙模式连接时隐藏 WiFi 配网卡片并展示「蓝牙模式」说明卡片，
  WiFi 模式连接时显示 WiFi 配网卡片与 AP/局域网引导。
- `tools/start_ble_panel.bat`：检查 Python 与 `bleak`，缺失时自动安装后启动。

## 资源占用

| 项 | 数值 |
| --- | --- |
| App 分区 | 1966 KB（`min_spiffs`），固件占用约 64.0%（1,257,808 B，含 NimBLE） |
| 内嵌页面 | 无（仅 JSON API） |
| 远程通道 | 蓝牙模式仅 BLE；WiFi 模式仅 WiFi + HTTP + UDP（互斥） |
| 灯带缓冲 | 47 × 3 B ≈ 141 B |
| NVS | `sysstate`/`wifi`/`scene` 若干键，几 KB |

## 手机客户端（历史）

`mini-program/` 源码与安卓 App 若仍调用 `/api/*`，在 WiFi 模式（局域网/AP）下可继续工作；但
v2.1.0 起仓库推荐使用本机控制面板，固件不再维护内嵌网页与其页面接口。接口约定见
[docs/api.md](api.md)。
