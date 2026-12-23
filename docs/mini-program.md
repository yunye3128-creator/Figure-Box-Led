# 微信小程序（uni-app）

> ⚠️ **当前状态：不可用。** 该小程序未能在期限内完成微信认证，正式版已失效；手机端
> 请改用基于同一套源码打包的安卓 App，见 [app.md](app.md)。本文档保留，供你用自己的
> 账号重新认证后发布时参考。

`mini-program/` 是手办盒的手机客户端，基于 **uni-app 3 + Vue 3 + Vite**。自 v2.2.0 起已把
桌面本机控制面板完整移植进来（蓝牙 BLE + WiFi 局域网/AP 双通道、底部 tabBar 四页），
同一套源码可编译为 `mp-weixin`（小程序）或 `app-plus`（安卓 App）。安卓 App 是当前推荐方案，
完整移植说明见 [app.md](app.md)；本文档保留小程序构建相关注意事项。

> ⚠️ 小程序端受微信限制：无 UDP 发现、BLE 能力受限、正式版不能直连 `http://内网IP`，
> 因此**双通道扫描/蓝牙控制等完整功能仅在安卓 App 上可用**；小程序构建仅供自行认证后参考。

## 目录

```
mini-program/
├── src/
│   ├── utils/protocol.js      # 协议常量 + 纯函数
│   ├── utils/ble.js           # BLE 通道（uni BLE API）
│   ├── utils/lan.js           # WiFi 通道（uni.request + Native.js UDP）
│   ├── utils/permissions.js   # 安卓运行时权限
│   ├── store/console.js       # 状态仓库（双通道 + 乐观更新 + 代际守卫）
│   ├── components/            # conn-header / notice-bar
│   ├── pages/                 # control / scene / device / status 四页
│   ├── App.vue / main.js / manifest.json / pages.json / uni.scss
├── test/store.test.mjs        # Node mock 回归测试
├── index.html / package.json / vite.config.js
└── shims-uni.d.ts
```

## 开发环境

| 依赖 | 版本 |
| --- | --- |
| Node.js | 18 LTS 或以上 |
| npm | 9+ |
| 微信开发者工具 | 最新稳定版（需登录小程序账号） |

```bash
cd mini-program
npm install
npm run dev:mp-weixin
```

构建产物在 `mini-program/dist/dev/mp-weixin`，用微信开发者工具的「导入项目」打开该
目录即可。

发布构建：

```bash
npm run build:mp-weixin     # 产物在 dist/build/mp-weixin，用开发者工具上传
```

## 配置 appid

`src/manifest.json` 里的 `mp-weixin.appid` 默认为空，导入项目时在微信开发者工具中
填写自己的 AppID，或直接改这个字段。**不要把正式 AppID 与密钥提交到仓库。**

## 连接设备

1. 手机与设备连同一个 2.4 GHz 局域网；
2. 打开小程序首页，在「设备地址」输入设备的 IP（可在 OLED 或本机控制面板上看到），
   形如 `192.168.1.50`，端口非 80 时写成 `192.168.1.50:8080`；
3. 点「连接」，成功后显示当前状态，随后即可操作补光、氛围灯、效果与底座旋转。

小程序会用 `uni.request` 轮询 `/api/status`，并调用 `/api/light`、`/api/effect`、
`/api/turntable` 下发指令。

## ⚠️ 域名校验限制

微信小程序在**正式版**中只允许请求已在后台配置的 HTTPS 域名，直接请求
`http://内网IP` 会被拦截。可行做法：

- 开发／体验阶段：开发者工具「详情 → 本地设置」勾选
  **不校验合法域名、web-view（业务域名）、TLS 版本以及 HTTPS 证书**；
- 需要在正式版使用：自己搭一个 HTTPS 反向代理，把已备案域名转发到局域网设备，
  再把该域名配置到小程序后台的 request 合法域名；
- 只自用：用开发者工具的真机调试或体验版即可，无需发布。

## 与固件的接口契约

| 用途 | 接口 |
| --- | --- |
| 读状态 | `GET /api/status` |
| 灯光参数 | `PATCH /api/light?ct=&b=&wb=&cctOn=&wsOn=&cr=&cg=&cb=&bs=&scOn=&scs=` |
| 效果切换 | `PATCH /api/effect?name=` |
| 旋转底座 | `POST /api/turntable?state=cw\|ccw\|stop` |
| 场景 | `POST /api/scene/save?slot=`、`POST /api/scene/apply?slot=` |
| 电源 | `POST /api/power?state=on\|off\|toggle` |

改固件接口时请同步修改 `src/utils/protocol.js` 与 `src/store/console.js` 里的请求路径与字段，
并在 [CHANGELOG](../CHANGELOG.md) 中记录。

## 常见问题

**编译报 `uni` 命令不存在**

- 确认在 `mini-program/` 目录执行且 `npm install` 成功；
- 清掉 `node_modules` 与 `package-lock.json` 后重装（`npm ci` 更稳）。

**小程序里请求超时**

- 设备与手机不在同一网段，或路由器开启了 AP 隔离；
- IP 写错或端口不是 80；
- 忘记关闭域名校验。

**状态不刷新**

- 页面依赖轮询，若上一次请求未完成会跳过本轮；网络差时把轮询间隔调大。
