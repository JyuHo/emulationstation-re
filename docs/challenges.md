# Challenges

**MAIN MENU > [ES-ONLINE](online.md) > CHALLENGES** lists games to play for the best score. ES starts the game, reads the score in its
memory while you play, tells you your rank, and keeps your runs.

* One run is one credit. A continue ends what counts; starting a new game starts a new run.
* RetroArch is locked during a challenge: no save state, rewind, fast forward, slow motion, cheat, run-ahead, netplay
  or menu. The options of the core are the same for everybody. RetroAchievements are off.
* The challenge has its own save files, in `saves/challenges`. Your settings and your saves do not change.
* A run with a continue or the wrong settings stays in your history, but it does not count.

This only stops what happens by mistake. A player who changes ES or RetroArch can send any score: a server that
wants more must check the runs by itself.

ES reads the memory through the network commands of RetroArch, on a port chosen for each game. RetroArch cannot limit them to
this computer: during a challenge, someone on your local network could send commands to the game.

## Add a challenge

Put a `.json` file in the `challenges` folder of the data of ES. The menu shows the path when there is no challenge.

```json
{
  "format": 1,
  "id": "es-re-tap",
  "name": "30 seconds of A",
  "description": "Press START, then A as fast as you can for 30 seconds.",
  "system": "gb",
  "core": "gambatte",
  "games": ["ES-RE Tap Challenge"],
  "md5": ["0123456789abcdef0123456789abcdef"],
  "start": "2026-12-23",
  "end": "2027-01-06",
  "score": { "address": "c0a0", "length": 3, "format": "bcd", "endian": "little" },
  "playing": { "address": "c0a5", "value": 1 }
}
```

`tools/challenges/make_demo.py <gb games folder> <challenges folder>` makes this challenge and its game, to try the menu.

| Field | |
| --- | --- |
| `format` | `1` |
| `id` | Letters, digits, `-` and `_`. Your runs are kept under this name |
| `name`, `description` | What the menu shows |
| `system` | The name of the system in ES |
| `core` | The libretro core. The addresses are only right with it |
| `games` | The names of the files, without extension. The first one found is played |
| `md5` | Optional: the only versions of the game that can be played |
| `start`, `end` | Optional: the first and the last day, in UTC |
| `options` | Optional: options of the core, as `"gambatte_gb_bootloader": "disabled"` |
| `score` | Where the score is |
| `playing` | True only while someone plays, not in the demo |
| `finished` | Optional: true when the game is finished |
| `continued` | Optional: true after a continue, for a game that keeps the score |
| `requires` | Optional: a list of conditions with a `message`, checked 2 seconds after the start, as the difficulty |
| `gapSeconds` | Optional, 1 to 60, 1 by default: how long `playing` can be false in a run, for a game that clears it at each death |

A place in the memory has:

| Field | |
| --- | --- |
| `address` | In hexadecimal, as the core describes it to RetroArch: for most consoles, the address on the console |
| `space` | `map` (default), or `ram` for the arcade cores as FBNeo, that only give their main memory: its first byte is `0` |
| `length` | Bytes, 1 to 8, 1 by default |
| `format` | `integer` (default), `bcd` (two digits in a byte) or `digits` (one digit in a byte) |
| `endian` | `big` (default) or `little` |
| `swapped` | `true` when the two bytes of each word are exchanged |
| `multiplier` | For a game that does not store the zeros at the end of the score |

A condition also has `value`, or `values` for a list.

To find an address, start the game in RetroArch with `network_cmd_enable = "true"` and ask on UDP port 55355:
`READ_CORE_MEMORY c0a0 3`, or `READ_CORE_RAM 0 3` for the `ram` space. An answer with `-1` means that the core does not give this memory: such a game cannot be
used. Without `playing`, `continued` or `requires` that suit the game, runs may be refused or counted wrongly:
play the challenge once, with a continue, before giving it to others.

A continue is seen when the score loses more than half of its value during a run.

## Use a server

**MAIN MENU > ACCOUNTS & SERVICES > CHALLENGES** has the address, the name of the player and the access key. Without an
address, ES asks nothing to anybody. ES then uses:

| Request | Answer |
| --- | --- |
| `GET <address>/challenges` | `{"challenges": [ … ]}`, with the definitions above |
| `GET <address>/challenges/<id>/scores` | `{"scores": [{"player": "Ana", "score": 1200, "finished": false}]}` |
| `POST <address>/challenges/<id>/scores` | Any 2xx status once the run is kept |

ES sends one run in JSON: `key`, `player`, `score`, `seconds`, `finished` and `time` (seconds since 1970). `key` is the
name of the run: a server that already has it must answer 2xx and count it once. The access key is sent as
`Authorization: Bearer <key>`. Certificates of `https` addresses are checked.

Only your best run is sent, when the page of the challenge opens and after a game. When the server does not answer, ES keeps
the run and tries again the next time; the last list of challenges stays usable.
