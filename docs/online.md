# ES-ONLINE

**MAIN MENU > ES-ONLINE** brings together everything that is played with other people, on full pages:

| Panel | What it does | See |
| --- | --- | --- |
| **VERSUS** | One against one: quick match, waiting in the background, a friend with a code | [versus.md](versus.md) |
| **CO-OP** | Two players on the same side: quick match, waiting in the background, code of a friend | [versus.md](versus.md#co-op) |
| **CHALLENGES** | One credit, the best score | [challenges.md](challenges.md) |
| **PROFILE** | The name, the avatar and the friend code | below |

The pages are drawn by `es-app/src/online/OnlineCanvas` for 1920 x 1080, then fitted to the screen. The avatars are ours (`resources/online`).

## The profile

* **The name**: 3 to 12 letters or digits. Several players can have the same one. It is what an opponent sees.
* **The friend code**, like `7K3-F9Q-MT4`: only one player has it. It has 9 letters, and the code of a match has 8.
* **The key**: 20 letters made at random by ES on the first use, kept in `es_settings.cfg`. The friend code is a sum of it. There is no
  e-mail and no password: who has the key is the player.

Today, the profile stays on the computer. The server only gets the name, while the player looks for an opponent.

## What the server will keep (plan)

The ranking needs a server that remembers. This is the least that it can keep:

| Table | One row for | Columns | About |
| --- | --- | --- | --- |
| `players` | a player | friend code, sum of the token, name, avatar, colour, day of the last visit, suspended until | 100 bytes |
| `ratings` | a player and a game | rating, deviation, volatility, won, lost, drawn, day of the last match | 60 bytes |
| `matches` | a match, for 30 days | game, both players, what each one said, day | 80 bytes |

Not kept: the e-mail, the real name, the IP address (only the salted sum of an address that is refused for 24 hours, as today),
the list of games, the time spent. The matches are only there to settle a disagreement and to give less for the same opponent on the same day:
they are removed after 30 days. A player who does not come for a year is removed.

### The token, and how to get it back

1. ES makes the key, and sends `token = SHA-256("es-online token " + key)`. The key itself never leaves the computer.
2. The server keeps `SHA-256(token)`: somebody who reads its database cannot play in the place of anybody.
3. **On another computer, or after a new installation**, the player types their key, or copies it from the profile page: same key, same
   friend code, same rank. This is also how one player uses several computers.
4. **A stolen key**: ES makes a new one, and the server puts the ranking on it when it gets both tokens. The friend code changes.
5. **A lost key** cannot be found again: without an e-mail, nothing proves who asks. The profile page must say so, and offer to write it down.

A button of the profile page removes the player from the server, with their ratings. Their opponents keep the result of their matches.

### Limits

A Durable Object of the free plan of Cloudflare holds 5 GB and accepts 100,000 written rows and 100,000 requests a day (read on 2026-12-24). A match
writes about 7 rows, with the ones of its removal: about 14,000 matches a day. The requests come first: a player who waits makes about 5 in a minute.
