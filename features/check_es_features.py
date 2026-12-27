#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
# This file is part of es-launcher, the game launcher of EmulationStation-RE.
# Copyright (c) 2026 The EmulationStation-RE contributors.
#
# Checks es_features.cfg, the options of the emulators in the menus of ES, against the sources of the launcher:
# - each option of the menus is read by the launcher: an option that does nothing must not be shown;
# - each option that the launcher reads is in the menus: none is lost by mistake;
# - each shared option that is used is described, and no option is described twice at the same place.
#
# Usage: features/check_es_features.py

from __future__ import annotations

import re
import sys
import xml.etree.ElementTree as ElementTree
from collections import Counter
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
OPTIONS = REPO / "features" / "es_features.cfg"
LAUNCHER = (REPO / "es-launcher" / "src", REPO / "rust" / "es-launch" / "src")

# Options that the launcher reads and that es_features.cfg does not describe: the menus of ES have their own rows
# for them, or name them in the "features" of an emulator
ELSEWHERE = {
    "disableautocontrollers",
    "fullboot",
    "incrementalsavestates",
    "netplay.customserver",
    "netplay.nickname",
    "netplay.password",
    "netplay.relay",
    "netplay.spectatepassword",
    "netplay_public_announce",
    "retroachievements",
    "retroachievements.password",
    "retroachievements.token",
    "retroachievements.username",
    "videofilters",
}
# Those that no menu offers: they can only be written in es_settings.cfg
HIDDEN = {"atari800_artifacting", "input_joypad_driver", "netplay.frames", "showFPS"}


def launcher_sources() -> str:
    files = [path for folder in LAUNCHER for path in sorted(folder.rglob("*")) if path.suffix in (".cpp", ".h", ".rs")]
    # the unit tests are at the end of the files
    return "\n".join(path.read_text(encoding="utf-8").partition("#[cfg(test)]")[0] for path in files)


def is_known(key: str, literals: set[str]) -> bool:
    """The name is in the sources, or its start for a group of options ("deadzone_" and the number of a player)"""
    return key in literals or any(len(x) > 3 and x[-1] in "._" and key.startswith(x) for x in literals)


def places(node: ElementTree.Element, path: str = ""):
    """Each group of options, with its place: emulator, core, system"""
    yield path, node
    for child in node:
        if child.tag not in ("feature", "sharedFeature"):
            yield from places(child, f"{path}/{child.get('name', child.tag)}")


def errors(root: ElementTree.Element, sources: str):
    literals = set(re.findall(r'"([A-Za-z0-9_.\-\[\]]+)"', sources))
    read = set(re.findall(r'\bsettings\.(?:text|get|is_on)\(\s*"([A-Za-z0-9_.\-]+)"', sources))
    described = {feature.get("value") for feature in root.iter("feature")}
    shared = {feature.get("value") for feature in root.iterfind("sharedFeatures/feature")}

    for key in sorted(described):
        if not is_known(key, literals):
            yield f"{key}: the launcher does not read this option"
    for key in sorted(read - described - ELSEWHERE - HIDDEN):
        yield f"{key}: the launcher reads this option, that is not in the menus (or add it to ELSEWHERE)"
    for path, node in places(root):
        names = Counter(child.get("value") for child in node if child.tag in ("feature", "sharedFeature"))
        yield from (f"{path}: {key} is there {count} times" for key, count in names.items() if count > 1)
        used = {child.get("value") for child in node.iterfind("sharedFeature")}
        yield from (f"{path}: the shared option {key} is not described" for key in sorted(used - shared))


def main() -> None:
    root = ElementTree.parse(OPTIONS).getroot()
    found = list(errors(root, launcher_sources()))
    for error in found:
        print(error, file=sys.stderr)
    if found:
        sys.exit(f"{len(found)} errors in {OPTIONS.relative_to(REPO)}")
    print(f"{OPTIONS.relative_to(REPO)}: {sum(1 for _ in root.iter('feature'))} options, no error")


if __name__ == "__main__":
    main()
