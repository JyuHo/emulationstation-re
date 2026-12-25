# Matchmaking server

Puts two players of **VERSUS > QUICK MATCH** together. It gives both the same code, and the match then goes on as one between
friends: the server never sees it. Only an emulator that has no relay of its own, as Flycast, sends its match
through [the one of the server](#the-relay). The server keeps the ranking of each game with what both players say of their match. See [docs/versus.md](../docs/versus.md).

* `rules/`: who plays whom, and who asks too much. Plain Rust, without the web nor the clock, so that the host can change.
* `rules/src/session.rs` judges the matches, and `rules/src/rating.rs` computes the ranking.
* `rules/src/budget.rs` says what the relay may cost in a day, and `rules/src/tunnel.rs` what a player may send there.
* `worker/`: the web side, for Cloudflare Workers. One Durable Object holds the queue in its memory, and there is one for each match
  that goes through the relay.

## Requests

| Request | Body | Answer |
| --- | --- | --- |
| `GET /v1/players` | | `{"sfiii3": 2}`: who waits, for each game |
| `GET /v1/board` | | what the web page shows, 30 seconds old at most: `games`, with the `count` of ranked players and the 100 best `players` of each one, and `waiting`, as `/v1/players` |
| `POST /v1/search` | `game`, `game_sum`, `core_sum`, `name`, `pings` (`{"madrid": 23}`), and `player` (`token`, `avatar`, `color`) for who has a profile | `{"ticket": "…"}` |
| `POST /v1/wait` | `ticket` | after 20 seconds at most: `{"state": "waiting"}`, `unknown`, or `matched` with `role`, `code`, `opponent`, `relay`, `ping`, and their `avatar` and `color` |
| `POST /v1/accept` | `ticket` | after 20 seconds at most: `waiting` for the other player, `ready`, `refused` or `unknown` |
| `POST /v1/leave` | `ticket` | `{}` |
| `POST /v1/forget` | `token` | `{}`: the player is removed, if there was one |
| `POST /v1/replace` | `token`, `new`: the token of the next key | `{}`: the player and their rankings are on the new key. Nothing changes when it was done already |
| `POST /v1/news` | `ticket`, `results` (`"WLD"`, one letter for each match since the start; `A` for one that the game stopped), `stage` (`idle`, `started`, `rounds`), `left` | `state` (`open`, `over`, `unknown` when it is not for the ranking), `counted`, `rating`, `change`. Once `left`, after 20 seconds at most |
| `POST /v1/ranking` | `game`, and `token` for who has a profile | `players`: the 100 best ones; `you`: `rating`, `won`, `lost`, `drawn`, `missing` (matches before a place), `place` |
| `GET /v1/relay?room=…&side=host` | a WebSocket. `room`: 32 hexadecimal digits, that only the two players know; `side`: `host` or `join`. The header `x-versus-token` gives the token of who has a profile | see [the relay](#the-relay), or 503 when the day is spent |

An error is `{"error": "…"}`: 400 for a wrong request, 429 for a player in a hurry, 403 for a refused address, 503 when it is full.

## The relay

RetroArch has its own relays. Flycast connects the two players directly, and each one would know the address of the other. So ES
sends its packets here, and the server gives them to the other player. It does not read them, and keeps nothing.

* **Text messages** come from the server: `both` when the two players are there, `alone` when the other one left.
* **Binary messages** go to the other player as they are, 8 KB at most. ES puts several packets in each one.
* **The server closes the room** with a number: 4000, the same player came back from elsewhere; 4001, the day is spent; 4002, a wrong
  message or too many; 4003, nobody came for 10 minutes.

The free plan of Cloudflare [counts 100,000 requests a day](https://developers.cloudflare.com/durable-objects/platform/pricing/), and
20 messages as one. Beyond, it refuses everything, the search of an opponent too. So the relay has a budget, in two parts:

| | New matches until | All matches until | One home, for a new match |
| --- | --- | --- | --- |
| Players with 3 ranked matches | 30,000 requests | 40,000 | 12,000 |
| Everybody else | 20,000 | 30,000 | 6,000 |

Who comes from nowhere, even from many addresses, cannot take the part of the players. With 30 messages a second from each one, an hour
of match is 10,800 requests: about 4 hours and a half a day, for everybody together. On the paid plan, only the numbers of `budget.rs` have to change.

## The web page

`site/` shows the rankings outside ES, at the address of the server. It is plain HTML, CSS and JavaScript, without any tool, cookie or
file from another site. Cloudflare gives its files without asking the worker. The avatars and the font come from `resources/` when the server is
built. The page speaks the language
of the browser, or English. A new language is a file in `site/text/` and a line in `LANGUAGES`, in `site/page.js`. A new game goes in `GAMES`, in `site/page.js` and `worker/src/lib.rs`, or in
`COOP` when nobody wins there: `try.py` checks them. `SOON`, in `site/page.js`, announces the games that ES cannot play online yet.

## Rules

* **Same files.** Both players have the same game and the same core, or the match would desynchronise.
* **Good connection.** The pings of both players to a relay are added, and the best relay is kept: 80 ms at most, 150 ms once
  both have waited for 15 seconds, never more.
* **Both accept.** The match starts when both players have accepted it, within 35 seconds. Who refuses leaves.
* **The ranking.** A quick match counts when both players have a profile and are not behind the same address.
  * Both ES must say the same result. Otherwise nothing counts, and who disagrees with 5 different players in 30 days is suspended
    until these disagreements are 30 days old.
  * Who leaves during a match loses it, once a round was won. ES sends its news every 20 seconds, and 60 seconds without any are
    the same as leaving. When both disappear, nothing counts.
  * Glicko-2, one match at a time. On one day, the first 3 matches against the same player count in full, the next 3 for a half, the
    next 4 for a quarter, then nothing.
  * A place after 10 matches. An opponent who does not have one yet counts for a quarter, or a half when both are new: one person can
    make many new players.
* **Too many requests.** More than 60 in a minute: wait. More than 240, or 20 wrong ones: the address is refused for 24 hours. ES
  makes about 5 in a minute, so several players can share one address. The refusal protects the queue, but Cloudflare still
  counts each refused request in the daily limit of the account.

## What it keeps

The pings, the addresses and the matches that are being played stay in memory: when the server stops, these matches do not count.
What is written:

* **The players who have a profile**: friend code, sum of the token, name, avatar, colour, day of the last visit. They are removed when
  they ask for it, or after a year without a visit. At most 10 new ones a day from one address, and 10,000 in all: beyond, the
  player can still play, but is not written. See [docs/online.md](../docs/online.md).
* **Their rankings**: for each game, the rating, how many matches were won, lost and drawn, and the day of the last one.
* **Who met whom today**, with how many matches, and **who disagreed with whom**, for 30 days. No match is written by itself.
* **What the relay used today**: two numbers, for everybody together.
* **The friend codes of the keys that were replaced**, for a year: nobody can use them again.
* **Who is refused**: a salted sum of the address, removed after 24 hours.

## Try it, publish it

It needs `rust-wasm` (the target `wasm32-unknown-unknown`), `cargo install worker-build` and Node.js.

```sh
cd server
cargo test                                        # the rules
npx wrangler dev --port 8787                      # on this computer only
python3 tests/try.py http://127.0.0.1:8787        # two players, and some wrong ones
npx wrangler deploy
```

`global.versus.server` in `es_settings.cfg` points ES to another server.
