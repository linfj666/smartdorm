#!/usr/bin/env python3
"""Reproducible TCP protocol checks for device_simulator.exe (Python 3 stdlib only).

Start device_simulator.exe first (default 127.0.0.1:45454), then run:
    python tests/sim_protocol_test.py
The script also tolerates the main app streaming telemetry at the same time.
"""
import argparse
import json
import socket
import sys
import time


class LineClient:
    def __init__(self, host, port, timeout=3.0):
        self.sock = socket.create_connection((host, port), timeout=timeout)
        self.sock.settimeout(timeout)
        self.buf = b""

    def read_obj(self):
        while b"\n" not in self.buf:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise ConnectionError("simulator closed the connection")
            self.buf += chunk
        line, self.buf = self.buf.split(b"\n", 1)
        return json.loads(line.decode("utf-8"))

    def read_until(self, predicate, limit=5000):
        for _ in range(limit):
            msg = self.read_obj()
            if predicate(msg):
                return msg
        raise TimeoutError("expected message not observed")

    def send(self, obj):
        self.sock.sendall((json.dumps(obj, ensure_ascii=False, separators=(",", ":")) + "\n").encode("utf-8"))

    def close(self):
        self.sock.close()


def command(seq, device_id, name, params=None):
    return {
        "protocol": "smartdorm-v1", "msg_type": "command", "device_id": device_id,
        "seq": seq, "timestamp": int(time.time() * 1000),
        "payload": {"command": name, "params": params or {}},
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=45454)
    args = ap.parse_args()
    c = LineClient(args.host, args.port)
    try:
        hello = c.read_until(lambda m: m.get("msg_type") == "hello")
        assert hello["payload"]["devices"] == 30, hello
        print("PASS hello: 30 virtual devices")

        base = 900000 + int(time.time()) % 10000
        c.send(command(base + 1, "gateway", "not_a_command"))
        ack = c.read_until(lambda m: m.get("msg_type") == "ack" and m.get("seq") == base + 1)
        assert ack["payload"]["status"] == "error" and ack["payload"]["error"] == "unknown_command", ack
        print("PASS unknown command -> error ack")

        c.send(command(base + 2, "D9-999", "set_anomaly", {"type": "overpower", "seconds": 1}))
        ack = c.read_until(lambda m: m.get("msg_type") == "ack" and m.get("seq") == base + 2)
        assert ack["payload"]["status"] == "error" and ack["payload"]["error"] == "device_not_found", ack
        print("PASS unknown device -> error ack")

        c.sock.sendall(b"not-a-json-line\n")
        c.send(command(base + 3, "gateway", "get_status"))
        ack = c.read_until(lambda m: m.get("msg_type") == "ack" and m.get("seq") == base + 3)
        assert ack["payload"]["status"] == "ok", ack
        assert ack["payload"]["total_devices"] == 30, ack
        print("PASS invalid JSON ignored; simulator still answers get_status")
        print("ALL PROTOCOL CHECKS PASSED")
    finally:
        c.close()


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print("FAIL:", exc, file=sys.stderr)
        raise SystemExit(1)
