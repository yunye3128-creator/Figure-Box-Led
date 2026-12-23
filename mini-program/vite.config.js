import { defineConfig } from 'vite'
import uniModule from '@dcloudio/vite-plugin-uni'
// https://vitejs.dev/config/
// package.json 声明 "type": "module" 后，CJS 的 uni 插件默认导出可能被包一层 default，
// 这里做互操作兼容，保证 uni 始终是可调用函数。
const uni = typeof uniModule === 'function' ? uniModule : uniModule.default
export default defineConfig({
  plugins: [
    uni(),
  ],
})
