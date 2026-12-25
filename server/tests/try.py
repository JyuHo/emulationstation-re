"""Plays two players, and some wrong ones, against a server: try.py http://127.0.0.1:8787

With --abuse, also asks far too much, and this address is then refused for 24 hours: only for a server of your own."""

import json
import secrets
import sys
import threading
import time
import urllib.error
import urllib.request

SERVER = sys.argv[1].rstrip("/")


def call(path, body=None, raw=None):
    data = raw if raw is not None else json.dumps(body).encode() if body is not None else None
    request = urllib.request.Request(SERVER + path, data, {"User-Agent": "versus-try"})
    try:
        with urllib.request.urlopen(request, timeout=40) as answer:
            return answer.status, json.load(answer)
    except urllib.error.HTTPError as error:
        return error.code, json.load(error)


def search(name, game="sfiii3", player=None, **pings):
    same = {"game_sum": "0" * 32, "core_sum": "1" * 32} | ({"player": player} if player else {})
    return call("/v1/search", {"game": game, "name": name, "pings": pings or {"madrid": 30}, **same})


def check(what, right):
    print("ok  " if right else "FAIL", what)
    check.failed |= not right


check.failed = False

status, first = search("Ken", madrid=20, nyc=70)
check("a player enters", status == 200 and len(first["ticket"]) == 32)
status, players = call("/v1/players")
check("the player is counted", players.get("sfiii3") == 1)

answers = {}
start = time.time()
thread = threading.Thread(target=lambda: answers.update(ken=(call("/v1/wait", first), time.time() - start)))
thread.start()
time.sleep(1.5)
_, second = search("Ryu", madrid=35, nyc=60)
_, ryu = call("/v1/wait", second)
thread.join()
(_, ken), waited = answers["ken"]
check("they find each other", ken["state"] == ryu["state"] == "matched")
check("same code, two roles", ken["code"] == ryu["code"] and (ken["role"], ryu["role"]) == ("host", "join"))
check(
    "names and connection",
    (ken["opponent"], ryu["opponent"], ken["relay"], ken["ping"]) == ("Ryu", "Ken", "madrid", 55),
)
check(f"the first one knows quickly ({waited:.1f} s)", 1 < waited < 4)
start = time.time()
thread = threading.Thread(target=lambda: answers.update(ken=(call("/v1/accept", first)[1], time.time() - start)))
thread.start()
time.sleep(1.5)
check("both accept", call("/v1/accept", second)[1] == {"state": "ready"})
thread.join()
check("the first one waited for it", answers["ken"][0] == {"state": "ready"} and 1 < answers["ken"][1] < 4)
check("nobody waits anymore", call("/v1/players")[1] == {})

_, first = search("Ken")
_, second = search("Ryu")
call("/v1/wait", second)
call("/v1/leave", second)
check("one refuses", call("/v1/accept", first)[1] == {"state": "refused"})

cat = {"token": secrets.token_hex(32), "avatar": "cat", "color": 2}
_, known = search("Known", player=cat)
_, second = search("Ryu")
_, ryu = call("/v1/wait", second)
_, seen = call("/v1/wait", known)
check("the avatar is shown", (ryu.get("avatar"), ryu.get("color")) == ("cat", 2) and "avatar" not in seen)
check("the token is not", cat["token"] not in json.dumps([ryu, seen]))
call("/v1/leave", known)
call("/v1/leave", second)
check("a wrong token", search("Known", player=cat | {"token": "x"})[0] == 400)
check("a wrong avatar", search("Known", player=cat | {"avatar": "../cat"})[0] == 400)
check("a player is removed", call("/v1/forget", {"token": cat["token"]}) == (200, {}))
check("somebody unknown too", call("/v1/forget", {"token": secrets.token_hex(32)}) == (200, {}))
check("not without a token", call("/v1/forget", {})[0] == 400)

_, alone = search("Alone")
start = time.time()
check("alone: still waiting", call("/v1/wait", alone)[1] == {"state": "waiting"})
check(f"the answer waited ({time.time() - start:.0f} s)", 15 < time.time() - start < 30)
call("/v1/leave", alone)
check("who leaves is forgotten", call("/v1/wait", alone)[1] == {"state": "unknown"})

check("wrong ticket", call("/v1/wait", {"ticket": "+" + "0" * 31})[0] == 400)
check("wrong text", call("/v1/search", raw=b"{")[0] == 400)
check("too long", call("/v1/search", raw=b" " * 2000)[0] == 400)
check("unknown page", call("/v2")[0] == 404)
many = [search("Many", game="kof98") for _ in range(5)]
check("too many from one address", [status for status, _ in many] == [200] * 4 + [429])
for _, ticket in many[:4]:
    call("/v1/leave", ticket)

if "--abuse" in sys.argv:
    verdicts = [call("/v1/players")[0] for _ in range(300)]
    check("a player in a hurry has to wait", 429 in verdicts)
    check("an abuse is refused", verdicts[-1] == 403)
    check("for everything", call("/v1/search", {})[0] == 403)
sys.exit(check.failed)
