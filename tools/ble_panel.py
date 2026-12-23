#!/usr/bin/env python3
"""ShowBox local control panel backend: Bluetooth mode (BLE via bleak) or WiFi mode (LAN/AP via HTTP).

The two remote-control modes are decoupled in firmware: a device in Bluetooth mode only exposes
BLE GATT control (no WiFi/HTTP), while a device in WiFi mode only exposes HTTP/AP/LAN (no BLE).
"""
import argparse
import asyncio
import http.client
import json
import locale
import re
import socket
import struct
import subprocess
import sys
import threading
import time
import webbrowser
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from bleak import BleakClient, BleakScanner

# 隐藏 subprocess 调用的控制台窗口（Windows），避免扫描时闪出 cmd 黑框。
_CREATE_NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)

try:  # 可选依赖：桌面窗口模式（无需外部浏览器）
    import webview as _webview
except Exception:  # pragma: no cover - 未安装 pywebview 时回退到浏览器模式
    _webview = None

PREFIX = "ShowBox-BLE-"
COMMAND_UUID = "6f1a0001-7b3c-4d2e-9a10-53484f57424f"
STATE_UUID = "6f1a0002-7b3c-4d2e-9a10-53484f57424f"
EVENT_UUID = "6f1a0003-7b3c-4d2e-9a10-53484f57424f"
DISCOVERY_PORT = 8766
DISCOVERY_MAGIC = b"SHOWBOX_DISCOVER"
CMD_MAX = 240
LAN_CMD_MAX = 600
SCAN_TIMEOUT = 5.0
LAN_DISCOVERY_TIMEOUT = 1.6
HTTP_TIMEOUT = 2.5
MAX_LOG = 120


def resource_path(name):
    """Locate a bundled resource (panel.html) both in source tree and PyInstaller onefile exe."""
    bases = []
    if getattr(sys, "frozen", False):
        bases.append(Path(getattr(sys, "_MEIPASS", Path(sys.executable).resolve().parent)))
        bases.append(Path(sys.executable).resolve().parent)
    here = Path(__file__).resolve().parent
    bases.extend([here, here.parent, here / "tools"])
    for base in bases:
        p = base / name
        if p.is_file():
            return p
    return here / name


def decode_console(data):
    if not data:
        return ""
    for enc in ("mbcs", locale.getpreferredencoding(False), "utf-8"):
        try:
            return data.decode(enc, "ignore")
        except Exception:
            continue
    return data.decode("utf-8", "replace")


def parse_target(target):
    """Return (connectable, transport, value) for a device id/address/SSID."""
    t = str(target or "").strip()
    if t.startswith("ble:"):
        return True, "ble", t[4:]
    if t.startswith("lan:"):
        return True, "lan", t[4:]
    if t.startswith("apssid:"):
        return False, "apssid", t[7:]
    if t.startswith("ap:"):
        return False, "apssid", t[3:]
    if re.match(r"^\d{1,3}(\.\d{1,3}){3}$", t):
        return True, "lan", t
    if t.count(":") >= 5:
        return True, "ble", t
    return False, "unknown", t


def parse_lan_target(value):
    v = str(value or "").strip()
    if ":" in v:
        host, port_s = v.rsplit(":", 1)
        try:
            return host, int(port_s)
        except ValueError:
            return v, 80
    return v, 80


class PanelState:
    def __init__(self):
        self.lock = threading.Lock()
        self.connected = False
        self.connecting = False
        self.scanning = False
        self.transport = None
        self.device = None
        self.devices = []
        self.scan_id = 0
        self.state = None
        self.wifi_scan = None
        self.wifi_scan_id = 0
        self.wifi_status = None
        self.logs = deque(maxlen=MAX_LOG)
        self._log_id = 0
        self.last_error = ""

    def log(self, text):
        with self.lock:
            self._log_id += 1
            self.logs.append({
                "id": self._log_id,
                "t": time.strftime("%H:%M:%S"),
                "text": text,
            })

    def begin_scan(self):
        with self.lock:
            if self.scanning:
                return False
            self.scanning = True
        return True

    def finish_scan(self, devices, error=None):
        with self.lock:
            self.scanning = False
            self.devices = devices
            self.scan_id += 1
            if error:
                self.last_error = error

    def set_connection(self, connected, connecting=False, device=None, transport=None, error=None):
        with self.lock:
            self.connected = connected
            self.connecting = connecting
            if device is not None:
                self.device = device
            elif not connected and not connecting:
                self.device = None
            if transport is not None:
                self.transport = transport
            elif not connected:
                self.transport = None
            if not connected and not connecting:
                self.transport = None
                self.wifi_scan = None
                self.wifi_status = None
            if error:
                self.last_error = error

    def set_state(self, state):
        with self.lock:
            self.state = state

    def set_wifi_scan(self, items):
        with self.lock:
            self.wifi_scan = items
            self.wifi_scan_id += 1

    def set_wifi_status(self, obj):
        with self.lock:
            self.wifi_status = obj

    def device_name_for(self, address, transport="ble"):
        with self.lock:
            for item in self.devices:
                if item.get("address", "").upper() == address.upper() and item.get("transport") == transport:
                    return item.get("name") or "ShowBox"
        return "ShowBox"

    def snapshot(self):
        with self.lock:
            return {
                "connected": self.connected,
                "connecting": self.connecting,
                "scanning": self.scanning,
                "transport": self.transport,
                "device": self.device,
                "devices": list(self.devices),
                "scan_id": self.scan_id,
                "state": self.state,
                "wifi_scan": self.wifi_scan,
                "wifi_scan_id": self.wifi_scan_id,
                "wifi_status": self.wifi_status,
                "logs": list(self.logs),
                "last_error": self.last_error,
            }


class Worker:
    """Dedicated asyncio thread for BLE scan/GATT + LAN discovery/HTTP polling."""

    def __init__(self, app):
        self.app = app
        self.loop = asyncio.new_event_loop()
        self.ble_client = None
        self.ble_connected = False
        self.transport = None
        self.lan_host = None
        self.lan_port = 80
        self.lan_connected = False
        self._lan_poll_task = None
        self._lan_fail_count = 0
        self._lan_last_wifi = 0.0
        self._lan_busy = False
        # 状态代际：每次下发命令 +1。轮询/刷新在发起前记录代际，返回时若代际已变，
        # 说明期间有命令下发（设备状态已前进），丢弃这份旧快照，避免旧状态覆盖
        # 命令响应刚写入的新状态（面板 UI 会因此短暂回退到旧值）。
        self._state_gen = 0
        self._seq = 0
        self._refresh_scheduled = False
        self._io_lock = None
        self._ready = threading.Event()
        self.thread = threading.Thread(target=self._run, name="panel-worker", daemon=True)
        self.thread.start()
        self._ready.wait(2.0)

    def _run(self):
        asyncio.set_event_loop(self.loop)
        self._io_lock = asyncio.Lock()
        self._ready.set()
        self.loop.run_forever()

    def stop(self):
        self.loop.call_soon_threadsafe(self.loop.stop)

    def _submit(self, coro):
        fut = asyncio.run_coroutine_threadsafe(coro, self.loop)
        fut.add_done_callback(self._future_error)
        return fut

    def _future_error(self, fut):
        try:
            exc = fut.exception()
        except Exception:
            return
        if exc:
            self.app.log("internal error: %s" % exc)

    # ----- public API (called from HTTP threads) -----

    def scan(self):
        if not self.app.begin_scan():
            return False
        self._submit(self._scan())
        return True

    def connect(self, target):
        self._submit(self._connect(target))
        return True

    def disconnect(self):
        self._submit(self._disconnect())

    def refresh(self):
        if not self.app.connected:
            return False
        if self.transport == "lan" and self.lan_connected:
            self._submit(self._lan_refresh_once())
            return True
        if self.transport == "ble" and self.ble_connected and self.ble_client is not None:
            self._submit(self._read_state())
            return True
        return False

    def send_cmd(self, cmd):
        if not self.app.connected:
            return False
        if self.transport == "lan" and self.lan_connected:
            self._submit(self._lan_send(cmd))
            return True
        if self.transport == "ble" and self.ble_connected and self.ble_client is not None:
            self._submit(self._send_ble(cmd))
            return True
        return False

    # ----- BLE transport -----

    def _on_disconnected(self, client):
        if client is not self.ble_client:
            return
        self.ble_client = None
        self.ble_connected = False
        if self.transport == "ble":
            self.transport = None
        self.app.log("BLE disconnected")
        self.app.set_connection(False)

    def _on_event(self, _char, data):
        msg = bytes(data).decode("utf-8", "replace").strip()
        asyncio.create_task(self._handle_event(msg))

    def _schedule_refresh(self):
        if self._refresh_scheduled:
            return
        self._refresh_scheduled = True
        asyncio.create_task(self._refresh_worker())

    async def _refresh_worker(self):
        try:
            await asyncio.sleep(0.03)
            await self._read_state()
        finally:
            self._refresh_scheduled = False

    async def _handle_event(self, msg):
        if not msg:
            return
        self.app.log("<- " + msg)
        if msg == "CHG" or msg.startswith("OK") or msg.startswith("ERR"):
            self._schedule_refresh()

    async def _connect_ble(self, address, seq):
        last_err = None
        for attempt in range(3):
            if seq != self._seq:
                return
            client = BleakClient(
                address, timeout=15.0, disconnected_callback=self._on_disconnected
            )
            try:
                await client.connect()
                if seq != self._seq:
                    await client.disconnect()
                    return
                await client.start_notify(EVENT_UUID, self._on_event)
                if seq != self._seq:
                    await client.disconnect()
                    return
                self.ble_client = client
                self.ble_connected = True
                self.transport = "ble"
                name = self.app.device_name_for(address, "ble")
                device = {
                    "id": "ble:" + address,
                    "name": name,
                    "address": address,
                    "transport": "ble",
                    "connMode": "ble",
                    "label": "%s (%s) · 蓝牙模式" % (name, address),
                }
                self.app.set_connection(True, connecting=False, device=device, transport="ble")
                self.app.log("connected %s (%s) via BLE" % (name, address))
                await self._read_state()
                return
            except Exception as exc:
                last_err = exc
                try:
                    await client.disconnect()
                except Exception:
                    pass
                if seq != self._seq:
                    return
                if attempt < 2:
                    self.app.log("retry %d/3: %s" % (attempt + 1, exc))
                    await asyncio.sleep(1.0)
        if seq == self._seq:
            self.app.log("connect failed: %s" % last_err)
            self.app.set_connection(False, connecting=False, error=str(last_err))

    async def _send_ble(self, cmd):
        try:
            async with self._io_lock:
                client = self.ble_client
                if client is None or not client.is_connected or not self.ble_connected:
                    self.app.log("not connected: " + cmd)
                    return
                await client.write_gatt_char(COMMAND_UUID, cmd.encode("utf-8"), response=True)
            self.app.log("-> " + cmd)
        except Exception as exc:
            if self.ble_connected:
                self.app.log("send failed: %s" % exc)

    async def _read_state(self):
        try:
            async with self._io_lock:
                client = self.ble_client
                if client is None or not client.is_connected or not self.ble_connected:
                    return
                raw = await client.read_gatt_char(STATE_UUID)
            data = json.loads(raw.decode("utf-8", "replace"))
            if self.ble_client is not None and self.ble_connected:
                self.app.set_state(data)
        except Exception as exc:
            if self.ble_connected:
                self.app.log("state read failed: %s" % exc)

    # ----- LAN / AP transport (WiFi mode) -----

    def _lan_fetch(self, host, port, path, timeout=HTTP_TIMEOUT):
        conn = http.client.HTTPConnection(host, port, timeout=timeout)
        try:
            conn.request("GET", path)
            resp = conn.getresponse()
            raw = resp.read().decode("utf-8", "replace")
            return resp.status, raw
        finally:
            conn.close()

    async def _connect_lan(self, host, port, seq):
        try:
            status, text = await asyncio.to_thread(self._lan_fetch, host, port, "/api/status")
            if seq != self._seq:
                return
            if status != 200:
                raise RuntimeError("HTTP %d" % status)
            data = json.loads(text)
        except Exception as exc:
            if seq == self._seq:
                self.app.log("connect failed: %s" % exc)
                self.app.set_connection(False, connecting=False, error=str(exc))
            return

        self.lan_host = host
        self.lan_port = port
        self.lan_connected = True
        self.transport = "lan"
        self._lan_fail_count = 0
        self._lan_last_wifi = 0.0
        name = "ShowBox"
        ap_hotspot = (host == "192.168.4.1")
        device = {
            "id": "lan:%s:%d" % (host, port),
            "name": name,
            "address": host,
            "port": port,
            "transport": "lan",
            "connMode": "wifi",
            "label": "%s (%s) · %s" % (name, host, "WiFi 模式 · AP 热点" if ap_hotspot else "WiFi 模式 · 局域网"),
        }
        self.app.set_connection(True, connecting=False, device=device, transport="lan")
        self.app.set_state(data)
        self.app.log("connected %s:%d via LAN" % (host, port))
        try:
            ws, wt = await asyncio.to_thread(self._lan_fetch, host, port, "/api/wifi/status", 1.5)
            if seq == self._seq and ws == 200:
                self.app.set_wifi_status(json.loads(wt))
        except Exception:
            pass
        self._lan_poll_task = asyncio.create_task(self._lan_poll_loop(host, port, seq))

    async def _lan_poll_loop(self, host, port, seq):
        while seq == self._seq and self.lan_connected:
            if self._lan_busy:
                await asyncio.sleep(0.15)
                continue
            try:
                gen = self._state_gen
                status, text = await asyncio.to_thread(self._lan_fetch, host, port, "/api/status", 2.0)
                if seq != self._seq:
                    return
                if status != 200:
                    raise RuntimeError("HTTP %d" % status)
                data = json.loads(text)
                self._lan_fail_count = 0
                # 期间若有命令下发，这份状态已过期，丢弃（命令响应会写入新状态）。
                if gen == self._state_gen:
                    self.app.set_state(data)
                now = time.monotonic()
                if self._lan_last_wifi == 0.0 or (now - self._lan_last_wifi) >= 1.0:
                    self._lan_last_wifi = now
                    try:
                        ws, wt = await asyncio.to_thread(
                            self._lan_fetch, host, port, "/api/wifi/status", 1.5
                        )
                        if seq == self._seq and ws == 200:
                            self.app.set_wifi_status(json.loads(wt))
                    except Exception:
                        pass
            except Exception as exc:
                if seq != self._seq:
                    return
                self._lan_fail_count += 1
                if self._lan_fail_count >= 3:
                    self.lan_connected = False
                    self.lan_host = None
                    if self.transport == "lan":
                        self.transport = None
                    self.app.log("LAN connection lost: %s" % exc)
                    self.app.set_connection(False, error=str(exc))
                    return
            await asyncio.sleep(0.45)

    async def _lan_refresh_once(self):
        host, port = self.lan_host, self.lan_port
        if not host or not self.lan_connected:
            return
        try:
            gen = self._state_gen
            status, text = await asyncio.to_thread(self._lan_fetch, host, port, "/api/status")
            if status == 200 and self.lan_connected and gen == self._state_gen:
                self.app.set_state(json.loads(text))
            ws, wt = await asyncio.to_thread(self._lan_fetch, host, port, "/api/wifi/status", 1.5)
            if ws == 200 and self.lan_connected:
                self.app.set_wifi_status(json.loads(wt))
        except Exception as exc:
            if self.lan_connected:
                self.app.log("refresh failed: %s" % exc)

    async def _lan_send(self, cmd):
        cmd = cmd.strip()
        host, port = self.lan_host, self.lan_port
        if not host or not self.lan_connected or self.transport != "lan":
            self.app.log("not connected: " + cmd)
            return
        self.app.log("-> " + cmd)
        path, _, query = cmd.partition("?")
        path = path.lstrip("/")
        if path.startswith("api/"):
            path = path[4:]

        if path == "ping":
            self.app.log("<- OK ping")
            return
        if path == "status":
            await self._lan_refresh_once()
            self.app.log("<- OK status")
            return

        target = "/api/" + path + (("?" + query) if query else "")
        timeout = 15.0 if path == "wifi/scan" else HTTP_TIMEOUT
        self._lan_busy = True
        # 命令下发即推进代际：作废所有在途轮询快照；只有最新一条命令的响应
        # 可以写入状态，避免连续操作时旧命令的响应晚到、覆盖新状态。
        self._state_gen += 1
        cmd_gen = self._state_gen
        try:
            status, text = await asyncio.to_thread(self._lan_fetch, host, port, target, timeout)
        except Exception as exc:
            self._lan_busy = False
            self.app.log("send failed: %s" % exc)
            self.app.log("<- ERR:io")
            return
        self._lan_busy = False

        data = {}
        try:
            parsed = json.loads(text) if text else {}
            if isinstance(parsed, dict):
                data = parsed
        except Exception:
            pass

        if status != 200:
            err = data.get("error") if isinstance(data, dict) else None
            self.app.log("<- ERR:%s" % (err or ("http_%d" % status)))
            return

        if path == "wifi/scan":
            items = data.get("items", []) if isinstance(data, dict) else []
            self.app.set_wifi_scan(items)
            self.app.log("<- OK wifi/scan")
            return
        if path in ("wifi/config", "wifi/forget"):
            self.app.log("<- OK " + path)
            try:
                ws, wt = await asyncio.to_thread(self._lan_fetch, host, port, "/api/wifi/status", 1.5)
                if ws == 200 and self.lan_connected:
                    self.app.set_wifi_status(json.loads(wt))
            except Exception:
                pass
            return
        if path == "wifi/status":
            if isinstance(data, dict):
                self.app.set_wifi_status(data)
            self.app.log("<- OK wifi/status")
            return

        self.app.log("<- OK " + path)
        if data and ("ct" in data or "fx" in data or "softOff" in data):
            if cmd_gen == self._state_gen:
                self.app.set_state(data)

    async def _disconnect(self):
        self._seq += 1
        self.app.connecting = False
        task = self._lan_poll_task
        self._lan_poll_task = None
        if task is not None:
            task.cancel()
        client, self.ble_client = self.ble_client, None
        self.ble_connected = False
        self.lan_connected = False
        self.lan_host = None
        self.transport = None
        if client is not None:
            try:
                await client.stop_notify(EVENT_UUID)
            except Exception:
                pass
            try:
                await client.disconnect()
            except Exception:
                pass
        self.app.log("disconnected")
        self.app.set_connection(False)

    async def _close_current(self):
        task = self._lan_poll_task
        self._lan_poll_task = None
        if task is not None:
            task.cancel()
        client, self.ble_client = self.ble_client, None
        self.ble_connected = False
        self.lan_connected = False
        self.lan_host = None
        self.transport = None
        if client is not None:
            try:
                await client.stop_notify(EVENT_UUID)
            except Exception:
                pass
            try:
                await client.disconnect()
            except Exception:
                pass

    # ----- connect / disconnect dispatch -----

    async def _connect(self, target):
        self._seq += 1
        seq = self._seq
        await self._close_current()
        if seq != self._seq:
            return
        self.app.connecting = True
        self.app.set_connection(False, connecting=True, transport=None)
        kind, transport, value = parse_target(target)
        self.app.log("connecting %s ..." % target)
        if not kind:
            msg = "device AP hotspot is not directly connectable"
            self.app.log("connect failed: %s" % msg)
            self.app.set_connection(False, connecting=False, error=msg)
            return
        if transport == "ble":
            await self._connect_ble(value, seq)
            return
        if transport == "lan":
            host, port = parse_lan_target(value)
            await self._connect_lan(host, port, seq)
            return
        self.app.set_connection(False, connecting=False, error="unknown transport")

    # ----- scanning -----

    async def _scan(self):
        try:
            self.app.log("scanning devices (Bluetooth mode + WiFi mode) ...")
            res = await asyncio.gather(
                self._scan_ble(), self._scan_lan(), self._scan_ap_ssids(), return_exceptions=True
            )
            ble_items = res[0] if isinstance(res[0], list) else []
            lan_items = res[1] if isinstance(res[1], list) else []
            ap_items = res[2] if isinstance(res[2], list) else []
            for r in res:
                if isinstance(r, Exception):
                    self.app.log("scan part failed: %s" % r)
            if any(str(it.get("address", "")).startswith("192.168.4.") for it in lan_items):
                ap_items = []
            items = []
            seen = set()
            for it in lan_items + ble_items + ap_items:
                key = it.get("id")
                if key in seen:
                    continue
                seen.add(key)
                items.append(it)
            self.app.finish_scan(items)
            self.app.log("scan done: %d device(s)" % len(items))
        except Exception as exc:
            self.app.finish_scan([], error=str(exc))
            self.app.log("scan failed: %s" % exc)

    async def _scan_ble(self):
        if self.transport == "ble" and self.ble_connected:
            return []
        try:
            found = await BleakScanner.discover(timeout=SCAN_TIMEOUT)
            items = []
            for d in found:
                if d.name and d.name.startswith(PREFIX):
                    addr = d.address
                    items.append({
                        "id": "ble:" + addr,
                        "name": d.name,
                        "address": addr,
                        "transport": "ble",
                        "connMode": "ble",
                        "label": "%s (%s) · 蓝牙模式" % (d.name, addr),
                    })
            items.sort(key=lambda x: x["name"])
            return items
        except Exception as exc:
            self.app.log("BLE scan failed: %s" % exc)
            return []

    def _local_broadcasts(self):
        targets = set()
        try:
            host = socket.gethostname()
            for info in socket.getaddrinfo(host, None, socket.AF_INET):
                ip = info[4][0]
                if ip.startswith("127."):
                    continue
                parts = ip.split(".")
                targets.add(".".join(parts[:3] + ["255"]))
        except Exception:
            pass
        try:
            out = subprocess.run(
                ["ipconfig"], capture_output=True, timeout=3,
                creationflags=_CREATE_NO_WINDOW,
            ).stdout
            text = decode_console(out)
            ips = []
            masks = []
            for line in text.splitlines():
                if ":" not in line:
                    continue
                vals = re.findall(r"\d{1,3}(?:\.\d{1,3}){3}", line)
                if len(vals) != 1:
                    continue
                val = vals[0]
                low = line.lower()
                if "mask" in low or "\u63a9\u7801" in line:
                    masks.append(val)
                elif "ipv4" in low or "\u5730\u5740" in line:
                    ips.append(val)
            for ip in ips:
                try:
                    ip_i = struct.unpack("!I", socket.inet_aton(ip))[0]
                except OSError:
                    continue
                for mask in masks:
                    try:
                        m_i = struct.unpack("!I", socket.inet_aton(mask))[0]
                    except OSError:
                        continue
                    if m_i == 0:
                        continue
                    bcast = ip_i | (~m_i & 0xFFFFFFFF)
                    targets.add(socket.inet_ntoa(struct.pack("!I", bcast)))
        except Exception:
            pass
        return list(targets)

    def _lan_discover_sync(self):
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
            sock.settimeout(0.2)
            sock.bind(("", 0))
            targets = ["255.255.255.255", "192.168.4.1", "192.168.4.255"]
            targets.extend(self._local_broadcasts())
            targets = list(dict.fromkeys(targets))
            for t in targets:
                try:
                    sock.sendto(DISCOVERY_MAGIC, (t, DISCOVERY_PORT))
                except OSError:
                    pass
            started = time.monotonic()
            deadline = started + LAN_DISCOVERY_TIMEOUT
            resend_at = started + 0.5
            seen = {}
            while True:
                now = time.monotonic()
                if now >= deadline:
                    break
                if now >= resend_at:
                    resend_at = now + 0.7
                    for t in targets:
                        try:
                            sock.sendto(DISCOVERY_MAGIC, (t, DISCOVERY_PORT))
                        except OSError:
                            pass
                try:
                    data, addr = sock.recvfrom(1024)
                except socket.timeout:
                    continue
                except OSError:
                    break
                try:
                    obj = json.loads(data.decode("utf-8", "replace"))
                except Exception:
                    continue
                if not isinstance(obj, dict) or obj.get("showbox") != 1:
                    continue
                ip = str(obj.get("ip") or addr[0]).strip()
                if not ip or ip == "0.0.0.0":
                    ip = addr[0]
                try:
                    port = int(obj.get("port") or 80)
                except (TypeError, ValueError):
                    port = 80
                key = (ip, port)
                if key in seen:
                    continue
                dev_id = str(obj.get("id") or "ShowBox")
                ap_ip = str(obj.get("apIp") or "").strip()
                mode = "WiFi 模式 · AP 热点" if (ap_ip or obj.get("provisioning")) else "WiFi 模式 · 局域网"
                seen[key] = {
                    "id": "lan:%s:%d" % (ip, port),
                    "name": dev_id,
                    "address": ip,
                    "port": port,
                    "transport": "lan",
                    "connMode": "wifi",
                    "label": "%s (%s) · %s" % (dev_id, ip, mode),
                }
            return list(seen.values())
        finally:
            sock.close()

    async def _scan_lan(self):
        try:
            return await asyncio.to_thread(self._lan_discover_sync)
        except Exception as exc:
            self.app.log("LAN scan failed: %s" % exc)
            return []

    def _scan_ap_ssids_sync(self):
        if sys.platform != "win32":
            return []
        try:
            out = subprocess.run(
                ["netsh", "wlan", "show", "networks", "mode=bssid"],
                capture_output=True,
                timeout=4,
                creationflags=_CREATE_NO_WINDOW,
            ).stdout
        except Exception:
            return []
        text = decode_console(out)
        items = []
        seen = set()
        for line in text.splitlines():
            m = re.match(r"^\s*SSID\s+\d+\s*:\s*(.*?)\s*$", line)
            if not m:
                continue
            ssid = m.group(1).strip()
            if not ssid or "ShowBox" not in ssid or ssid in seen:
                continue
            seen.add(ssid)
            items.append({
                "id": "apssid:" + ssid,
                "name": ssid,
                "address": ssid,
                "transport": "apssid",
                "label": "%s (设备 AP 热点) · 需先连接此 Wi-Fi 再扫描" % ssid,
            })
        return items

    async def _scan_ap_ssids(self):
        try:
            return await asyncio.to_thread(self._scan_ap_ssids_sync)
        except Exception:
            return []


class PanelHandler(BaseHTTPRequestHandler):
    server_version = "ShowBoxPanel/1.1"

    def log_message(self, fmt, *args):
        return

    @property
    def app(self):
        return self.server.app

    @property
    def worker(self):
        return self.server.app.worker

    def _send_bytes(self, body, content_type, code=200):
        try:
            self.send_response(code)
            self.send_header("Content-Type", content_type)
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def _send_json(self, obj, code=200):
        body = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self._send_bytes(body, "application/json; charset=utf-8", code)

    def _read_json(self):
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            return None
        if length <= 0 or length > 4096:
            return None
        try:
            return json.loads(self.rfile.read(length).decode("utf-8"))
        except Exception:
            return None

    def do_GET(self):
        path = self.path.split("?", 1)[0]
        if path in ("/", "/index.html"):
            html_path = resource_path("panel.html")
            try:
                self._send_bytes(html_path.read_bytes(), "text/html; charset=utf-8")
            except OSError as exc:
                self._send_json({"ok": False, "error": str(exc)}, 500)
        elif path == "/api/snapshot":
            self._send_json(self.app.snapshot())
        elif path == "/favicon.ico":
            self._send_bytes(b"", "image/x-icon", 204)
        else:
            self._send_json({"ok": False, "error": "not found"}, 404)

    def do_POST(self):
        path = self.path.split("?", 1)[0]
        body = self._read_json() or {}
        if path == "/api/scan":
            if self.app.connecting:
                self._send_json({"ok": False, "error": "busy connecting"}, 409)
            elif not self.worker.scan():
                self._send_json({"ok": False, "error": "scan already running"}, 409)
            else:
                self._send_json({"ok": True})
        elif path == "/api/connect":
            target = str(body.get("id") or body.get("address") or "").strip()
            if not target:
                self._send_json({"ok": False, "error": "missing device id"}, 400)
                return
            connectable, transport, value = parse_target(target)
            if not connectable:
                if transport == "apssid":
                    self._send_json({
                        "ok": False,
                        "error": "ap_hotspot",
                        "ssid": value,
                        "message": "Connect your computer Wi-Fi to %s first, then scan and connect." % value,
                    }, 409)
                else:
                    self._send_json({"ok": False, "error": "bad device id"}, 400)
                return
            self.worker.connect(target)
            self._send_json({"ok": True})
        elif path == "/api/disconnect":
            self.worker.disconnect()
            self._send_json({"ok": True})
        elif path == "/api/refresh":
            self._send_json({"ok": self.worker.refresh()})
        elif path == "/api/command":
            cmd = str(body.get("cmd", "")).strip()
            limit = CMD_MAX if self.app.transport == "ble" else LAN_CMD_MAX
            if not cmd:
                self._send_json({"ok": False, "error": "empty command"}, 400)
            elif len(cmd.encode("utf-8")) > limit:
                self._send_json({"ok": False, "error": "command too long"}, 400)
            elif not self.app.connected:
                self._send_json({"ok": False, "error": "not connected"}, 409)
            elif not self.worker.send_cmd(cmd):
                self._send_json({"ok": False, "error": "not connected"}, 409)
            else:
                self._send_json({"ok": True})
        else:
            self._send_json({"ok": False, "error": "not found"}, 404)


class PanelServer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True


def main():
    parser = argparse.ArgumentParser(description="ShowBox local control panel (Bluetooth mode + WiFi mode)")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--no-browser", action="store_true", help="do not auto-open a browser tab")
    parser.add_argument("--desktop", action="store_true", default=True,
                        help="run in a native desktop window (default; use --no-desktop for browser mode)")
    parser.add_argument("--no-desktop", dest="desktop", action="store_false",
                        help="run the local HTTP server only, without opening a window")
    args = parser.parse_args()

    app = PanelState()
    worker = Worker(app)
    app.worker = worker
    try:
        server = PanelServer(("127.0.0.1", args.port), PanelHandler)
    except OSError as exc:
        print("cannot listen on 127.0.0.1:%d: %s" % (args.port, exc), file=sys.stderr)
        worker.stop()
        return 1
    server.app = app
    url = "http://127.0.0.1:%d/" % args.port
    print("ShowBox panel: %s  (Ctrl+C to exit)" % url)

    # 在后台线程运行 HTTP 服务，避免阻塞窗口主线程。
    server_thread = threading.Thread(target=server.serve_forever,
                                     kwargs={"poll_interval": 0.5}, daemon=True)
    server_thread.start()

    if args.desktop and _webview is not None:
        try:
            window = _webview.create_window(
                "ShowBox 控制台", url, width=1040, height=860,
                min_size=(860, 640), confirm_close=False,
            )
            _webview.start(gui="edgechromium" if sys.platform.startswith("win") else None)
        except Exception as exc:
            print("desktop window failed (%s); falling back to browser mode." % exc, file=sys.stderr)
            if not args.no_browser:
                threading.Timer(0.4, lambda: webbrowser.open(url)).start()
            try:
                server_thread.join()
            except KeyboardInterrupt:
                pass
        finally:
            worker.stop()
            server.shutdown()
            server.server_close()
            return 0

    if not args.no_browser:
        threading.Timer(0.4, lambda: webbrowser.open(url)).start()
    try:
        server_thread.join()
    except KeyboardInterrupt:
        print("\nbye")
    finally:
        worker.stop()
        server.shutdown()
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
