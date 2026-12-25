# Matchmaking server

Puts two players of **VERSUS > QUICK MATCH** together. It gives both the same code, and the match then goes on as one between
friends: the server never sees it. It keeps the ranking of each game with what both players say of their match. See [docs/versus.md](../docs/versus.md).

* `rules/`: who plays whom, and who asks too much. Plain Rust, without the web nor the clock, so that the host can change.
* `rules/src/session.rs` judges the matches, and `rules/src/rating.rs` computes the ranking.
* `worker/`: the web side, for Cloudflare Workers. One Durable Object holds the queue in its memory.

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
| `POST /v1/news` | `ticket`, `results` (`"WLD"`, one letter for each match since the start; `A` for one that the game stopped), `stage` (`idle`, `started`, `rounds`), `left` | `state` (`open`, `over`, `unknown` when it is not for the ranking), `counted`, `rating`, `change`. Once `left`, after 20 seconds at most |
| `POST /v1/ranking` | `game`, and `token` for who has a profile | `players`: the 100 best ones; `you`: `rating`, `won`, `lost`, `drawn`, `missing` (matches before a place), `place` |

An error is `{"error": "…"}`: 400 for a wrong request, 429 for a player in a hurry, 403 for a refused address, 503 when it is full.

## The web page

`site/` shows the rankings outside ES, at the address of the server. It is plain HTML, CSS and JavaScript, without any tool, cookie or
file from another site. Cloudflare gives its files without asking the worker. The avatars and the font come from `resources/` when the server is
built. The page speaks the language
of the browser, or English. A new language is a file in `site/text/` and a line in `LANGUAGES`, in `site/page.js`. A new game goes in `GAMES`, in `site/page.js` and `worker/src/lib.rs`: `try.py` checks them.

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
  * A place after 10 matches.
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
