<script>
import { store } from './store/console.js'

export default {
  onLaunch() {
    store.init()
  },
  onShow() {
    // 回前台：刷新设备真实状态、恢复轮询；后台期间 BLE 若被系统断开则按策略重连
    store.resume()
  },
  onHide() {
    // 退后台：停止轮询与自动重扫（省电，且安卓后台定时器不可靠），BLE 连接交由系统维持
    store.pause()
  },
}
</script>

<style>
/* ===== ShowBox 控制台 · 全局深色主题（移植 panel.html 视觉语言，触屏尺寸放大） ===== */
page {
  background:
    radial-gradient(900px 480px at 10% -10%, rgba(249, 115, 22, 0.14), transparent 60%),
    radial-gradient(800px 420px at 95% -6%, rgba(56, 189, 248, 0.12), transparent 60%),
    linear-gradient(180deg, #080d19, #070b15);
  color: #e9f0fc;
  font-size: 14px;
  line-height: 1.55;
}
.wrap {
  padding: 12px 12px calc(16px + env(safe-area-inset-bottom));
}
/* 横屏/平板：卡片 flex-wrap 自动双列；竖屏单列 */
.grid {
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
  gap: 12px;
  align-items: flex-start;
}
.grid > .card {
  flex: 1 1 330px;
  min-width: 0;
}
.card {
  position: relative;
  background: linear-gradient(160deg, rgba(20, 32, 56, 0.92), rgba(11, 19, 34, 0.92));
  border: 1px solid #1f2c46;
  border-radius: 14px;
  padding: 14px;
  margin-bottom: 12px;
  box-shadow: 0 8px 26px rgba(0, 0, 0, 0.35);
}
.grid > .card { margin-bottom: 0; }
.card.locked { opacity: 0.5; pointer-events: none; }
.card-head {
  display: flex;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  margin-bottom: 10px;
}
.card-title { font-size: 15px; font-weight: 700; }
.sub { font-size: 11.5px; color: #8ea3c4; margin-top: 2px; }
.hint { font-size: 11.5px; color: #8ea3c4; margin-top: 10px; line-height: 1.6; }
.mono { font-family: monospace; }

/* 按钮：触控目标 ≥44px */
.btn {
  min-height: 44px;
  padding: 0 16px;
  border-radius: 10px;
  border: 1px solid #1f2c46;
  background: #101c31;
  color: #e9f0fc;
  font-size: 13.5px;
  font-weight: 500;
  display: flex;
  align-items: center;
  justify-content: center;
  line-height: 1.3;
}
.btn::after { border: none; }
.btn.primary {
  background: linear-gradient(135deg, #f97316, #fbbf24);
  border: none;
  color: #1b1206;
  font-weight: 700;
}
.btn.danger { border-color: rgba(239, 68, 68, 0.5); color: #fecaca; background: rgba(239, 68, 68, 0.12); }
.btn.ghost { background: transparent; color: #8ea3c4; }
.btn.small { min-height: 36px; padding: 0 12px; font-size: 12.5px; }
.btn.block { width: 100%; }
.btn[disabled] { opacity: 0.45; }
.btn-row { display: flex; flex-direction: row; flex-wrap: wrap; gap: 8px; margin-top: 10px; }
.btn-row .btn { flex: 1 1 auto; }

/* 开关（自定义，触控区域放大） */
.switch {
  position: relative;
  width: 52px;
  height: 30px;
  border-radius: 999px;
  border: 1px solid #2e3f63;
  background: #1a2740;
  flex: none;
  transition: background 0.2s ease;
}
.switch .knob {
  position: absolute;
  top: 2px;
  left: 2px;
  width: 24px;
  height: 24px;
  border-radius: 50%;
  background: #cbd5e1;
  transition: left 0.2s ease;
}
.switch.on { background: linear-gradient(135deg, #f97316, #fbbf24); border-color: transparent; }
.switch.on .knob { left: 24px; background: #fff; }
.switch.disabled { opacity: 0.45; }
.switch-row {
  display: flex;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  min-height: 44px;
}
.switch-row .label { font-size: 13.5px; }
.switch-row .label-sub { font-size: 11px; color: #8ea3c4; }

/* 字段与数值 */
.field-head {
  display: flex;
  flex-direction: row;
  align-items: baseline;
  justify-content: space-between;
  gap: 10px;
  margin: 12px 0 4px;
  font-size: 12.5px;
  color: #8ea3c4;
}
.field-head b { font-size: 15px; color: #e9f0fc; font-weight: 700; }
.field-head b small { font-size: 11px; color: #8ea3c4; font-weight: 500; margin-left: 2px; }
.big { display: flex; align-items: baseline; gap: 4px; color: #8ea3c4; font-size: 12px; }
.big b { font-size: 28px; color: #fff; font-weight: 700; }
.value-row {
  display: flex;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  flex-wrap: wrap;
  margin-bottom: 2px;
}
.scale-labels {
  display: flex;
  flex-direction: row;
  justify-content: space-between;
  font-size: 10.5px;
  color: #5f7191;
}
.presets { display: flex; flex-direction: row; gap: 6px; flex-wrap: wrap; }
.pill-btn {
  min-height: 34px;
  padding: 0 12px;
  border-radius: 999px;
  border: 1px solid #1f2c46;
  background: #0d172a;
  font-size: 12px;
  color: #cbd5e1;
  display: flex;
  align-items: center;
}
.pill-btn::after { border: none; }

/* 效果选择 */
.fx-grid {
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
  gap: 6px;
  margin-top: 4px;
}
.fx-btn {
  flex: 1 1 22%;
  min-height: 44px;
  padding: 4px 2px;
  border-radius: 9px;
  border: 1px solid #1f2c46;
  background: #0d172a;
  font-size: 12px;
  color: #cbd5e1;
  display: flex;
  align-items: center;
  justify-content: center;
  text-align: center;
}
.fx-btn::after { border: none; }
.fx-btn.active {
  border-color: rgba(249, 115, 22, 0.75);
  background: rgba(249, 115, 22, 0.16);
  color: #fed7aa;
  font-weight: 600;
}
.params { margin-top: 12px; border-top: 1px dashed #1f2c46; padding-top: 10px; }

/* 颜色 */
.color-row { display: flex; flex-direction: row; align-items: center; gap: 8px; flex-wrap: wrap; }
.swatch {
  width: 34px;
  height: 34px;
  border-radius: 50%;
  border: 2px solid rgba(255, 255, 255, 0.25);
  flex: none;
}
.swatch.active { border-color: #fff; box-shadow: 0 0 0 3px rgba(249, 115, 22, 0.4); }
.color-dot { width: 14px; height: 14px; border-radius: 4px; display: inline-block; margin-right: 6px; }

/* 旋转底座 */
.tt-grid { display: flex; flex-direction: row; gap: 8px; }
.tt-btn {
  flex: 1;
  min-height: 64px;
  border-radius: 12px;
  border: 1px solid #1f2c46;
  background: #0d172a;
  color: #cbd5e1;
  font-size: 13px;
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  gap: 4px;
}
.tt-btn::after { border: none; }
.tt-btn .ico { font-size: 20px; line-height: 1; }
.tt-btn.active {
  border-color: rgba(56, 189, 248, 0.75);
  background: rgba(56, 189, 248, 0.14);
  color: #bae6fd;
  font-weight: 700;
}

/* 场景 */
.scene-row {
  display: flex;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  background: #0d172a;
  border: 1px solid #1f2c46;
  border-radius: 11px;
  padding: 8px 10px;
  margin-bottom: 8px;
}
.scene-row .name { font-size: 13.5px; color: #dbe7fb; }
.scene-row .actions { display: flex; flex-direction: row; gap: 6px; }

/* 分段选择（息屏模式） */
.seg {
  display: flex;
  flex-direction: row;
  background: #0b1425;
  border: 1px solid #1f2c46;
  border-radius: 10px;
  padding: 2px;
}
.seg-btn {
  flex: 1;
  min-height: 40px;
  border: none;
  border-radius: 8px;
  background: transparent;
  color: #8ea3c4;
  font-size: 12.5px;
  display: flex;
  align-items: center;
  justify-content: center;
}
.seg-btn::after { border: none; }
.seg-btn.active { background: #1c3152; color: #fff; font-weight: 600; }

/* 电源 */
.power-btn {
  width: 100%;
  min-height: 52px;
  border-radius: 11px;
  border: 1px solid rgba(239, 68, 68, 0.45);
  background: rgba(239, 68, 68, 0.1);
  color: #fecaca;
  font-size: 14.5px;
  font-weight: 600;
  display: flex;
  align-items: center;
  justify-content: center;
  margin-top: 12px;
}
.power-btn::after { border: none; }
.power-btn.is-off { border-color: rgba(34, 197, 94, 0.55); background: rgba(34, 197, 94, 0.14); color: #bbf7d0; }
.power-btn[disabled] { opacity: 0.45; }

/* 徽标 / 状态行 */
.pill {
  display: inline-flex;
  align-items: center;
  padding: 4px 10px;
  border-radius: 999px;
  font-size: 11.5px;
  border: 1px solid #1f2c46;
  color: #8ea3c4;
  background: #0b1425;
}
.pill.on { color: #bae6fd; border-color: rgba(56, 189, 248, 0.55); background: rgba(56, 189, 248, 0.12); }
.pill.ok { color: #bbf7d0; border-color: rgba(34, 197, 94, 0.45); background: rgba(34, 197, 94, 0.1); }
.pill.err { color: #fecaca; border-color: rgba(239, 68, 68, 0.5); background: rgba(239, 68, 68, 0.1); }
.stat {
  display: flex;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  padding: 8px 0;
  border-bottom: 1px dashed #1e2e4f;
  font-size: 12.5px;
}
.stat:last-child { border-bottom: none; }
.stat .k { color: #8ea3c4; flex: none; }
.stat .v { text-align: right; color: #e2ecfc; word-break: break-all; }

/* 输入 */
.input {
  min-height: 46px;
  border-radius: 10px;
  border: 1px solid #1f2c46;
  background: #0b1425;
  color: #e9f0fc;
  padding: 0 12px;
  font-size: 13.5px;
  width: 100%;
  box-sizing: border-box;
}
.input-placeholder { color: #5f7191; }
.select-like {
  min-height: 46px;
  border-radius: 10px;
  border: 1px solid #1f2c46;
  background: #0b1425;
  color: #e9f0fc;
  padding: 0 12px;
  font-size: 13px;
  display: flex;
  align-items: center;
  justify-content: space-between;
}
.select-like .arrow { color: #5f7191; font-size: 11px; }

/* 设备列表 */
.device-row {
  display: flex;
  flex-direction: row;
  align-items: center;
  gap: 10px;
  padding: 12px 10px;
  border-radius: 11px;
  border: 1px solid #1f2c46;
  background: #0d172a;
  margin-bottom: 8px;
}
.device-row.selected { border-color: rgba(249, 115, 22, 0.75); background: rgba(249, 115, 22, 0.08); }
.device-row .radio {
  width: 18px;
  height: 18px;
  border-radius: 50%;
  border: 2px solid #2e3f63;
  flex: none;
}
.device-row.selected .radio { border-color: #f97316; background: radial-gradient(circle, #f97316 0 5px, transparent 6px); }
.device-row .info { flex: 1; min-width: 0; }
.device-row .label { font-size: 12.5px; color: #dbe7fb; word-break: break-all; }
.empty { font-size: 12.5px; color: #8ea3c4; padding: 8px 0; }

/* 日志 */
.log-box {
  background: #060b16;
  border: 1px solid #182742;
  border-radius: 10px;
  height: 320px;
  padding: 8px 10px;
  box-sizing: border-box;
}
.log-line { font-family: monospace; font-size: 11px; line-height: 1.7; color: #9fb3d1; word-break: break-all; }
.log-line .t { color: #4b6185; margin-right: 6px; }
.log-line.cmd { color: #7dd3fc; }
.log-line.ok { color: #86efac; }
.log-line.err { color: #fca5a5; }

/* WiFi 配网 */
.wifi-status { font-size: 12px; color: #8ea3c4; line-height: 1.6; margin-bottom: 6px; }
.wifi-form { display: flex; flex-direction: column; gap: 8px; margin-top: 8px; }
.locked { opacity: 0.5; pointer-events: none; }
</style>