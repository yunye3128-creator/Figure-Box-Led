#!/usr/bin/env python3
"""ShowBox 手办盒 BLE 控制工具（依赖 bleak）。

用法：
  python tools/ble_ctl.py scan
  python tools/ble_ctl.py send "light?ct=4000&b=60&wb=128&wsOn=1"
  python tools/ble_ctl.py status
  python tools/ble_ctl.py shell
  printf "ping\nstatus\n" | python tools/ble_ctl.py shell

默认按广播名前缀 ShowBox-BLE- 自动发现设备，也可以用 --address 指定地址。
"""
import argparse
import asyncio
import sys

from bleak import BleakClient, BleakScanner

SERVICE_UUID = "6f1a0000-7b3c-4d2e-9a10-53484f57424f"
COMMAND_UUID = "6f1a0001-7b3c-4d2e-9a10-53484f57424f"
STATE_UUID = "6f1a0002-7b3c-4d2e-9a10-53484f57424f"
EVENT_UUID = "6f1a0003-7b3c-4d2e-9a10-53484f57424f"


async def find_address(prefix, timeout):
    for dev in await BleakScanner.discover(timeout=timeout):
        if dev.name and dev.name.startswith(prefix):
            return dev.address, dev.name
    raise RuntimeError("未找到广播名以 %r 开头的设备（确认固件已烧录并上电）" % prefix)


class ShowBox:
    def __init__(self, address):
        self.address = address
        self.client = None
        self.events = asyncio.Queue()

    def _on_event(self, _char, data):
        self.events.put_nowait(bytes(data).decode("utf-8", "replace"))

    async def __aenter__(self):
        last = None
        # Windows WinRT 偶发在订阅特征时断开，首次连接做 3 次重试
        for _ in range(3):
            client = BleakClient(self.address, timeout=15.0)
            try:
                await client.connect()
                await client.start_notify(EVENT_UUID, self._on_event)
                self.client = client
                return self
            except Exception as exc:
                last = exc
                try:
                    await client.disconnect()
                except Exception:
                    pass
                await asyncio.sleep(1.0)
        raise last

    async def __aexit__(self, *exc):
        try:
            await self.client.stop_notify(EVENT_UUID)
        except Exception:
            pass
        await self.client.disconnect()

    async def wait_result(self, timeout=3.0):
        loop = asyncio.get_running_loop()
        end = loop.time() + timeout
        while True:
            remaining = end - loop.time()
            if remaining <= 0:
                raise asyncio.TimeoutError("等待 BLE 结果通知超时")
            msg = await asyncio.wait_for(self.events.get(), remaining)
            if msg != "CHG":
                return msg

    async def send(self, command):
        await self.client.write_gatt_char(COMMAND_UUID, command.encode("utf-8"), response=True)
        return await self.wait_result()

    async def state(self):
        raw = await self.client.read_gatt_char(STATE_UUID)
        return raw.decode("utf-8")


async def scan(args):
    devices = await BleakScanner.discover(timeout=args.timeout)
    hit = False
    for dev in devices:
        mark = bool(dev.name and dev.name.startswith(args.prefix))
        print("%-24s %s%s" % (dev.name or "(unknown)", dev.address, "  <-- ShowBox" if mark else ""))
        hit = hit or mark
    if not hit:
        print("未发现 %r 设备" % args.prefix, file=sys.stderr)
        return 1
    return 0


async def run_with(box, args):
    if args.cmd == "status":
        print(await box.state())
        return 0
    if args.cmd == "send":
        res = await box.send(args.command)
        print("result:", res)
        print(await box.state())
        return 0 if res.startswith("OK") else 2
    if args.cmd == "shell":
        for line in sys.stdin:
            command = line.strip()
            if not command:
                continue
            res = await box.send(command)
            print("%-58s -> %s" % (command, res))
            print(await box.state())
        return 0
    return 1


async def session(args):
    address = args.address
    if not address:
        address, name = await find_address(args.prefix, args.timeout)
        print("发现 %s (%s)" % (name, address))
    async with ShowBox(address) as box:
        return await run_with(box, args)


def main():
    parser = argparse.ArgumentParser(description="ShowBox BLE 控制工具")
    parser.add_argument("--address", help="BLE 地址（不填则按广播名前缀扫描）")
    parser.add_argument("--prefix", default="ShowBox-BLE-")
    parser.add_argument("--timeout", type=float, default=8.0)
    sub = parser.add_subparsers(dest="cmd", required=True)
    sub.add_parser("scan", help="扫描附近 BLE 设备")
    sub.add_parser("status", help="读取设备状态 JSON")
    p_send = sub.add_parser("send", help="发送一条命令")
    p_send.add_argument("command")
    sub.add_parser("shell", help="从标准输入逐行发送命令")
    args = parser.parse_args()
    if args.cmd == "scan":
        return asyncio.run(scan(args))
    return asyncio.run(session(args))


if __name__ == "__main__":
    sys.exit(main())
