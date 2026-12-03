#!/usr/bin/env python3
"""Checks for the cleanup-only Firebase page and its local fake database."""
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PANEL = ROOT / "index.html"
FAKE = ROOT / "test" / "fake_firebase.py"
ERRORS: list[str] = []


def fail(message: str) -> None:
    ERRORS.append(message)
    print(f"  FAIL {message}", file=sys.stderr)


def request(url: str, method: str = "GET", body=None, json_response: bool = True):
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(url, data=data, method=method,
                                 headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=10) as response:
            raw = response.read().decode()
            return response.status, json.loads(raw) if json_response and raw else raw
    except urllib.error.HTTPError as error:
        return error.code, error.read().decode()


def free_port() -> int:
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def panel_script(html: str) -> str:
    blocks = re.findall(r"<script>(.*?)</script>", html, re.S)
    if len(blocks) != 1:
        fail(f"ожидался один встроенный скрипт очистки, найдено {len(blocks)}")
        return ""
    return blocks[0]


def check_static(html: str, js: str) -> None:
    print("Страница очистки: состав и синтаксис")
    required_ids = ("login", "scan", "clean", "selectRecommended", "selectNone", "testMode", "prodMode")
    for element_id in required_ids:
        if f'id="{element_id}"' not in html:
            fail(f"нет обязательной кнопки #{element_id}")
        if f'$("#{element_id}").addEventListener' not in js:
            fail(f"кнопка #{element_id} не привязана к обработчику")
    for marker in ("const OWNER_EMAIL = \"dimasi4ek229@cb4.game\"", "async function rtdb", "function analyze()", "async function clean()"):
        if marker not in js:
            fail(f"в странице нет обязательной логики: {marker}")
    if "qwertyuiopaj1234@cb4.game" in js:
        fail("страница очистки не должна выдавать qwertyuiopaj1234 серверные права")
    # These operational interfaces were intentionally removed.  A word such as
    # "bans" is allowed in the detector: removing stale data is still cleanup.
    forbidden = ("data-ev=", "setBanner", "clearBanner", "restoreFile", "backup-", "EVENT_MAX", "event7Allowed")
    for marker in forbidden:
        if marker in html or marker in js:
            fail(f"в странице осталась не-уборочная функция: {marker}")
    root_keys = re.search(r"const ROOT_KEYS = new Set\(\[.*?\]\)", js, re.S)
    if not root_keys:
        fail("очистка не задаёт список известных корневых узлов")
    elif '"Tier"' not in root_keys.group(0):
        fail("очистка не должна помечать корневой Tier как неизвестный мусор")
    node = shutil.which("node")
    if node:
        check = subprocess.run([node, "--check", "-"], input=js, text=True, capture_output=True)
        if check.returncode:
            fail("JavaScript не проходит node --check: " + check.stderr.strip()[:300])


def sign_in(base: str, email: str, password: str, create: bool = False) -> str | None:
    endpoint = "signUp" if create else "signInWithPassword"
    code, body = request(f"{base}/v1/accounts:{endpoint}?key=K", "POST", {"email": email, "password": password})
    if code != 200:
        fail(f"{email}: Firebase {endpoint} вернул HTTP {code}: {body}")
        return None
    return body.get("idToken")


def check_fake() -> None:
    print("Подставная база: права владельца и event-operator аккаунта")
    port = free_port()
    base = f"http://127.0.0.1:{port}"
    env = dict(os.environ, FAKE_FB_QUIET="1")
    proc = subprocess.Popen([sys.executable, str(FAKE), str(port)], env=env,
                            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    try:
        deadline = time.time() + 15
        while time.time() < deadline:
            if proc.poll() is not None:
                fail("fake_firebase.py не запустился: " + proc.stderr.read()[:300])
                return
            try:
                if request(f"{base}/__stats.json")[0] == 200:
                    break
            except OSError:
                time.sleep(.1)
        else:
            fail("fake_firebase.py не отвечает")
            return

        code, page = request(f"{base}/", json_response=False)
        if code != 200 or 'id="clean"' not in page:
            fail("подставная база не раздаёт новую страницу очистки")
        owner = sign_in(base, "dimasi4ek229@cb4.game", "admin|cb4v1")
        qwerty = sign_in(base, "qwertyuiopaj1234@cb4.game", "admin|cb4v1", create=True)
        sanch = sign_in(base, "sanch@cb4.game", "admin|cb4v1", create=True)
        if not owner or not qwerty or not sanch:
            return
        if request(f"{base}/.json?auth={owner}")[0] != 200:
            fail("владелец не может прочитать снимок для очистки")
        if request(f"{base}/freeCupsHack.json?auth={owner}", "DELETE")[0] != 200:
            fail("владелец не может удалить корневой мусор")
        for name, token in (("qwertyuiopaj1234", qwerty), ("Sanch", sanch)):
            if request(f"{base}/.json?auth={token}")[0] != 403:
                fail(f"{name} читает корень базы")
            event_code = request(f"{base}/event.json?auth={token}", "PUT", 1)[0]
            if (name == "qwertyuiopaj1234" and event_code != 200) or (name == "Sanch" and event_code != 403):
                fail(f"{name}: неверные права на event")
            if request(f"{base}/users/Player2/cups.json?auth={token}", "PUT", 999)[0] != 403:
                fail(f"{name} меняет чужой профиль через прямой RTDB запрос")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()


def main() -> int:
    html = PANEL.read_text(encoding="utf-8") if PANEL.exists() else ""
    if not html:
        fail("index.html не найден")
    else:
        check_static(html, panel_script(html))
        check_fake()
    if ERRORS:
        print(f"\nСтраница очистки: {len(ERRORS)} проблем(ы)", file=sys.stderr)
        return 1
    print("Страница очистки в порядке: только выбранное удаление и права владельца")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
