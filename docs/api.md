# HTTP 接口

设备在 80 端口提供同步 HTTP 服务，内置网页、安卓 App 与小程序源码都通过这套接口控制设备。
**所有接口都没有鉴权**，只应部署在可信局域网内。

约定：

- 参数走 Query 或表单 Body 均可，固件统一用 `server.arg()` 读取；
- 布尔参数接受 `1`/`0`、`true`/`false`；
- 越界数值夹紧到合法范围，非法枚举回退默认值，不返回错误；
- `/api/*` 响应带 `Access-Control-Allow-Origin: *`。

## 页面

| 路径 | 方法 | 说明 |
| --- | --- | --- |
| `/` | GET | 控制面板（内嵌单页，约 126 KB） |
| `/manual` | GET | 逐像素手动调试页 |
| `/update` | GET/POST | OTA 升级页面与上传入口 |

## 状态

| 路径 | 方法 | 参数 | 说明 |
| --- | --- | --- | --- |
| `/api/status` | GET | — | 完整状态快照 |
| `/state` | GET | — | 同上，兼容旧前端 |
| `/events` | GET | — | SSE 状态流，变化时推送全量 JSON，15 s 心跳 |

状态字段（节选）：`ct` 色温、`b` 补光亮度、`wb` 彩灯亮度、`cctOn`、`wsOn`、`fx`
效果、`hex` 主色、`bs` 呼吸半周期、`scOn`/`scs` 常亮轮换、`tt` 底座状态
（`cw`/`ccw`/`stop`）、`ssm` 息屏模式、`softOff`、`provisioning`、`staConnected`、
`staIp`、`apSsid`、`n` 灯珠数。

## 灯光与效果

| 路径 | 方法 | 参数 |
| --- | --- | --- |
| `/api/light` | PATCH/GET | `ct` 2700–6500、`b` 0–100、`wb` 0–255、`cctOn`、`wsOn`、`cr`/`cg`/`cb` 主色、`bs` 0.2–10 s、`scOn`、`scs` 0.2–20 s |
| `/api/effect` | PATCH/GET | `name`：`off`\|`rainbow`\|`breathe`\|`breathe_color`\|`wipe`\|`solid`\|`manual` |
| `/effect` | PATCH/GET | 同上，兼容路径 |
| `/api/power` | POST/GET | `state`：`on`\|`off`\|`toggle`（软关灯） |
| `/api/config` | PATCH/GET | `ssm`：0 状态 / 1 时间 / 2 轮换 / 3 息屏 |

## 旋转底座

| 路径 | 方法 | 参数 |
| --- | --- | --- |
| `/api/turntable` | POST/GET/PATCH | `state`：`cw`\|`forward`\|`fwd`\|`1` 正转；`ccw`\|`reverse`\|`rev`\|`2` 反转；`stop`\|`0` 停止 |

返回体中 `tt` 字段同步反映当前状态。软关灯时底座强制停止。

## 场景

| 路径 | 方法 | 参数 |
| --- | --- | --- |
| `/api/scene/save` | POST/GET | `slot` 1–4，保存当前灯光／效果／底座状态 |
| `/api/scene/apply` | POST/GET | `slot` 1–4，应用槽位状态 |

## WiFi

| 路径 | 方法 | 参数 |
| --- | --- | --- |
| `/api/wifi/status` | GET | — 配网与连接状态 |
| `/api/wifi/scan` | GET | — 扫描附近 AP（阻塞数百毫秒） |
| `/api/wifi/config` | POST/GET | `ssid`（必填）、`pwd` |
| `/api/wifi/forget` | POST/GET | — 清除凭据并重启配网 |

## 像素

| 路径 | 方法 | 参数 |
| --- | --- | --- |
| `/pixels_state` | GET | — 全部像素缓存 |
| `/px` | POST/GET | `i` 索引（必填）、`r`/`g`/`b`、`br` 亮度、`on` |

## 示例

```bash
# 读状态
curl http://192.168.1.50/api/status

# 色温 4000 K、补光 60%、彩灯亮度 200
curl -X PATCH "http://192.168.1.50/api/light?ct=4000&b=60&wb=200"

# 呼吸效果，暖白主色，半周期 1.5 s
curl -X PATCH "http://192.168.1.50/api/effect?name=breathe"
curl -X PATCH "http://192.168.1.50/api/light?cr=255&cg=180&cb=120&bs=1.5"

# 底座正转 / 反转 / 停止
curl -X POST "http://192.168.1.50/api/turntable?state=cw"
curl -X POST "http://192.168.1.50/api/turntable?state=ccw"
curl -X POST "http://192.168.1.50/api/turntable?state=stop"

# 保存为场景 2，稍后应用
curl -X POST "http://192.168.1.50/api/scene/save?slot=2"
curl -X POST "http://192.168.1.50/api/scene/apply?slot=2"

# 订阅状态流
curl -N http://192.168.1.50/events

# OTA
curl -F "update=@.pio/build/esp32c3/firmware.bin" http://192.168.1.50/update
```

## 兼容路径

`/state` 与 `/effect` 是 v1.x 遗留的兼容入口，行为与 `/api/status`、`/api/effect`
一致，新代码请用 `/api/` 前缀；旧路径不再扩展，未来版本可能移除。
