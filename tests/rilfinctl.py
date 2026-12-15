#!/usr/bin/env python3
"""Small client for Rilfin's test-only QLocalServer control channel."""

from __future__ import annotations

import argparse
import json
import os
import socket
import sys
import tempfile
import time
import uuid
from pathlib import Path


def test_root() -> Path:
    """Shared scratch directory for control-channel artefacts.

    ``RILFIN_TEST_DIR`` wins. Otherwise use ``/tmp/opencode`` when it already
    exists (the agent workflow on this machine) and fall back to the system
    temp directory everywhere else.
    """
    override = os.environ.get("RILFIN_TEST_DIR")
    if override:
        return Path(override)
    preferred = Path(tempfile.gettempdir()) / "opencode"
    return preferred if preferred.is_dir() else Path(tempfile.gettempdir())


DEVICE_ID_PATH = test_root() / "rilfin-test-device-id"
SCREENSHOT_DIR = test_root()


class RilfinControlError(RuntimeError):
    pass


def runtime_dir() -> Path:
    value = os.environ.get("XDG_RUNTIME_DIR")
    if value and os.path.isabs(value):
        return Path(value)
    return Path(f"/run/user/{os.getuid()}")


def socket_path(pid: int) -> Path:
    override = os.environ.get("RILFIN_TEST_SOCKET")
    if override:
        return Path(override)
    return runtime_dir() / f"rilfin-test-{pid}.sock"


def ensure_device_id() -> str:
    DEVICE_ID_PATH.parent.mkdir(parents=True, exist_ok=True)
    if DEVICE_ID_PATH.exists():
        value = DEVICE_ID_PATH.read_text().strip()
        if value:
            return value
    value = str(uuid.uuid4())
    DEVICE_ID_PATH.write_text(value + "\n")
    DEVICE_ID_PATH.chmod(0o600)
    return value


def test_credentials() -> tuple[str, str]:
    """Return the throwaway test account, accepting the historic REEL_* names."""
    user = os.environ.get("RILFIN_TEST_USER") or os.environ.get("REEL_TEST_USER", "")
    password = (os.environ.get("RILFIN_TEST_PASS")
                or os.environ.get("REEL_TEST_PASS", ""))
    return user, password


def test_environment() -> dict[str, str]:
    env = os.environ.copy()
    env["RILFIN_TEST_DEVICE_ID"] = ensure_device_id()
    env["RILFIN_TEST_DEVICE_NAME"] = "Rilfin test"
    env["RILFIN_TEST_CONTROL"] = "1"
    return env


class RilfinControl:
    def __init__(self, pid: int | None = None, timeout: float = 10.0,
                 socket_override: Path | None = None):
        if pid is None:
            pid = int(os.environ.get("RILFIN_PID", "0"))
        if pid <= 0:
            raise RilfinControlError("RILFIN_PID or an explicit pid is required")
        self.pid = pid
        self.path = Path(socket_override) if socket_override is not None else socket_path(pid)
        self.timeout = timeout

    def wait_until_ready(self, timeout: float = 30.0) -> None:
        deadline = time.time() + timeout
        while time.time() < deadline:
            if self.path.exists():
                try:
                    self.send("state")
                    return
                except (OSError, RilfinControlError):
                    pass
            time.sleep(0.1)
        raise RilfinControlError(f"control socket did not appear: {self.path}")

    def send(self, command: str, timeout: float | None = None) -> dict:
        payload = (command.rstrip("\n") + "\n").encode()
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as client:
            client.settimeout(timeout or self.timeout)
            client.connect(str(self.path))
            client.sendall(payload)
            chunks = bytearray()
            while b"\n" not in chunks:
                data = client.recv(65536)
                if not data:
                    break
                chunks.extend(data)
        try:
            return json.loads(chunks.decode().splitlines()[0])
        except (IndexError, json.JSONDecodeError) as error:
            raise RilfinControlError(f"invalid control reply: {chunks!r}") from error

    def key(self, name: str) -> dict:
        return self.send(f"key {name}")

    def text(self, value: str) -> dict:
        return self.send(f"text {value}")

    def click(self, object_name: str) -> dict:
        return self.send(f"click {object_name}")

    def hover(self, object_name: str) -> dict:
        return self.send(f"hover {object_name}")

    def pointer(self, action: str, object_name: str, x: float = 0.5,
                y: float = 0.5) -> dict:
        return self.send(f"pointer {action} {object_name} {x:.4f} {y:.4f}")

    def state(self) -> dict:
        reply = self.send("state")
        if not reply.get("ok"):
            raise RilfinControlError(f"state failed: {reply}")
        return reply

    def resize(self, width: int, height: int) -> dict:
        return self.send(f"resize {width} {height}")

    def queue(self, item_ids: list[str]) -> dict:
        return self.send("queue " + ",".join(item_ids))

    def source(self, index: int) -> dict:
        return self.send(f"source {index}")

    def seek(self, seconds: float) -> dict:
        return self.send(f"seek {seconds:.3f}")

    def segments(self, items: list[dict] | dict) -> dict:
        return self.send("segments " + json.dumps(items, separators=(",", ":")))

    def screenshot(self, name: str) -> str:
        SCREENSHOT_DIR.mkdir(parents=True, exist_ok=True)
        path = SCREENSHOT_DIR / name
        reply = self.send(f"screenshot {path}")
        if not reply.get("ok"):
            raise RilfinControlError(f"screenshot failed: {reply}")
        return str(path)

    def logout(self) -> dict:
        return self.send("logout", timeout=10.0)

    def wait_for(self, predicate, timeout: float = 30.0, interval: float = 0.25,
                 description: str = "condition") -> dict:
        deadline = time.time() + timeout
        last = None
        while time.time() < deadline:
            last = self.state()
            if predicate(last):
                return last
            time.sleep(interval)
        raise RilfinControlError(f"timed out waiting for {description}: {last}")

    def login(self, username: str, password: str, server: str = "http://localhost:8096") -> None:
        self.wait_for(lambda s: not s["auth"]["authenticated"], 30, description="login screen")
        if server and server != "http://localhost:8096":
            self.click("serverField")
            self.key("Home")
            for _ in range(96):
                self.key("Backspace")
            self.text(server)
        self.click("usernameField")
        time.sleep(0.15)
        self.text(username)
        self.click("passwordField")
        time.sleep(0.15)
        self.text(password)
        time.sleep(0.15)
        self.click("connectButton")
        self.wait_for(lambda s: s["auth"]["authenticated"], 30, 0.5, "authentication")
        # Never leave credentials in the UI or logs.
        self.wait_for(lambda s: s["auth"]["authenticated"], 1, 0.1)


def http_logout(server: str, token: str, device_id: str) -> None:
    import urllib.request

    request = urllib.request.Request(
        server.rstrip("/") + "/Sessions/Logout",
        data=b"",
        method="POST",
        headers={
            "Content-Type": "application/json",
            "Authorization": (
                'MediaBrowser Client="Rilfin", Device="Rilfin test", '
                f'DeviceId="{device_id}", Version="0.1.0", Token="{token}"'
            ),
        },
    )
    try:
        with urllib.request.urlopen(request, timeout=10) as response:
            response.read()
    except Exception:
        pass


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pid", type=int)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    if not args.command:
        parser.error("a command is required, for example: state")
    control = RilfinControl(args.pid)
    reply = control.send(" ".join(args.command))
    print(json.dumps(reply, indent=2))
    return 0 if reply.get("ok") else 1


if __name__ == "__main__":
    sys.exit(main())
