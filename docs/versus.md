# Versus (draft)

Steps 0 to 2 are done: a player can play with a friend, without a server of our own, or find an opponent with a quick match. The rest is a plan. An online section only for arcade and fighting games: find an opponent, play a set, get a rank.

## What the player sees

**MAIN MENU > [ES-ONLINE](online.md) > VERSUS**

1. The games of the list that the player has, with the number of players waiting for each one.
2. The page of a game: **QUICK MATCH**, **RANKED MATCH**, **PLAY WITH A FRIEND** (a code to share), **WATCH**, ranking, last matches.
3. The match: ES starts the game on both sides, and the same settings are locked for both.
4. The end: who won, the new rank, **REMATCH**.

## Games

Each one has a definition, as for the [challenges](challenges.md). Only the games of this list are shown.

| Family | Examples | Emulator | Online | Work for ES |
| --- | --- | --- | --- | --- |
| 1. 2D arcade | Street Fighter II, Alpha and III, KOF, Garou, Samurai Shodown | RetroArch + FBNeo | Netplay of RetroArch, already in ES | Small: the first one |
| 2. NAOMI, Atomiswave | Capcom vs SNK 2, Marvel vs Capcom 2 | Flycast, alone | GGPO, through the server of ES | Done for two games, see [Flycast](#flycast) |
| 3. PlayStation 3 | Tekken 6, Tekken Tag Tournament 2 | RPCS3 | RPCN: the game finds the opponent itself | ES starts the game and shows a guide; ES cannot create the match or read the result |
| 4. PlayStation 1 | Tekken 3 | RetroArch | Its documentation advises against netplay for this console | None for now |

### Definition

They are in `resources/versus`, one for each game:

```json
{
  "format": 1,
  "id": "sfiii3",
  "name": "Street Fighter III: 3rd Strike",
  "genre": "fight",
  "system": "arcade",
  "core": "fbneo",
  "games": ["sfiii3"],
  "wins": [{"space": "ram", "address": "11380"}, {"space": "ram", "address": "11386"}],
  "target": 2,
  "humans": [{"space": "ram", "address": "156e1", "value": 1}, {"space": "ram", "address": "156e0", "value": 1}]
}
```

* `genre`: `fight`, `race` or `action`, as in a [challenge](challenges.md). The filters use it.
* `wins`: the numbers of rounds that the player on the left, then the one on the right, won in this match. In KOF, the members of
  the other team that are out. They are read as in a [challenge](challenges.md).
* `target`: how many of them end the match.
* `streak`: true for a game that counts the matches won in a row, as *Marvel vs. Capcom* does, and not the rounds. The winner is the
  one whose number goes up, and `target` is 1.
* `starts`: a condition or a list, true when a new match can start. For a game that never erases its wins and does not say when a
  match is left: *Super Mario Kart* counts the races won, so a match starts with a race, and `streak` counts from there.
* `humans`: true when a person plays on this side. A game against the computer does not count. The value must not be the one of an
  empty memory, or a match would start with the machine.
* `playing`: only when `humans` can stay true between two matches. True during a fight.
* `mask` in `wins`: for a game that only says who won. One win when the number has one of these bits; both players have one after
  a draw.
* `files`: what the archive of the game must have, with the CRC of each file, as the [lists of FBNeo](https://github.com/libretro/FBNeo/tree/master/dats)
  give them. `bios` is the archive of the machine, with the files that it must have; they can also be in the archive of the game.
  Both can be left out: then ES checks less. The names are only shown to the player; the CRC decides. What an archive has more
  does not matter here, but the search still only puts together two players with exactly the same files.

  ES checks this when the page of the games opens, and says what is missing or different. Only ZIP archives are checked. ES never
  downloads a game: each player uses their own copy.

The addresses are the ones of the files in `games`: another version of the game can have other ones, and other settings of the
machine (number of rounds) need another `target`.

To check a definition with a RetroArch that runs, with its network commands on:

```sh
cd rust && cargo run --example versus -- ../resources/versus/sfiii3.json 55355
```

### Co-op

A game where both players are on the same side has `"mode": "coop"`, and no `wins`, `target` nor `humans`: nobody wins, so ES does
not read the memory and shows no result. The search, the code and the locked settings are the same.

```json
{
  "format": 1,
  "id": "mslugx",
  "name": "Metal Slug X",
  "mode": "coop",
  "system": "arcade",
  "core": "fbneo",
  "games": ["mslugx"]
}
```

### Console games

The file of a console game can have any name, so ES knows it by its content. `cartridge` says which version both players need:

```json
{
  "system": "megadrive",
  "core": "genesis_plus_gx",
  "games": ["Streets of Rage"],
  "cartridge": {"name": "Streets of Rage (World).md", "size": 524288, "crc": "bff227c6"}
}
```

* `size` and `crc`: the ones of the game itself, not of its archive. The game can be in a ZIP archive or not: both can play together.
* `name`: only shown to the player who does not have the game.
* `games`: the titles, to find another version of the game and say that it is not the right one.

ES looks for it in all the systems of this console, `megadrive` or `genesis`.

### Flycast

A NAOMI game has `"emulator": "flycast"`. The addresses are the ones of its RAM, from 0.

```json
{
  "system": "naomi",
  "emulator": "flycast",
  "core": "flycast",
  "games": ["cvs2"],
  "files": {"317-5078-com.pic": "e7bb621d"},
  "disc": {"name": "gdl-0008.chd", "sum": "a45c7df4ca6692ff0d1a34f8269e17760fbd3a04"},
  "bios": {"name": "naomi", "files": {"epr-21577h.ic27": "fdf17452"}}
}
```

* `disc`: the CHD of a game on a GD-ROM, in the folder that has the name of the archive, and the SHA-1 of its header. It does not depend
  on the compression, and it is the one that MAME gives.
* `bios`: the first BIOS that Flycast takes for the USA. Another one is another machine, and the two games would not stay the same.

### Add a co-op game

A new game is only added once it was played with two RetroArch through netplay. The arcade games for three or four players are
played by two.

Tried on 2026-12-25, with 100 ms added to the connection, and never out of step: *Metal Slug 3*, *Final Fight*, *Teenage Mutant
Ninja Turtles*, *Turtles in Time*, *Streets of Rage* and *Streets of Rage 2* (USA).

### Add a game to VERSUS

Play a match in RetroArch with its network commands on, once with each winner, and keep the memory of the game about every second.
The numbers of rounds are the ones that follow both matches; whether a person plays is seen when the one who lost leaves. Then two
RetroArch must play through netplay: both have to find the right winner, of a first match and of the next one, since some games
only erase the last result when a new match starts.

Tried this way on 2026-12-26, with 60 ms added to the connection and a winner on each side: *Street Fighter Alpha 3*, *The King of
Fighters 2002*, *Marvel vs. Capcom* and *Ultimate Mortal Kombat 3*. The last one must be played one against one, not in its modes
for four or eight players.

*Super Mario Kart* (European version) is played in **2P GAME > MATCH RACE**, and the first to win two races wins the match. The one who
gives up a race loses it, and the one who lost chooses the next course. Played on 2026-12-26 between two ES, through a quick match and
a relay with a ping of 60 ms: two matches in a row with a winner on each side, then 45 seconds of driving that left both games equal.

## A match

```
player A ──ticket──▶ server ◀──ticket── player B
                       │ same game, same file, same core, close rank
          A hosts ◀────┴────▶ B joins, through the same server
              RetroArch or Flycast
player A ──result──▶ server ◀──result── player B     both agree: the match counts
```

* **Same everything.** The ticket has the MD5 of the game and of the core, and the version of RetroArch. The server only
  puts together identical ones: a difference desynchronises the game.
* **Result.** The definition says where the rounds or the wins of each player are in the memory. Each ES reads them as for
  a challenge and sends the result. The match only counts when both say the same.
* **Rollback.** For a moment, the memory can hold what RetroArch guessed: about 9 % of what the host read with 100 ms of ping.
  A win only counts when it stays the same for half a second.
* **Input delay.** RetroArch shows a guess, then corrects the last images when the buttons of the opponent arrive. Its guest
  runs behind by itself, so the host gets every correction. In a quick match, ES makes the buttons of both players wait for one
  frame for each 33 ms of ping, 4 at most (`netplay_input_latency_frames_min`; the host gives it to the guest). Measured
  with two RetroArch 1.22.2 and *3rd Strike* on one computer, as the usual and the largest number of images corrected for the host:

  | Ping | Without delay | With it |
  | --- | --- | --- |
  | 30 ms | 3, 3 | 1 frame: 1, 1 |
  | 60 ms | 5, 5 | 2 frames: 2, 3 |
  | 100 ms | 7, 7 | 3 frames: 1, 3 |
  | 150 ms | 10, 12 | 4 frames: 3, 5 |

  ES counts 30 ms more than the measure, for the time that the messages wait in it (see [below](#through-the-server)). With a
  friend's code, nobody has measured the ping: the setting of the player stays.
* **Leaving.** One result is missing: a loss for the player who left, after a few times. A cut at the start does not count.
* **Rank.** Computed by the server, for each game (Glicko-2).

## Play with a friend

* **The code**, like `7K3F-9QMT`. ES looks on the local network first, then on the server.
* **On the internet**, both ES meet on the server, as for a quick match: neither player learns the address of the other. See
  [below](#through-the-server).
* **On the same network**, the match goes straight from one computer to the other, without the server. The host shows the first half
  of the code there, inside the name of the player, with short sums of the game and of the core. The whole code is the password.
* **The password.** RetroArch only asks for it in its menu, which is locked. The one who joins goes through a small bridge of ES
  on the same computer (`versus_bridge.rs`), which answers in its place.

## Through the server

The netplay of RetroArch shows the address of the host in a public list, even with one of its relays. The one of Flycast, GGPO, needs an
open port and shows the address of each player to the other one. ES does neither: the match goes through its server.

```
game ──▶ ES ──WebSocket──▶ server ──WebSocket──▶ ES ──▶ game
  127.0.0.1             one room               127.0.0.1
```

* **The room.** Its number is a sum of the code (`versus_tunnel.rs`), so the server cannot find the code of a friend from it.
* **The agreement** (`online_play/agreement.rs`). The host says what the game is, with short sums of the game and of the core, or of Flycast. The
  other ES checks its own files, then says that it is ready, and both games start together.
* **What both games say.** ES puts what it receives in 30 ms in one message, because the server counts the messages. RetroArch speaks on a
  connection, where nothing can be lost (`versus_stream.rs`); Flycast sends packets, and asks for what is lost.
* **Nothing else is open.** RetroArch does not announce the match, does not ask the router to open a port, and does not use its relays.
* **The relays of RetroArch** are only used before a quick match, to measure how far both players are from each other. ES knows their
  addresses, and asks nothing to the lobby.
* **The limit.** The free server carries a limited number of matches each day, then says so. ES never goes back to the public list.
  The local network does not depend on it.

Measured on 2026-12-26 with *3rd Strike* and a server on the same computer: 33 messages and 1.5 KB a second from each player, and 22 to
32 ms of ping, that come from the wait of 30 ms. A whole match gave the same picture and the same result on both sides.

The versions of ES before this one look for a match of RetroArch in the public list. They cannot join a new one: the server does not
put them together, and a friend has to update.

ES needs a libcurl with WebSocket, as the ones of Debian 13 and Arch.

## A match with Flycast

* **The same machine.** The options that change the game are set for both, and each match starts with empty saves: the ones of the
  player are not touched. The size of the picture and the renderer stay free.
* **The memory.** Flycast does not answer to ES as RetroArch does. A small script (`flycast.lua`) writes the few numbers of the
  definition in a file each time they change, and shows the messages of ES.
* **The program.** Both players need the same file of Flycast, installed from the catalog of ES, as a Flatpak, or in `PATH`.

## What is used again

| Exists | New |
| --- | --- |
| Netplay of RetroArch: host and client | Client of the matchmaking, in Rust |
| Locked configuration of the challenges | The same one for two players, without the save files |
| Reading of the memory, referee, history | A referee for a set: rounds, winner, player who left |
| Definitions in JSON, server address, player name, key | `versus` definitions; accounts, since a rank needs an identity |

## Steps

0. **Prove it** (done, 2026-12-23): two RetroArch 1.22.2 with FBNeo played each other through netplay on one computer, with 100 ms
   of ping. On each side, a referee read the memory of its own game. In *Street Fighter III: 3rd Strike*, *Super Street Fighter II
   Turbo* and *The King of Fighters '98*, both found the same winner, the right one. Not tried yet: two computers, a relay, a bad
   network, a draw, and a player who leaves.
1. **Play with a friend** (done, 2026-12-24): the list of games, a code, the locked configuration. No rank. Two ES on one computer
   played a whole match of *3rd Strike* on the local network, then another one through the public lobby and a relay of RetroArch;
   both showed the right winner. Not tried yet: two computers, a direct connection through a router, a player who leaves.
2. **Server** (done, 2026-12-24): tickets, quick match, quality of the connection. VERSUS
   shows how many players wait for each game. A player can also wait in the background: ES asks them when there is an opponent, and
   the match starts when both accept.
3. **Ranked match**: each quick match between two players with a profile counts. See [the rules](https://online.emulationstation-re.org/#rules). Not done
   yet: comparing the state of the two games during the match, against a changed memory, and recording the inputs to settle a
   dispute.
4. **Flycast** (done, 2026-12-26), then the shortcuts to the PlayStation 3 games.

## To decide

* Ranked matches for everybody, or only with a wired connection and a low ping.
* The first games: three to five are enough, so that the players are not spread out.
