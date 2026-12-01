# 手机客户端（uni-app）

> ⚠️ 微信小程序未完成认证，正式版已不可用；实际发布的是用同一套页面打包的安卓 App
> （`docs/app.md`）。小程序构建仅在你自行认证后才有意义。

手办盒的 uni-app 客户端，uni-app 3 + Vue 3 + Vite，可编译为 `mp-weixin`（小程序）或
`app-plus`（安卓 App）。它通过设备 IP 直连固件的 HTTP 接口，与内置网页共用同一套 API。

```bash
npm install
npm run dev:mp-weixin      # 用微信开发者工具打开 dist/dev/mp-weixin
npm run build:mp-weixin    # 发布构建，产物在 dist/build/mp-weixin
```

打开小程序后，在首页填入设备 IP（如 `192.168.1.50`）即可连接。

- 构建与真机调试细节：[../docs/mini-program.md](../docs/mini-program.md)
- 接口约定：[../docs/api.md](../docs/api.md)

> 微信正式版只允许请求已备案的 HTTPS 域名，直连 `http://内网IP` 仅能在开发版／
> 体验版（关闭域名校验）下使用。
