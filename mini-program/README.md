# ShowBox 控制台（uni-app · 安卓 App / 微信小程序）

手办盒的手机客户端，**uni-app 3 + Vue 3 + Vite**。把桌面本机控制面板
（`tools/ble_panel.py` + `tools/panel.html`，v2.2.0）完整移植到手机端：蓝牙模式 BLE 控制 +
WiFi 模式局域网/AP 配网，功能、业务流程与数据接口与固件 v2.2.0 一致。

> ⚠️ 微信小程序未完成认证，正式版不可用；实际推荐发布的是 `app-plus` 安卓 App。
> 完整移植说明（复用/改动/权限/后台/限制）见 **[../docs/app.md](../docs/app.md)**。

## 快速开始

```bash
npm install
npm run build:app     # 编译安卓 app-plus 资源 → dist/build/app
npm run build:h5      # 浏览器预览（仅局域网手动 IP）→ dist/build/h5
npm test              # Node mock 回归测试（竞态/乐观更新/防抖/BLE 事件）
```

打出 APK：HBuilderX 导入本工程 →「发行 → 原生 App-云打包」→ Android（需 DCloud 账号）。
本仓库只提供源码与编译产物，APK 随 Release 发布。

## 目录

```
src/
├── utils/protocol.js      # 协议常量 + 纯函数（可 Node 单测）
├── utils/ble.js           # BLE 通道（uni BLE API）
├── utils/lan.js           # WiFi 通道（uni.request + Native.js UDP 发现）
├── utils/permissions.js   # 安卓运行时权限 / 系统设置跳转
├── store/console.js       # 状态仓库（双通道 + 乐观更新 + 代际守卫）
├── components/            # conn-header / notice-bar
└── pages/                 # control / scene / device / status（底部 tabBar 四页）
test/store.test.mjs        # 回归测试
```

## 接口契约

- 蓝牙模式：GATT `6f1a0000-…`，Command/State/Event 三特征，命令语法见 [../docs/ble.md](../docs/ble.md)。
- WiFi 模式：HTTP `/api/*` + UDP 8766 发现，见 [../docs/api.md](../docs/api.md)。

改固件接口时请同步修改 `src/utils/protocol.js` 与 `src/store/console.js`，并在
[CHANGELOG](../CHANGELOG.md) 记录。