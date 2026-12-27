#!/usr/bin/env python3
"""Compares what two builds of EmulationStation show, pixel by pixel, without a screen.

    screens.py take <emulationstation> <folder> [--theme <folder of a theme>]
    screens.py compare <folder> <folder>

"take" starts ES with a made-up library, plays the scripts below and writes the pictures. Take those of the code
before a change, then those after it, on the same computer: another graphics card does not draw the same pixels.
"""

import argparse
import concurrent.futures
import itertools
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
from xml.sax.saxutils import escape

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
SYSTEMS = {"snes": "Super Nintendo", "nes": "Nintendo Entertainment System", "gb": "Game Boy"}
TITLES = [
    "Aladdin",
    "Bomberman & friends",
    "Castlevania",
    "Zelda : l'été à Hyrule",
    "ドラゴンクエスト",
    "A very long title that does not fit in the list and has to scroll or to be cut somewhere",
]
TITLES += [f"Game {number:02}" for number in range(1, 31)]
STYLES = ["basic", "detailed", "video", "grid", "gamecarousel"]
# The buttons of the pad, on the keyboard. "b" accepts and "a" goes back
KEYS = {
    "b": "B",
    "a": "A",
    "x": "X",
    "y": "Y",
    "start": "S",
    "select": "E",
    "pagedown": "N",
    "pageup": "P",
    "up": "Up",
    "down": "Down",
    "left": "Left",
    "right": "Right",
}
ARROWS = {"Right": 1073741903, "Left": 1073741904, "Down": 1073741905, "Up": 1073741906}


def press(*keys, wait=45):
    return "".join(f"key {KEYS[key]};wait {wait};" for key in keys)


def shot(name):
    return f"shot {name};"


START = "wait 240;"
QUIT = "quit;wait 600"


def lists(style):
    """A list of games, moving in it, then its options"""
    return (
        START
        + press("b", wait=150)
        + shot(f"{style}-1-top")
        + press("down", "down", "down")
        + shot(f"{style}-2-down")
        + press("pagedown", wait=60)
        + shot(f"{style}-3-page")
        + press("up", "right")
        + shot(f"{style}-4-moved")
        + press("select", wait=60)
        + shot(f"{style}-5-options")
        + press("a", "a", wait=90)
        + shot(f"{style}-6-back")
        + QUIT
    )


def menus():
    """The first page of each entry of the main menu"""
    script = (
        START
        + shot("systems-1")
        + press("right", wait=90)
        + shot("systems-2")
        + press("right", wait=90)
        + shot("systems-3")
    )
    script += press("start", wait=60) + shot("menu-00")
    for entry in range(1, 9):
        script += press("down", wait=20) + press("b", wait=60) + shot(f"menu-{entry:02}")
        script += press("down", "down", "down", wait=15) + shot(f"menu-{entry:02}-moved") + press("a", wait=40)
    return script + QUIT


def scenarios():
    result = {style: (style, lists(style)) for style in STYLES}
    result["menus"] = ("automatic", menus())
    result["demo"] = ("automatic", "")  # ES takes these pictures itself: outlines, shadows, gradients, blur...
    return result


def write_home(home, theme, style):
    config, data = home / ".config/emulationstation", home / ".local/share/emulationstation"
    config.mkdir(parents=True)
    (data / "themes").mkdir(parents=True)
    (data / "themes" / theme.name).symlink_to(theme)

    systems = ""
    pictures = [ROOT / "resources/logo.png", ROOT / "resources/button.png", ROOT / "resources/frame.png"]
    for number, (name, title) in enumerate(SYSTEMS.items()):
        folder = home / "roms" / name
        (folder / "images").mkdir(parents=True)
        games = ""
        for index, game in enumerate(TITLES[number:]):
            (folder / f"game{index}.zip").touch()
            picture = pictures[index % len(pictures)]
            shutil.copy(picture, folder / f"images/{index}.png")
            image = f"<image>./images/{index}.png</image>" if index % 4 != 3 else ""
            games += (
                f"<game><path>./game{index}.zip</path><name>{escape(game)}</name>{image}<desc>{'Some text about the game. ' * (index % 9)}</desc>"
                f"<rating>{index % 11 / 10}</rating><releasedate>19{80 + index % 20}0{1 + index % 9}15T000000</releasedate>"
                f"<developer>Studio {index % 5}</developer><publisher>Publisher</publisher><genre>Action</genre><players>{1 + index % 4}</players>"
                f"{'<favorite>true</favorite>' if index % 7 == 1 else ''}<playcount>{index % 3}</playcount></game>\n"
            )
        (folder / "gamelist.xml").write_text(f'<?xml version="1.0"?>\n<gameList>\n{games}</gameList>\n')
        systems += (
            f"<system><name>{name}</name><fullname>{title}</fullname><path>{folder}</path><extension>.zip</extension>"
            f"<command>true</command><platform>{name}</platform><theme>{name}</theme></system>\n"
        )
    (config / "es_systems.cfg").write_text(f'<?xml version="1.0"?>\n<systemList>\n{systems}</systemList>\n')

    keys = "".join(
        f'<input name="{button}" type="key" id="{ARROWS.get(key) or ord(key.lower())}" value="1" />\n'
        for button, key in KEYS.items()
    )
    (config / "es_input.cfg").write_text(
        f'<?xml version="1.0"?>\n<inputList>\n<inputConfig type="keyboard" deviceName="Keyboard" deviceGUID="-1">\n{keys}</inputConfig>\n</inputList>\n'
    )

    settings = {
        "bool": {
            "RenderOnDemand": "false",
            "CheckUpdatesAtStartup": "false",
            "VSync": "false",
            "SplashScreen": "false",
            "EnableSounds": "false",
            "audio.bgmusic": "false",
            "ShowBattery": "false",
            "ShowNetworkIndicator": "false",
        },
        "int": {"ScreenSaverTime": "0"},
        "string": {"ThemeSet": theme.name, "GamelistViewStyle": style, "StartupSystem": "snes", "Language": "en_US"},
    }
    lines = "".join(
        f'<{kind} name="{name}" value="{value}" />\n'
        for kind, values in settings.items()
        for name, value in values.items()
    )
    (config / "es_settings.cfg").write_text(f'<?xml version="1.0"?>\n<config>\n{lines}</config>\n')


def build(folder, source, *options):
    target = folder / source.replace(".c", ".so" if "-shared" in options else "")
    flags = subprocess.run(
        ["pkg-config", "--cflags", "--libs", "sdl3", "sdl3-image"], check=True, capture_output=True, text=True
    ).stdout.split()
    subprocess.run(["cc", "-O2", "-Wall", *options, str(HERE / source), "-o", str(target), *flags], check=True)
    return target


def take(program, out, theme):
    out.mkdir(parents=True, exist_ok=True)
    # Always the same path: ES shows some of them
    with tempfile.TemporaryDirectory(prefix="es-screens-") as temporary:
        temporary = pathlib.Path(temporary)
        library = build(temporary, "drive.c", "-shared", "-fPIC", "-ldl")

        def run(item):
            name, (style, script) = item
            home = temporary / name
            write_home(home, theme, style)
            environment = {
                "PATH": os.environ["PATH"],
                "HOME": str(home),
                "XDG_CONFIG_HOME": str(home / ".config"),
                "XDG_DATA_HOME": str(home / ".local/share"),
                "XDG_CACHE_HOME": str(home / ".cache"),
                "XDG_STATE_HOME": str(home / ".local/state"),
                "LANG": "C.UTF-8",
                "TZ": "UTC",
                "SDL_VIDEO_DRIVER": "offscreen",
                "SDL_AUDIO_DRIVER": "dummy",
                "LD_PRELOAD": str(library),
                "SCREENS_SCRIPT": script,
                "SCREENS_OUT": str(out),
            }
            with open(out / f"{name}.log", "w") as log:
                try:
                    options = ["--render-demo-capture", str(out)] if name == "demo" else []
                    # Aborted when it takes too long: the core says where it was stuck
                    code = subprocess.run(
                        [
                            "timeout",
                            "--signal=ABRT",
                            "120",
                            program,
                            "--no-splash",
                            "--windowed",
                            "--resolution",
                            "1280",
                            "720",
                            *options,
                        ],
                        env=environment,
                        stdout=log,
                        stderr=log,
                        timeout=180,
                    ).returncode
                    code = "too long" if code == 124 else code
                except subprocess.TimeoutExpired:
                    code = "too long"
            missing = [
                word[5:]
                for word in script.split(";")
                if word.startswith("shot ") and not (out / f"{word[5:]}.png").exists()
            ]
            # A picture that is the same as the one before shows that a key did nothing
            pictures = [out / f"{word[5:]}.png" for word in script.split(";") if word.startswith("shot ")]
            missing += [
                f"{b.stem} (same as {a.stem})"
                for a, b in itertools.pairwise(pictures)
                if a.exists() and b.exists() and a.read_bytes() == b.read_bytes()
            ]
            return name, code, missing

        failed = False
        with concurrent.futures.ThreadPoolExecutor(3) as pool:
            for name, code, missing in pool.map(run, scenarios().items()):
                failed |= code != 0 or bool(missing)
                print(f"{name}: exit {code}" + (f", wrong: {', '.join(missing)}" if missing else ""))
    return 1 if failed else 0


def compare(before, after, tolerance):
    differences = after / "differences"
    # The page of the measures is never the same twice
    names = sorted({path.name for folder in (before, after) for path in folder.glob("*.png")} - {"page-4-stats.png"})
    count = 0
    with tempfile.TemporaryDirectory() as temporary:
        program = build(pathlib.Path(temporary), "compare.c")
        for name in names:
            if not (before / name).exists() or not (after / name).exists():
                count += 1
                print(f"{name}: only in one folder")
                continue
            differences.mkdir(exist_ok=True)
            result = subprocess.run(
                [program, str(tolerance), before / name, after / name, differences / name],
                capture_output=True,
                text=True,
            )
            if result.returncode != 0:
                count += 1
                print(f"{name}: {result.stdout.strip()}")
    print(f"{len(names) - count} pictures out of {len(names)} are the same")
    return 1 if count or not names else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    command = commands.add_parser("take")
    command.add_argument("program", type=pathlib.Path)
    command.add_argument("out", type=pathlib.Path)
    command.add_argument("--theme", type=pathlib.Path, default=ROOT / "themes/es-re-mono")
    command = commands.add_parser("compare")
    command.add_argument("before", type=pathlib.Path)
    command.add_argument("after", type=pathlib.Path)
    command.add_argument(
        "--tolerance",
        type=int,
        default=1,
        help="how much a color can differ, out of 255: pictures read by several threads are not always at the same place in memory",
    )
    options = parser.parse_args()
    if options.command == "take":
        return take(options.program.resolve(), options.out.resolve(), options.theme.resolve())
    return compare(options.before.resolve(), options.after.resolve(), options.tolerance)


if __name__ == "__main__":
    sys.exit(main())
