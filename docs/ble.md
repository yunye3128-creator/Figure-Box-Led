# 蓝牙（BLE）控制

固件内置基于 [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) 的低功耗蓝牙外设，
仅在 **蓝牙模式**下启用。蓝牙模式与 WiFi 模式完全解耦：蓝牙模式不初始化 WiFi，
所有远程控制只经 BLE GATT；WiFi 配网与局域网控制需切换为 WiFi 模式，见 [api.md](api.md)。

> ESP32-C3 仅支持 BLE（不支持经典蓝牙）。

## 广播与连接

- 广播名：`ShowBox-BLE-XXXX`（`XXXX` 为 MAC 后缀，与 AP 热点 `ShowBox_XXXX` 一致）
- 无需配对/绑定，连接后直接访问 GATT 特征
- 上电即广播；断开连接后自动重新广播
- 控制命令进入 4 槽环形队列，由主循环串行执行，NimBLE 回调不直接操作硬件

## GATT 服务

| 特征 | UUID | 属性 | 说明 |
| --- | --- | --- | --- |
| Service | `6f1a0000-7b3c-4d2e-9a10-53484f57424f` | — | 自定义控制服务 |
| Command | `6f1a0001-7b3c-4d2e-9a10-53484f57424f` | Write / Write NR | 写入 ASCII 命令，最长 240 字节 |
| State | `6f1a0002-7b3c-4d2e-9a10-53484f57424f` | Read | 当前状态 JSON，与 `/api/status` 相同 |
| Event | `6f1a0003-7b3c-4d2e-9a10-53484f57424f` | Read / Notify | 命令结果与状态变化通知（≤20 字节） |

> v2.2.0 起移除了原 Data 特征（`6f1a0004-…`）与全部 `wifi/*` 命令：蓝牙模式与 WiFi
> 解耦，WiFi 配网只在 WiFi 模式经 HTTP 完成。

推荐流程：

1. 连接后订阅 **Event** 通知；
2. 向 **Command** 写入一条命令（带响应或不带响应写均可）；
3. 等待 Event 通知：`OK <cmd>` 或 `ERR:<原因>`；
4. 需要最新状态时读取 **State**（长读取由 BLE 栈自动分片，Android/iOS/Windows 均可）；
5. 收到 `CHG` 表示状态被其他来源（本机面板、菜单或按键）修改，重新读取 State 即可。
   命令执行成功后不会额外发 `CHG`，客户端按需读取 State。

State 在 `/api/status` 字段基础上增加 `scrTo`（息屏秒数）、`bleConnected`（BLE 连接
状态）、`bleEnabled`、`wifiEnabled`、`connMode`（`ble`/`wifi`）、`connModeChosen`。例如
（蓝牙模式）：

```json
{"ct":4000,"b":50,"wb":128,"wsOn":true,"cctOn":true,"hex":"#FFFFFF","fx":"solid","tt":"stop",
 "bs":2.00,"scOn":false,"scs":4.00,"n":47,"provisioning":false,"staConnected":false,"staIp":"",
 "apSsid":"","apIp":"","softOff":false,"ssm":2,"scrTo":60,"bleConnected":true,
 "bleEnabled":true,"wifiEnabled":false,"connMode":"ble","connModeChosen":true}
```

## 命令

命令语法与 [HTTP 接口](api.md) 对齐，路径前导 `/` 与 `api/` 前缀均可省略：

| 命令 | 说明 |
| --- | --- |
| `ping` | 连通性测试，返回 `OK ping` |
| `status` | 返回 `OK status`，实际状态从 State 特征读取 |
| `light?ct=4000&b=60&wb=128&cctOn=1&wsOn=1` | 补光色温 2700–6500 K、亮度 0–100%、氛围灯亮度 0–255、双路开关 |
| `light?cr=255&cg=180&cb=120&bs=1.5&scOn=1&scs=3` | 主色 RGB 0–255（`cr/cg/cb` 必须同时给出）、呼吸半周期 0.2–10 s、常亮轮换开关与周期 0.2–20 s |
| `effect?name=breathe` | 效果：`off` / `rainbow` / `breathe` / `breathe_color` / `solid` / `wipe` / `manual` |
| `turntable?state=cw` | 底座：`cw`（或 `forward`/`fwd`/`1`）、`ccw`（`reverse`/`rev`/`2`）、`stop`（`0`）；兼容参数 `tt` |
| `power?state=on` | 软开关：`on` / `off` / `toggle` |
| `config?ssm=2&to=60` | 息屏模式 0–3；息屏秒数 5–255（255 表示常亮） |
| `scene/save?slot=1` | 保存当前灯光与效果参数到槽位 1–4（不含底座与息屏配置） |
| `scene/apply?slot=1` | 应用槽位 1–4，状态会同步写入 StateManager/NVS 并推送到 State |
| `wifi/*` | 蓝牙模式不提供 WiFi 配网，统一返回 `ERR:not_supported`（请在 WiFi 模式通过 HTTP 配网） |

说明：

- 数值越界按 HTTP 规则夹紧；**非法类型、未知参数会整条拒绝**（不会部分生效），
  比 HTTP 接口更严格，方便发现拼写错误；
- `light` 命令原子校验后再应用，`cr/cg/cb` 只给部分时返回 `ERR:color_needs_rgb`；
- 软关灯（`softOff=true`）期间，`light` / `effect` / `turntable` / `scene/*` 返回
  `ERR:soft_off`，需先 `power?state=on`；`ping`、`status`、`config`、`power` 仍可用；
- 场景 `scene/apply` 在软关灯期间仅更新状态，不会点亮硬件；退出软关灯后恢复该场景。

### 返回事件

| Event 内容 | 含义 |
| --- | --- |
| `OK light` / `OK effect` / `OK turntable` / `OK power` / `OK config` / `OK scene/save` / `OK scene/apply` / `OK ping` / `OK status` | 执行成功 |
| `ERR:bad_arg` | 参数格式错误或存在未知参数 |
| `ERR:no_args` / `ERR:missing_arg` | 缺少参数 / 缺少必填参数 |
| `ERR:bad_effect` / `ERR:bad_state` / `ERR:bad_slot` | 枚举或槽位非法 |
| `ERR:color_needs_rgb` | `cr/cg/cb` 未同时提供 |
| `ERR:soft_off` | 设备处于软关灯状态 |
| `ERR:no_scene` / `ERR:nvs` | 场景槽位为空 / NVS 保存失败 |
| `ERR:not_supported` | 蓝牙模式不支持的命令（如 `wifi/*`） |
| `ERR:too_long` / `ERR:busy` | 命令超过 240 字节 / 命令队列已满 |
| `ERR:unknown_cmd` / `ERR:empty` | 未识别命令 / 空命令 |
| `CHG` | 状态由其他通道发生变化，请重新读取 State |

## 本机图形控制面板（按远程模式自适应）

仓库附带本机控制面板 `tools/ble_panel.py` + `tools/panel.html`；免 Python 单文件 exe
`ShowBoxPanel_v2.2.0.exe`（ShowBox 控制台）随 [Releases](https://github.com/yunye3128-creator/Figure-Box-Led/releases)
发布（内置 Python 运行时、`bleak`、`pywebview` 与面板页面），双击在独立桌面窗口打开
（Win10/11，基于系统 WebView2），关闭窗口即退出：

```bash
# 从源码运行（依赖 Python 3.9+、bleak、pywebview）：
pip install bleak pywebview
python tools/ble_panel.py          # 默认弹出桌面窗口（等价 --desktop）
python tools/ble_panel.py --no-desktop   # 后台起服务，改用浏览器打开
python tools/ble_panel.py --no-browser   # 后台起服务，不自动打开窗口
# 或双击 tools/start_ble_panel.bat（自动检查并按需安装 bleak）
# 重新打包 exe：双击 tools/build_panel_exe.bat
```

- 服务只监听 `127.0.0.1:8765`，不暴露到局域网；支持 `--port`、`--no-browser`、`--desktop`/`--no-desktop`；
- **一次扫描同时发现两种模式的设备**：
  1. 蓝牙模式设备：`ShowBox-BLE-XXXX · 蓝牙模式`（BLE GATT 控制）；
  2. WiFi 模式设备：向 UDP 8766 广播 `SHOWBOX_DISCOVER`，收到设备应答后列出
     `ShowBox-XXXX (<ip>) · WiFi 模式 · 局域网` 或 `· WiFi 模式 · AP 热点`
     （PC 连到设备热点时为 `192.168.4.1`）；
  3. Windows 附近热点提示：`ShowBox_XXXX (设备 AP 热点) · 需先连接此 Wi-Fi 再扫描`
     （仅提示，不直接连接）；
- 自动连接优先选择 WiFi 模式（局域网/AP）设备，其次蓝牙；AP 提示项不会被自动连接；
- 选择设备后点击「连接」/「断开」；标题栏的「远程模式」徽标显示当前通道
  （蓝牙模式 / WiFi 模式）；
- **蓝牙模式界面**：连接蓝牙设备后隐藏 WiFi 配网卡片，改为显示「蓝牙模式」说明卡片
  （提示设备与 WiFi 解耦，如需配网请在 OLED 切换为 WiFi 模式），状态区「WiFi 网络」显示
  未启用；仅提供补光灯、氛围灯、旋转底座、场景、息屏、软关机与实时状态/日志；
- **WiFi 模式界面**：显示 WiFi 配网卡片，可扫描附近 2.4 GHz 网络、选择后输入密码下发；
  状态区显示 AP 配网热点 / 连接中 / 已联网 IP / 连接失败（含错误码与热点回退提示）；
  配网成功后设备关闭热点，需要把电脑 Wi-Fi 切回原网络再扫描局域网设备；
- 滑动条 140 ms 防抖合并为一次 `light?` 命令；页面轮询本机 `/api/snapshot`；
- 后端接口：`GET /api/snapshot`（含 `transport`、`state`、`logs`、`wifi_scan`、
  `wifi_scan_id`、`wifi_status`）、`POST /api/scan`、`POST /api/connect`（`{"id":"ble:..."/"lan:IP:80"}`）、
  `POST /api/disconnect`、`POST /api/refresh`、`POST /api/command`（JSON：`{"cmd":"..."}`；
  蓝牙模式最长 240 字节、WiFi 模式最长 600 字节）；
- 蓝牙模式设备不再读取 Data 特征；`wifi/scan` 仅在 WiFi 模式经局域网 HTTP 下发（最长等待
  15 s，期间暂停状态轮询避免把阻塞误判为掉线），返回结果按 `OK <cmd>` / `ERR:<reason>`
  记入日志；连续 3 次轮询失败标记局域网断线并自动重扫。

## 命令行联调工具

仓库附带 `tools/ble_ctl.py`（同样依赖 `bleak`）：

```bash
python tools/ble_ctl.py scan                                     # 扫描并标记 ShowBox 设备
python tools/ble_ctl.py status                                   # 读取状态
python tools/ble_ctl.py send "light?ct=4000&b=60&wb=128&wsOn=1"  # 单条命令 + 结果 + 状态
python tools/ble_ctl.py shell                                    # 交互式/管道批量发送
printf "effect?name=breathe\npower?state=on\n" | python tools/ble_ctl.py shell
```

不指定 `--address` 时按广播名前缀 `ShowBox-BLE-` 自动发现；Windows 上 WinRT 偶发首次
订阅时断开，工具内置 3 次重试。也可以用 nRF Connect、LightBlue 等通用 BLE 调试 App
按上表 UUID 手动读写。

## 已知限制

- **无配对/鉴权**：与 HTTP/UDP 发现同一安全模型，附近任何 BLE 中心设备都能连接控制；
  后续计划增加配对/口令。
- **蓝牙模式不提供 WiFi 配网**：WiFi 扫描与配网需要先切换为 WiFi 模式（OLED 菜单
  「连接方式」），在 WiFi 模式下通过局域网/AP HTTP 接口完成。
- 单连接场景：固件按一个中心设备维护 Event 订阅与状态同步。
- 固件总占用约 64.0%（1,257,808 / 1,966,080 B，含 NimBLE）。
- 命令队列仅 4 槽，连续快速写入超过处理速度时会返回 `ERR:busy`。

## 排查

- **扫描不到**：确认烧录的是带 BLE 的新固件、设备已上电；广播名以 `ShowBox-BLE-` 开头。
- **连接后马上断开**：Windows 可重试一次；确认没有其他中心设备占用连接。
- **命令无响应**：确认已订阅 Event 通知；读取 Event 特征可看到最近一次结果。
- **State 读取被截断**：确认客户端支持 GATT 长读取；MTU 协商为 247 后约 260 B 的状态
  需要一次长读取（大多数手机与 bleak 均自动处理）。
