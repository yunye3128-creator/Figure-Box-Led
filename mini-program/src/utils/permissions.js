/**
 * 安卓运行时权限与系统设置跳转（仅 App-Android 生效）。
 *
 * 权限模型按设备系统版本分流（与 targetSdkVersion 33 配套）：
 * - Android 12+（API 31+）：BLUETOOTH_SCAN / BLUETOOTH_CONNECT（附近设备权限组）；
 * - Android 6–11：BLE 扫描结果依赖 ACCESS_FINE_LOCATION，且多数机型要求位置服务开启；
 * - 局域网 HTTP / UDP 发现只需 INTERNET 等安装期权限，无运行时弹窗。
 *
 * 非 App 平台（H5 浏览器预览）返回 unsupported，由调用方降级为「仅局域网手动 IP」。
 */

export function isAppAndroid() {
  // #ifdef APP-PLUS
  return typeof plus !== 'undefined' && plus.os.name === 'Android'
  // #endif
  // eslint-disable-next-line no-unreachable
  return false
}

let _sdkCache = 0

/**
 * 读取设备 API 级别。
 * 注意：SDK_INT 是 Build.VERSION 的「静态字段」，Native.js 里 importClass 后应直接
 * 作为属性读取（VERSION.SDK_INT）；早先用 plus.android.getAttribute 取静态字段会拿不到值
 * 而返回 0，导致 Android 12+ 误走「位置权限」分支（该权限在 12+ 被 maxSdkVersion 剥离，
 * 表现为「无法授权位置权限」）。这里用属性读取为主、反射兜底，并缓存结果。
 */
export function sdkInt() {
  // #ifdef APP-PLUS
  if (_sdkCache > 0) return _sdkCache
  if (isAppAndroid()) {
    // 方法 1：importClass 后直接读静态属性
    try {
      const VERSION = plus.android.importClass('android.os.Build$VERSION')
      let v = VERSION.SDK_INT
      if (typeof v !== 'number' || v <= 0) v = plus.android.getAttribute(VERSION, 'SDK_INT')
      if (typeof v === 'number' && v > 0) { _sdkCache = v; return v }
    } catch (e) { /* 继续兜底 */ }
    // 方法 2：经 Build.VERSION 嵌套类读取
    try {
      const Build = plus.android.importClass('android.os.Build')
      const v = Build.VERSION.SDK_INT
      if (typeof v === 'number' && v > 0) { _sdkCache = v; return v }
    } catch (e) { /* 继续兜底 */ }
    // 方法 3：反射读取静态字段
    try {
      const VERSION = plus.android.importClass('android.os.Build$VERSION')
      const cls = plus.android.invoke(VERSION, 'getClass')
      const field = plus.android.invoke(cls, 'getField', 'SDK_INT')
      const v = plus.android.invoke(field, 'getInt', null)
      if (typeof v === 'number' && v > 0) { _sdkCache = v; return v }
    } catch (e) { /* 忽略 */ }
  }
  // #endif
  return 0
}

function blePermissions() {
  if (sdkInt() >= 31) {
    // Android 12+：附近设备权限（扫描/连接）。同时请求定位权限——多数机型（尤其国产 ROM）
    // 的 BLE 扫描结果仍依赖定位权限+位置服务，即便 BLUETOOTH_SCAN 带 neverForLocation
    // 也不保证豁免；一并请求可确保扫描有结果。
    return [
      'android.permission.BLUETOOTH_SCAN',
      'android.permission.BLUETOOTH_CONNECT',
      'android.permission.ACCESS_FINE_LOCATION',
      'android.permission.ACCESS_COARSE_LOCATION',
    ]
  }
  // Android 11-：BLE 扫描结果依赖定位权限（精确+粗略）。
  return ['android.permission.ACCESS_FINE_LOCATION', 'android.permission.ACCESS_COARSE_LOCATION']
}

/** 已授予的权限（不弹窗）。用于冷启动自动重连前静默判断。 */
export function hasBlePermissions() {
  // #ifdef APP-PLUS
  if (!isAppAndroid()) return false
  try {
    const ctx = plus.android.runtimeMainActivity()
    const pm = ctx.getPackageManager()
    plus.android.importClass(pm)
    const pkg = ctx.getPackageName()
    return blePermissions().every((p) => pm.checkPermission(p, pkg) === 0)
  } catch (e) {
    return false
  }
  // #endif
  // eslint-disable-next-line no-unreachable
  return false
}

/** 位置服务是否开启（Android 11- BLE 扫描的隐性前提） */
export function isLocationEnabled() {
  // #ifdef APP-PLUS
  if (!isAppAndroid()) return true
  try {
    const ctx = plus.android.runtimeMainActivity()
    const lm = ctx.getSystemService('location')
    plus.android.importClass(lm)
    if (sdkInt() >= 28) return lm.isLocationEnabled()
    return lm.isProviderEnabled('gps') || lm.isProviderEnabled('network')
  } catch (e) {
    return true
  }
  // #endif
  // eslint-disable-next-line no-unreachable
  return true
}

/**
 * 请求 BLE 所需权限。
 * resolve: { ok:true } 或 { ok:false, reason:'unsupported'|'denied'|'deniedAlways'|'locationOff', message }
 */
export function ensureBlePermissions() {
  return new Promise((resolve) => {
    // #ifdef APP-PLUS
    if (!isAppAndroid()) {
      resolve({ ok: false, reason: 'unsupported', message: '当前平台不支持蓝牙，请使用安卓 App 或局域网连接' })
      return
    }
    const perms = blePermissions()
    const sdk = sdkInt()
    const permNames = perms.map((p) => p.split('.').pop()).join('/')
    plus.android.requestPermissions(
      perms,
      (result) => {
        const granted = result.granted || []
        const deniedAlways = result.deniedAlways || []
        const deniedPresent = result.deniedPresent || []
        if (granted.length >= perms.length) {
          if (!isLocationEnabled()) {
            resolve({
              ok: false, reason: 'locationOff',
              message: '扫描蓝牙需要开启系统「位置信息/定位服务」开关（安卓系统要求，App 不获取您的位置）。请在系统设置或下拉快捷开关中打开定位后重试。',
            })
            return
          }
          resolve({ ok: true })
        } else if (deniedAlways.length) {
          resolve({
            ok: false, reason: 'deniedAlways',
            message: '蓝牙权限被永久拒绝（API ' + sdk + '，需 ' + permNames + '）。请到系统设置 → 应用 → ShowBox 控制台 → 权限，允许「附近的设备」(安卓12+) 或「位置」(安卓11-)',
          })
        } else {
          resolve({
            ok: false, reason: 'denied',
            message: '需要蓝牙权限（API ' + sdk + '，需 ' + permNames + '）。安卓 12+ 授「附近的设备」，安卓 11- 授「位置」',
          })
        }
      },
      (err) => {
        resolve({ ok: false, reason: 'denied', message: '权限请求失败（API ' + sdk + '，需 ' + permNames + '）：' + ((err && err.message) || err) })
      }
    )
    return
    // #endif
    // eslint-disable-next-line no-unreachable
    resolve({ ok: false, reason: 'unsupported', message: '当前平台不支持蓝牙，请使用安卓 App 或局域网连接' })
  })
}

/** 打开系统 WiFi 设置（AP 热点配网引导：安卓 10+ 应用无法静默加入任意 WiFi） */
export function openWifiSettings() {
  // #ifdef APP-PLUS
  if (isAppAndroid()) {
    try {
      const Intent = plus.android.importClass('android.content.Intent')
      const Settings = plus.android.importClass('android.provider.Settings')
      const intent = new Intent(Settings.ACTION_WIFI_SETTINGS)
      plus.android.runtimeMainActivity().startActivity(intent)
      return true
    } catch (e) { /* 回退到应用详情设置 */ }
  }
  // #endif
  return false
}

/** 打开系统定位设置（BLE 扫描需位置服务开启时引导） */
export function openLocationSettings() {
  // #ifdef APP-PLUS
  if (isAppAndroid()) {
    try {
      const Intent = plus.android.importClass('android.content.Intent')
      const Settings = plus.android.importClass('android.provider.Settings')
      const intent = new Intent(Settings.ACTION_LOCATION_SOURCE_SETTINGS)
      plus.android.runtimeMainActivity().startActivity(intent)
      return true
    } catch (e) { /* 忽略 */ }
  }
  // #endif
  return false
}

/** 打开本应用的系统设置页（权限被永久拒绝时引导） */
export function openAppSettings() {
  // #ifdef APP-PLUS
  if (isAppAndroid()) {
    try {
      const Intent = plus.android.importClass('android.content.Intent')
      const Settings = plus.android.importClass('android.provider.Settings')
      const Uri = plus.android.importClass('android.net.Uri')
      const ctx = plus.android.runtimeMainActivity()
      const intent = new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS)
      intent.setData(Uri.fromParts('package', ctx.getPackageName(), null))
      ctx.startActivity(intent)
      return true
    } catch (e) { /* 忽略 */ }
  }
  // #endif
  return false
}