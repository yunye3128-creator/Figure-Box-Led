# 安卓 App（展示盒控制器）

手机端控制器的 Android 安装包，调用固件的 HTTP JSON API。用 uni-app 3 + Vue 3
（`mini-program/` 的同一套页面）打包成 `app-plus` APK，不需要微信认证，装完即用。

| 项 | 值 |
| --- | --- |
| 应用名 | 展示盒控制器 |
| 版本 | 1.0.0（versionCode 100） |
| 安装包 | `showbox-control-v1.0.0.apk`，约 14 MB |
| uni-app 应用 ID | `__UNI__1E45AD0` |
| 运行要求 | Android 5.0 及以上，与设备在同一 2.4 GHz 局域网 |
| SHA-256 | `368AA73076887FF7C6B4C54365C7990A73A78AEB8804B979A03BAD920D04DF36` |

## 下载与安装

安装包作为 Release 附件发布，不进 Git 仓库（14 MB 二进制不适合入库）：

1. 打开 [Releases](https://github.com/yunye3128-creator/Figure-Box-Led/releases) 页面；
2. 在 v2.0.0 的 Assets 里下载 `showbox-control-v1.0.0.apk`；
3. 手机允许「安装未知来源应用」后安装。

> 如果从第三方渠道拿到 APK，可先核对上面的 SHA-256，避免装到被改过的包：
> `certutil -hashfile showbox-control-v1.0.0.apk SHA256`（Windows）或 `sha256sum`（Linux/macOS）。

## 使用

1. 手机连上与设备相同的 WiFi（设备只支持 2.4 GHz）；
2. 打开 App，在首页输入设备 IP —— 地址可在 OLED 屏幕或本机控制面板上看到，形如
   `192.168.1.50`，端口不是 80 时写成 `192.168.1.50:8080`；
3. 连接成功后可操作：
   - 补光灯开关、色温（2700–6500 K）、亮度
   - 氛围灯开关、亮度、效果与主色、呼吸周期
   - 旋转底座正转／反转／停止
   - 场景保存与应用
   - 查看 WiFi 状态、IP、像素数量等运行信息

App 通过 `uni.request` 轮询 `/api/status`，操作时调用 `/api/light`、`/api/effect`、
`/api/turntable`、`/api/scene/*`，接口契约见 [api.md](api.md)。

## 与微信小程序的关系

- 微信小程序（`mini-program/`，mp-weixin 构建）**未能在期限内完成微信认证，正式版已
  不可用**，源码保留供参考或自行认证后发布；
- 这个 APK 是同一套页面按 `app-plus` 平台重新打包的结果，功能一致，且不受微信域名
  白名单限制，因此作为当前推荐的手机端方案。

## 自己重新打包

```bash
cd mini-program
npm install
npm run build:app        # 若 package.json 未提供，可用 HBuilderX 打开后「发行 → 原生App-云打包」
```

APK 打包需要 DCloud 账号（云打包）或本地 Android 打包环境；本仓库只提供源码与已构建
的 Release 产物。
