# Matchmaking server

Puts two players of **VERSUS > QUICK MATCH** together. It gives both the same code, and the match then goes on as one between
friends: the server never sees it. See [docs/versus.md](../docs/versus.md).

* `rules/`: who plays whom, and who asks too much. Plain Rust, without the web nor the clock, so that the host can change.
* `worker/`: the web side, for Cloudflare Workers. One Durable Object holds the queue in its memory.

## Requests

| Request | Body | Answer |
| --- | --- | --- |
| `GET /v1/players` | | `{"sfiii3": 2}`: who waits, for each game |
| `POST /v1/search` | `game`, `game_sum`, `core_sum`, `name`, `pings` (`{"madrid": 23}`), and `player` (`token`, `avatar`, `color`) for who has a profile | `{"ticket": "…"}` |
| `POST /v1/wait` | `ticket` | after 20 seconds at most: `{"state": "waiting"}`, `unknown`, or `matched` with `role`, `code`, `opponent`, `relay`, `ping`, and their `avatar` and `color` |
| `POST /v1/accept` | `ticket` | after 20 seconds at most: `waiting` for the other player, `ready`, `refused` or `unknown` |
| `POST /v1/leave` | `ticket` | `{}` |
| `POST /v1/forget` | `token` | `{}`: the player is removed, if there was one |

An error is `{"error": "…"}`: 400 for a wrong request, 429 for a player in a hurry, 403 for a refused address, 503 when it is full.

## Rules

* **Same files.** Both players have the same game and the same core, or the match would desynchronise.
* **Good connection.** The pings of both players to a relay are added, and the best relay is kept: 80 ms at most, 150 ms once
  both have waited for 15 seconds, never more.
* **Both accept.** The match starts when both players have accepted it, within 35 seconds. Who refuses leaves.
* **Too many requests.** More than 60 in a minute: wait. More than 240, or 20 wrong ones: the address is refused for 24 hours. ES
  makes about 5 in a minute, so several players can share one address. The refusal protects the queue, but Cloudflare still
  counts each refused request in the daily limit of the account.

## What it keeps

The pings and the addresses stay in memory while a player waits. Two things are written:

* **The players who have a profile**: friend code, sum of the token, name, avatar, colour, day of the last visit. They are removed when
  they ask for it, or after a year without a visit. At most 10 new ones a day from one address, and 10,000 in all: beyond, the
  player can still play, but is not written. See [docs/online.md](../docs/online.md).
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
