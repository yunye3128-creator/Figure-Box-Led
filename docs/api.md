# HTTP 接口与局域网发现

设备在 **WiFi 模式** 下于 80 端口提供同步 HTTP **JSON API**。固件**不再内置 HTML 前端 /
SSE / OTA 页面**，控制统一由电脑上的本机控制面板（`tools/ble_panel.py`）或同局域网内的
客户端调用这些接口。**所有接口与 UDP 发现都没有鉴权**，只应部署在可信局域网内。

蓝牙模式与 WiFi 模式解耦：**蓝牙模式不初始化 WiFi、不监听 HTTP、不响应 UDP 发现**，
也没有 `/api/wifi/*` 配网能力；该模式下的远程控制命令协议与 GATT UUID 见 [ble.md](ble.md)。

约定：

- 参数走 Query 或表单 Body 均可，固件统一用 `server.arg()` 读取；
- 布尔参数接受 `1`/`0`、`true`/`false`；
- 数值越界夹紧到合法范围；非法枚举、未知参数返回 `400 {"error":"..."}`；
- 软关灯期间 `light` / `effect` / `turntable` / `scene/*` 返回 `409 {"error":"soft_off"}`；
- `/api/*` 响应带 `Access-Control-Allow-Origin: *`（面板后端为本机服务端调用，不依赖 CORS）。

## 根路径

| 路径 | 方法 | 说明 |
| --- | --- | --- |
| `/` | GET | 返回 `{"ok":true,"name":"ShowBox","api":"/api/status"}`，不再提供 HTML 页面 |
| 其他未注册路径 | — | `404 {"error":"not_found"}` |

## 局域网 UDP 发现（端口 8766）

设备仅在 **WiFi 模式** 且 STA 已连接或 AP 热点已启动时监听 **UDP 8766**。主机向广播地址
（或 `192.168.4.1`）发送文本 `SHOWBOX_DISCOVER`，设备向来源单播回复一行 JSON：

```json
{"showbox":1,"id":"ShowBox-XXXX","name":"ShowBox","fw":"2.2.0","ip":"192.168.1.50",
 "port":80,"connMode":"wifi","staConnected":true,"provisioning":false,
 "apSsid":"ShowBox_XXXX","apIp":""}
```

- `ip`：STA 已连接时为局域网 IP；AP 配网时为 `192.168.4.1`；
- `connMode`：固定为 `wifi`（蓝牙模式不监听 UDP，也不会应答发现）；`apSsid/apIp` 仅 AP
  热点激活时非空；
- 固件不主动广播，只在收到发现请求时应答；本机控制面板扫描时会发送该请求。

## 状态

| 路径 | 方法 | 参数 | 说明 |
| --- | --- | --- | --- |
| `/api/status` | GET | — | 完整状态快照（字段与蓝牙模式 State 特征相同） |
| `/api/diag` | GET | `reset=1` 可选 | 运行时性能诊断统计；带 `reset` 时先清零再返回 |
| `/api/wifi/status` | GET | — | 配网与 STA 连接状态 |

状态字段（节选）：`ct` 色温、`b` 补光亮度、`wb` 彩灯亮度、`cctOn`、`wsOn`、`fx`
效果、`hex` 主色、`bs` 呼吸半周期、`scOn`/`scs` 常亮轮换、`tt` 底座状态
（`cw`/`ccw`/`stop`）、`ssm` 息屏模式、`scrTo` 息屏秒数、`softOff`、`provisioning`
（AP 配网状态）、`staConnected`、`staConnecting`、`staFailed`、`staFailCode`、`staIp`、
`apSsid`、`apIp`、`bleConnected`（BLE 是否已连接）、`bleEnabled`（当前是否蓝牙模式且
已选择远程模式）、`wifiEnabled`（当前是否 WiFi 模式）、`connMode`（`ble`/`wifi`）、
`connModeChosen`、`n` 灯珠数。

`/api/wifi/status` 返回 `provisioning`、`connecting`、`connected`、`failed`、`connMode`
（WiFi 模式下为 `wifi`）、`elapsedMs`、`timeoutMs`、`failCode`、`staIp`。

## 性能诊断

`/api/diag` 返回微秒级计时统计：`uptime_ms`、`loop.*`、`show.*`、`frame.*`
（`fps_x10`、`missed` 等）与 `stages.web/effects/menu`。`?reset=1` 同时清零帧基线。

## 灯光、效果与系统

| 路径 | 方法 | 参数 |
| --- | --- | --- |
| `/api/light` | GET/POST/PATCH | `ct` 2700–6500、`b` 0–100、`wb` 0–255、`cctOn`、`wsOn`、`cr`/`cg`/`cb` 主色（需同时给出）、`bs` 0.2–10 s、`scOn`、`scs` 0.2–20 s |
| `/api/effect` | GET/POST/PATCH | `name`：`off`\|`rainbow`\|`breathe`\|`breathe_color`\|`wipe`\|`solid`\|`manual` |
| `/api/power` | GET/POST | `state`：`on`\|`off`\|`toggle`（软关机/开机） |
| `/api/config` | GET/POST/PATCH | `ssm`：0 状态 / 1 时间 / 2 轮换 / 3 息屏；`to` 或 `scrTo`：息屏秒数 5–255（255 常亮） |
| `/api/turntable` | GET/POST/PATCH | `state`：`cw`\|`forward`\|`fwd`\|`1` 正转；`ccw`\|`reverse`\|`rev`\|`2` 反转；`stop`\|`0` 停止；兼容 `tt` 参数 |
| `/api/scene/save` | GET/POST | `slot` 1–4，保存当前灯光/效果参数（不含底座与息屏） |
| `/api/scene/apply` | GET/POST | `slot` 1–4，应用槽位并同步 StateManager/NVS；软关机期间只更新状态不点亮硬件 |

除 `diag`、`wifi/status`、`wifi/scan` 外，上述接口成功时都返回最新完整状态 JSON。
`/api/turntable`、`/api/effect`、`/api/light`、`/api/config` 均会返回当前完整状态。

## WiFi 配网（仅 WiFi 模式）

| 路径 | 方法 | 参数 | 说明 |
| --- | --- | --- | --- |
| `/api/wifi/status` | GET | — | 配网与 STA 连接状态 |
| `/api/wifi/scan` | GET | — | 同步扫描附近 2.4 GHz WiFi（阻塞约 2–5 s），返回 `{"items":[{"ssid","rssi","secure"}]}` |
| `/api/wifi/config` | GET/POST | `ssid`（1–32 字节，必填）、`pwd`（0–64 字节） | 保存凭据并发起 STA 连接；热点保持直到联网成功后再关闭；非 WiFi 模式返回 `400 {"error":"bad ssid or pwd"}` |
| `/api/wifi/forget` | GET/POST | — | 清除凭据并重新开启 AP 配网热点；非 WiFi 模式无效果 |

说明：

- 仅支持 2.4 GHz WiFi；在 AP 热点或局域网下 `/api/wifi/config` 均可调用，AP 热点在
  联网成功的 3.5 s 后关闭；
- 凭据保存进 NVS `wifi` 命名空间（`ssid`/`pwd` 明文存储），仅限可信设备使用；
- 配网失败（60 s 超时）自动启动/恢复 `ShowBox_XXXX` 热点，并记录
  `staFailed`/`staFailCode`，可重新下发 `wifi/config`；
- 蓝牙模式没有 HTTP 接口，也没有 BLE 配网命令；如需配网请在 OLED 菜单「连接方式」
  切换为 WiFi 模式。

## 示例

```bash
# 读状态（仅 WiFi 模式局域网或 AP 热点 192.168.4.1 可达；蓝牙模式只有 BLE 可用）
curl http://192.168.1.50/api/status

# 色温 4000 K、补光 60%、彩灯亮度 200
curl "http://192.168.1.50/api/light?ct=4000&b=60&wb=200"

# 呼吸效果，暖白主色，半周期 1.5 s
curl "http://192.168.1.50/api/effect?name=breathe"
curl "http://192.168.1.50/api/light?cr=255&cg=180&cb=120&bs=1.5"

# 底座正转 / 反转 / 停止
curl "http://192.168.1.50/api/turntable?state=cw"
curl "http://192.168.1.50/api/turntable?state=stop"

# 保存并应用场景 2
curl "http://192.168.1.50/api/scene/save?slot=2"
curl "http://192.168.1.50/api/scene/apply?slot=2"

# 配网（WiFi 模式下 AP 热点或已联网时均可）
curl "http://192.168.4.1/api/wifi/scan"
curl "http://192.168.4.1/api/wifi/config?ssid=MyWiFi&pwd=secret"

# 软关灯时尝试调光应返回 409 {"error":"soft_off"}
curl -i "http://192.168.1.50/api/light?ct=3000"
```

## 旧路径移除说明

v2.1.0 起删除了内嵌页面与兼容入口：`/manual`、`/update`、`/events`、`/state`、`/effect`、
`/px`、`/pixels_state` 均返回 404。请统一使用 `/api/*` 与本机控制面板；旧版安卓 App 若
仍调用 `/api/*` 可以继续工作，但不再由本仓库维护。
