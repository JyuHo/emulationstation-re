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
* **The key**: 20 letters made at random by ES on the first use, kept in `es_settings.cfg`. The friend code is made from it. There is no
  e-mail and no password: who has the key is the player.

The server knows a player from their first search with a profile, or their first score in a [challenge](challenges.md). It then shows their avatar to the opponent.

**PROFILE > MY KEY** shows the key, to write it down. **TYPE MY KEY** takes the one of another computer, **REPLACE MY KEY** is for a key that somebody else knows,
and **DELETE MY PROFILE** removes
the player from the server, then from the computer.

## The ranking

**VERSUS**, then the button Y: the best players of each game, and the place of the player. The rules are on [the web page](https://online.emulationstation-re.org/#rules).

While a match runs, ES tells the server what it sees in the memory of the game: a match that starts, a round that is won, a result
(`rust/es-utils/src/online_play/news.rs`). After the game, a message says what changed.

What it does not see: a changed ES can lie, but then the two players disagree and nothing counts. Two people who agree on a
result can cheat: this is why the same opponent counts less and less, and why a new player counts for little. A player who cuts only the connection to the relay looks
as present as the other one: the first of the two who closes the game loses.

## What the server keeps

| Table | One row for | Columns |
| --- | --- | --- |
| `players` | a player | friend code, sum of the token, name, avatar, colour, day of the last visit |
| `ratings` | a player and a game | rating, deviation, volatility, won, lost, drawn, day of the last match |
| `meetings` | two players who met today | both friend codes, day, how many matches |
| `scores` | a player and a challenge | the best score, how long it took, whether the game was finished, a number that says who was first |
| `retired` | a key that was replaced, for a year | old friend code, day |
| `disputes` | two players who did not say the same result, for 30 days | both friend codes, day |

Not kept: the e-mail, the real name, the IP address (only the salted sum of an address that is refused for 24 hours, as today),
the list of games, the time spent, each match by itself. A player who does not come for a year is removed.

### The token, and how to get it back

1. ES makes the key, and sends `token = SHA-256("es-online token " + key)`. The key itself never leaves the computer.
2. The server keeps `SHA-256(token)`: somebody who reads its database cannot play in the place of anybody. It makes the friend code
   from the token too, instead of believing what ES says: nobody can take the friend code of somebody else.
3. **On another computer, or after a new installation**, the player types their key, or copies it from the profile page: same key, same
   friend code, same rank. This is also how one player uses several computers.
4. **A stolen key**: with **REPLACE MY KEY**, ES makes a new one, and the server puts the ranking on it when it gets both tokens. The
   friend code changes, and the old key is worth nothing for a year. The thief could do the same first: nothing tells them apart.
5. **A lost key** cannot be found again: without an e-mail, nothing proves who asks. The page of the key says so.

Deleting the profile also removes the ratings and the scores. The opponents keep the result of their matches.

### Limits

A Durable Object of the free plan of Cloudflare holds 5 GB and accepts 100,000 written rows and 100,000 requests a day (read on 2026-12-24). A match
writes 3 rows. The requests come first: a player who waits makes about 5 in a minute.
