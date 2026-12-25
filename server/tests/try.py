"""Plays two players, and some wrong ones, against a server: try.py http://127.0.0.1:8787

With --abuse, also asks far too much, and this address is then refused for 24 hours: only for a server of your own."""

import base64
import json
import os
import pathlib
import re
import secrets
import socket
import ssl
import struct
import sys
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

SERVER = sys.argv[1].rstrip("/")
# Cloudflare writes the address of each player: only a server of tests believes another one
IS_LOCAL = "//127.0.0.1" in SERVER
HOME = f"203.0.113.{secrets.randbelow(250) + 1}"
homes = {}  # of the tickets


def call(path, body=None, raw=None, home=None):
    data = raw if raw is not None else json.dumps(body).encode() if body is not None else None
    request = urllib.request.Request(SERVER + path, data, {"User-Agent": "versus-try"})
    if IS_LOCAL:
        request.add_header("cf-connecting-ip", home or homes.get((body or {}).get("ticket"), HOME))
    try:
        with urllib.request.urlopen(request, timeout=40) as answer:
            return answer.status, json.load(answer)
    except urllib.error.HTTPError as error:
        return error.code, json.load(error)


def search(name, game="sfiii3", player=None, home=None, **pings):
    same = {"game_sum": "0" * 32, "core_sum": "1" * 32} | ({"player": player} if player else {})
    return call("/v1/search", {"game": game, "name": name, "pings": pings or {"madrid": 30}, **same}, home=home)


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


def meet(ken, ryu, pause=0):
    """Both players find each other, think for a while, and accept"""
    both = (("Ken", ken, "192.0.2." + HOME[10:]), ("Ryu", ryu, "198.51.100." + HOME[10:]))
    tickets = [search(name, player=player, home=home)[1] for name, player, home in both]
    homes.update({ticket["ticket"]: home for ticket, (*_, home) in zip(tickets, both, strict=True)})
    call("/v1/wait", tickets[1])
    call("/v1/wait", tickets[0])
    time.sleep(pause)
    answers = [None, None]

    def accept(i):
        answers[i] = call("/v1/accept", tickets[i])[1]

    threads = [threading.Thread(target=accept, args=(i,)) for i in range(2)]
    [thread.start() for thread in threads]
    [thread.join() for thread in threads]
    assert answers == [{"state": "ready"}] * 2, answers
    return [ticket["ticket"] for ticket in tickets]


def news(ticket, results, stage="idle", left=False):
    return call("/v1/news", {"ticket": ticket, "results": results, "stage": stage, "left": left})


def ranking(player=None, game="sfiii3"):
    return call("/v1/ranking", {"game": game} | ({"token": player["token"]} if player else {}))[1]


class Seat:
    """A place in the room of a match that goes through the server: a small WebSocket"""

    def __init__(self, room, side, home=None, upgrade=True, token=None):
        url = urllib.parse.urlsplit(SERVER)
        self.socket = socket.create_connection((url.hostname, url.port or 443), 10)
        if url.scheme == "https":
            self.socket = ssl.create_default_context().wrap_socket(self.socket, server_hostname=url.hostname)
        lines = [f"GET /v1/relay?room={room}&side={side} HTTP/1.1", f"Host: {url.netloc}", "User-Agent: versus-try"]
        if IS_LOCAL:
            lines.append(f"cf-connecting-ip: {home or HOME}")
        if token:
            lines.append(f"x-versus-token: {token}")
        if upgrade:
            key = base64.b64encode(os.urandom(16)).decode()
            lines += ["Connection: Upgrade", "Upgrade: websocket", "Sec-WebSocket-Version: 13"]
            lines.append(f"Sec-WebSocket-Key: {key}")
        self.socket.sendall("\r\n".join([*lines, "", ""]).encode())
        self.file = self.socket.makefile("rb")
        self.status = int(self.file.readline().split()[1])
        while self.file.readline().strip():
            pass

    def send(self, data, kind=2):
        size = bytes([0x80 | len(data)]) if len(data) < 126 else b"\xfe" + struct.pack(">H", len(data))
        self.socket.sendall(bytes([0x80 | kind]) + size + bytes(4) + data)

    def read(self):
        """The text, the bytes, or the number that says why the server closed the room"""
        try:
            kind, size = self.file.read(2)
            if size == 126:
                size = struct.unpack(">H", self.file.read(2))[0]
            data = self.file.read(size)
        except (OSError, ValueError):
            return None
        if kind & 15 == 8:
            return struct.unpack(">H", data[:2])[0]
        return data.decode() if kind & 15 == 1 else data


ken, ryu = ({"token": secrets.token_hex(32), "avatar": name, "color": 1} for name in ("ninja", "boxer"))
# the host forgets everything after 10 seconds without work, unless the server prevents it
a, b = meet(ken, ryu, pause=13)
check("a match is not forgotten while the players think", True)
status, standing = news(a, "", "started")
if standing["state"] == "unknown":
    # one address for both players: it must not count
    check("two players of one home are not ranked", ranking(ken).get("you") is None)
else:
    check("the match is followed", standing["state"] == "open" and standing["counted"] == 0)
    time.sleep(13)
    check("one player is not enough", news(a, "W")[1]["counted"] == 0)
    _, standing = news(b, "L")
    check(
        "both agree: it counts, for a half between new players",
        standing["counted"] == 1 and -100 < standing["change"] < -60,
    )
    check("the winner knows it too", news(a, "W")[1]["change"] > 60)
    check("nobody changes the past", news(a, "L")[0] == 400)
    check("the next match", news(a, "WW", "started") and news(b, "LL", "rounds")[1]["counted"] == 2)
    news(a, "WW", "rounds")
    news(b, "LL", "rounds", left=False)
    thread = threading.Thread(target=lambda: answers.update(left=news(b, "LL", "rounds", left=True)[1]))
    thread.start()
    time.sleep(1.5)
    _, standing = news(a, "WW", "rounds", left=True)
    thread.join()
    check(
        "who leaves loses", standing["state"] == "over" and standing["counted"] == 3 and answers["left"]["counted"] == 3
    )
    you = ranking(ken)["you"]
    check("the ranking knows them", (you["won"], you["lost"], you["missing"]) == (3, 0, 7) and "place" not in you)
    check("ten matches are needed", ranking()["players"] == [])
    a, b = meet(ken, ryu)
    news(a, "W")
    check(
        "they disagree: it does not count",
        news(b, "W")[1] == {"state": "over", "counted": 0, "rating": 0.0, "change": 0.0},
    )
    a, b = meet(ken, ryu)
    news(a, "L" * 6)
    news(b, "W" * 6)
    a, b = meet(ken, ryu)
    news(a, "W" * 3)
    _, standing = news(b, "L" * 3)
    check("the same opponent counts less, then nothing", standing["counted"] == 1)
    board = ranking(ryu)
    check("a place after ten matches", board["you"].get("place") in (1, 2) and len(board["players"]) == 2)
    shown = json.dumps(ranking())
    check("no token, no friend code", ken["token"] not in shown and "code" not in shown and "you" not in shown)
    # a stolen key
    sam, rose = ({"token": secrets.token_hex(32), "avatar": name, "color": 1} for name in ("robot", "wolf"))
    a, b = meet(sam, rose)
    news(a, "W")
    news(b, "L")
    new = sam | {"token": secrets.token_hex(32)}
    before = ranking(sam)["you"]
    a, b = meet(sam, rose)
    change = {"token": sam["token"], "new": new["token"]}
    check("a key is replaced", call("/v1/replace", change) == (200, {}))
    check("the ranking follows it", ranking(new).get("you") == before and "you" not in ranking(sam))
    check("asking twice changes nothing", call("/v1/replace", change)[0] == 200 and ranking(new)["you"] == before)
    news(a, "L")
    check("a match that is being played still counts", news(b, "W")[0] == 200)
    check("for the new key", ranking(new)["you"]["lost"] == before["lost"] + 1)
    a, b = meet(sam, rose)
    news(a, "W")
    check("the old one is worth nothing", news(b, "L")[1]["state"] == "unknown" and "you" not in ranking(sam))
    check("not without both", call("/v1/replace", {"token": new["token"]})[0] == 400)
    room = secrets.token_hex(16)
    seats = Seat(room, "host", token=new["token"]), Seat(room, "join", token="x")
    check("the relay reads the token", [seat.status for seat in seats] == [101, 400])
    for player in (new, rose):
        call("/v1/forget", {"token": player["token"]})
for player in (ken, ryu):
    call("/v1/forget", {"token": player["token"]})
check("the ranking forgets them", "you" not in ranking(ken))

# the web page
status, board = call("/v1/board")
here = pathlib.Path(__file__).parent
games = [json.loads(file.read_text()) for file in (here / "../../resources/versus").glob("*.json")]
fights = {game["id"] for game in games if game.get("mode") != "coop"}
teams = {game["id"] for game in games} - fights
check("the web page has every game", status == 200 and set(board["games"]) == fights)
check("it only gives what it shows", '"code"' not in json.dumps(board) and set(board) == {"games", "waiting"})
page = (here / "../site/page.js").read_text()
check("the page knows every game", set(re.findall(r"(\w+): '", page.split("GAMES = ")[1].split("}")[0])) == fights)
check("and those for a team", set(re.findall(r"(\w+): '", page.split("COOP = ")[1].split("}")[0])) == teams)
avatars = re.search(r"FILES = \{(.*?)\}", (here / "../../es-app/src/online/OnlineAvatar.cpp").read_text())[1]
check("and every avatar", re.findall(r"\w+", page.split("AVATARS = [")[1].split("]")[0]) == re.findall(r"\w+", avatars))

languages = {file.stem: json.loads(file.read_text()) for file in (here / "../site/text").glob("*.json")}
listed = set(re.findall(r"(\w+): '", page.split("LANGUAGES = ")[1].split("}")[0]))
check("the page knows every language", listed == set(languages) and "en" in listed)
check("with the same texts", all(list(texts) == list(languages["en"]) for texts in languages.values()))
used = set(re.findall(r'data-text="(\w+)"', (here / "../site/index.html").read_text())) | set(
    re.findall(r"texts\.(\w+)", page)
)
check("and none is missing", used <= set(languages["en"]))
check("a wrong ranking", call("/v1/ranking", {"game": "../x"})[0] == 400)
check("wrong news", news("0" * 32, "WX")[0] == 400)


room = secrets.token_hex(16)
host = Seat(room, "host")
join = Seat(room, "join", home="192.0.2.1")
check("a room for two", (host.status, join.status, host.read(), join.read()) == (101, 101, "both", "both"))
host.send(b"\0from the host")
join.send(b"\1" * 300)
check("the packets pass", (join.read(), host.read()) == (b"\0from the host", b"\1" * 300))
start = time.time()
for _ in range(50):
    host.send(b"ping")
    join.read()
    join.send(b"pong")
    host.read()
print(f"      {(time.time() - start) * 20:.0f} ms to the other player and back")
again = Seat(room, "join", home="192.0.2.1")
check("a player comes back", (again.read(), host.read(), join.read()) == ("both", "both", 4000))
again.send(b"back")
check("and goes on", host.read() == b"back")
again.send(b"", kind=8)
check("the other one knows who left", host.read() == "alone")
host.send(b"text", kind=1)
check("only packets", host.read() == 4002)
host = Seat(secrets.token_hex(16), "host")
for _ in range(260):
    host.send(b"x")
check("not too many", host.read() == 4002)
check("a wrong room", (Seat("x", "host").status, Seat(room, "third").status) == (400, 400))
check("not without a WebSocket", Seat(room, "host", upgrade=False).status == 426)
check("nobody pays from outside", call("/inside/pay", [])[0] == 404)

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
many = [search("Many", game="kof98", home="198.18.0.1") for _ in range(5)]
check("too many from one address", [status for status, _ in many] == [200] * 4 + [429])
for _, ticket in many[:4]:
    call("/v1/leave", ticket)

if "--abuse" in sys.argv:
    verdicts = [call("/v1/players")[0] for _ in range(300)]
    check("a player in a hurry has to wait", 429 in verdicts)
    check("an abuse is refused", verdicts[-1] == 403)
    check("for everything", call("/v1/search", {})[0] == 403)
sys.exit(check.failed)
