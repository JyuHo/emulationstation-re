#!/usr/bin/env python3
"""Makes a small Game Boy game and its challenge, to try the CHALLENGES menu without any other game.

    make_demo.py <folder of the gb games> <folder of the challenges>

Press START, then A as often as possible for 30 seconds. The game is made from scratch, by this file.
"""

import datetime
import hashlib
import json
import pathlib
import sys

NAME = "ES-RE Tap Challenge"
SCORE, SECONDS, FRAMES, STATE, PAD = 0xC0A0, 0xC0A3, 0xC0A4, 0xC0A5, 0xC0A6
TITLE, PLAYING, OVER = 0, 1, 2

GLYPHS = {
    "0": "0E1113151911 0E",
    "1": "040C04040404 0E",
    "2": "0E1101020408 1F",
    "3": "1F0204020111 0E",
    "4": "02060A121F02 02",
    "5": "1F101E010111 0E",
    "6": "0608101E1111 0E",
    "7": "1F0102040808 08",
    "8": "0E11110E1111 0E",
    "9": "0E11110F0102 0C",
    "A": "0E11111F1111 11",
    "C": "0E1110101011 0E",
    "E": "1F10101E1010 1F",
    "I": "0E0404040404 0E",
    "M": "111B15151111 11",
    "O": "0E1111111111 0E",
    "P": "1E11111E1010 10",
    "R": "1E11111E1412 11",
    "S": "0F10100E0101 1E",
    "T": "1F0404040404 04",
    "V": "1111111111 0A04",
    " ": "00000000000000",
}
TILES = {letter: number for number, letter in enumerate(GLYPHS)}  # the digits are tiles 0 to 9


class Code:
    """A few bytes at a time, with the addresses of the labels filled in at the end"""

    def __init__(self, origin):
        self.origin, self.bytes, self.labels, self.jumps = origin, bytearray(), {}, []

    def add(self, *values):
        self.bytes += bytes(values)

    def word(self, opcode, value):
        self.add(opcode, value & 255, value >> 8)

    def label(self, name):
        self.labels[name] = self.origin + len(self.bytes)

    def jump(self, opcode, name):
        """An absolute jump or a call"""
        self.jumps.append((len(self.bytes) + 1, name))
        self.add(opcode, 0, 0)

    def load(self, address):
        self.word(0xFA, address)

    def store(self, address):
        self.word(0xEA, address)

    def put(self, address, value):
        self.add(0x3E, value)
        self.store(address)

    def finish(self):
        for place, name in self.jumps:
            self.bytes[place : place + 2] = self.labels[name].to_bytes(2, "little")
        return bytes(self.bytes)


JP, JP_NZ, JP_Z, JP_C, CALL, RET = 0xC3, 0xC2, 0xCA, 0xDA, 0xCD, 0xC9


def program():
    code = Code(0x150)
    code.add(0xF3)  # di
    code.word(0x31, 0xFFFE)  # ld sp
    code.label("wait_off")
    code.add(0xF0, 0x44, 0xFE, 144)
    code.jump(JP_C, "wait_off")
    code.add(0xAF, 0xE0, 0x40)  # screen off
    code.word(0x21, 0xC000)  # clear the work memory
    code.label("clear")
    code.add(0xAF, 0x22, 0x7C, 0xFE, 0xC2)
    code.jump(JP_NZ, "clear")
    code.word(0x21, 0x9800)  # blank map
    code.label("blank")
    code.add(0x3E, TILES[" "], 0x22, 0x7C, 0xFE, 0x9C)
    code.jump(JP_NZ, "blank")
    code.jump(0x11, "tiles")  # ld de, tiles
    code.word(0x21, 0x8000)
    code.add(0x06, len(GLYPHS) * 8)
    code.label("copy")
    code.add(0x1A, 0x22, 0x22, 0x13, 0x05)
    code.jump(JP_NZ, "copy")
    for text, row, column in (("SCORE", 4, 3), ("TIME", 6, 3), ("PRESS START", 10, 4)):
        for place, letter in enumerate(text):
            code.put(0x9800 + row * 32 + column + place, TILES[letter])
    code.add(0x3E, 0xE4, 0xE0, 0x47, 0x3E, 0x91, 0xE0, 0x40)  # palette, screen on

    code.label("frame")
    code.add(0xF0, 0x44, 0xFE, 144)
    code.jump(JP_NZ, "frame")
    code.jump(CALL, "draw")
    code.jump(CALL, "pad")  # b: the buttons that were just pressed
    code.load(STATE)
    code.add(0xFE, PLAYING)
    code.jump(JP_Z, "play")
    code.add(0xCB, 0x58)  # bit 3, b: START
    code.jump(JP_Z, "end")
    code.load(STATE)
    code.add(0xFE, OVER)
    code.jump(JP_Z, "title")
    code.add(0xAF)
    for offset in range(3):
        code.store(SCORE + offset)
    code.put(SECONDS, 0x30)
    code.put(FRAMES, 60)
    code.put(STATE, PLAYING)
    code.jump(JP, "end")
    code.label("title")
    code.put(STATE, TITLE)
    code.jump(JP, "end")

    code.label("play")
    code.add(0xCB, 0x40)  # bit 0, b: A gives 10 points
    code.jump(JP_Z, "clock")
    code.word(0x21, SCORE)
    code.add(0x7E, 0xC6, 0x10, 0x27, 0x22)
    code.add(0x7E, 0xCE, 0x00, 0x27, 0x22)
    code.add(0x7E, 0xCE, 0x00, 0x27, 0x77)
    code.label("clock")
    code.word(0x21, FRAMES)
    code.add(0x35)
    code.jump(JP_NZ, "end")
    code.add(0x36, 60)
    code.load(SECONDS)
    code.add(0xD6, 0x01, 0x27)
    code.store(SECONDS)
    code.jump(JP_NZ, "end")
    code.put(STATE, OVER)
    code.label("end")
    code.add(0xF0, 0x44, 0xFE, 144)
    code.jump(JP_Z, "end")
    code.jump(JP, "frame")

    code.label("draw")
    code.word(0x21, 0x9800 + 4 * 32 + 10)
    for address in (SCORE + 2, SCORE + 1, SCORE):
        code.load(address)
        code.jump(CALL, "two_digits")
    code.word(0x21, 0x9800 + 6 * 32 + 10)
    code.load(SECONDS)
    code.label("two_digits")
    code.add(0x4F, 0xCB, 0x37, 0xE6, 0x0F, 0x22, 0x79, 0xE6, 0x0F, 0x22, RET)

    code.label("pad")
    code.add(0x3E, 0x10, 0xE0, 0x00, 0xF0, 0x00, 0xF0, 0x00, 0xF0, 0x00)
    code.add(0x2F, 0xE6, 0x0F, 0x4F)  # c: what is held
    code.load(PAD)
    code.add(0x2F, 0xA1, 0x47, 0x79)  # b: held now, and not before
    code.store(PAD)
    code.add(RET)

    code.label("tiles")
    for glyph in GLYPHS.values():
        code.add(*(line << 2 for line in bytes.fromhex(glyph)), 0)
    return code.finish()


def cartridge():
    rom = bytearray(0x8000)
    rom[0x100:0x104] = bytes([0x00, JP, 0x50, 0x01])
    rom[0x134:0x13F] = b"ES-RE TAP\0\0"
    code = program()
    rom[0x150 : 0x150 + len(code)] = code
    rom[0x14D] = -sum(value + 1 for value in rom[0x134:0x14D]) & 255
    rom[0x14E:0x150] = (sum(rom) & 0xFFFF).to_bytes(2, "big")
    return bytes(rom)


def challenge(rom, today):
    return {
        "format": 1,
        "id": "es-re-tap",
        "name": "30 seconds of A",
        "description": "Press START, then A as fast as you can for 30 seconds.",
        "system": "gb",
        "core": "gambatte",
        "games": [NAME],
        "md5": [hashlib.md5(rom).hexdigest()],
        "start": today.isoformat(),
        "end": (today + datetime.timedelta(days=14)).isoformat(),
        "score": {"address": f"{SCORE:x}", "length": 3, "format": "bcd", "endian": "little"},
        "playing": {"address": f"{STATE:x}", "value": PLAYING},
    }


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    games, challenges = map(pathlib.Path, sys.argv[1:])
    rom = cartridge()
    for folder in (games, challenges):
        folder.mkdir(parents=True, exist_ok=True)
    (games / f"{NAME}.gb").write_bytes(rom)
    text = json.dumps(challenge(rom, datetime.date.today()), indent=2)
    (challenges / "es-re-tap.json").write_text(text + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
