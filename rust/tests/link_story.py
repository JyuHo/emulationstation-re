"""link_story.py <build folder> <program> <story.cpp>...: links a story with all the objects of ES, except main.cpp"""

import json
import re
import shlex
import subprocess
import sys
from pathlib import Path


def compile_command(build: Path) -> list[str]:
    """The command of main.cpp, without what belongs to that file"""
    database = subprocess.run(["ninja", "-C", build, "-t", "compdb"], capture_output=True, text=True, check=True).stdout
    entries = (entry for entry in json.loads(database) if entry["file"].endswith("es-app/src/main.cpp"))
    words = shlex.split(next(entry["command"] for entry in entries if "emulationstation.dir" in entry["command"]))
    start = next(place for place, word in enumerate(words) if re.search(r"(c|g|clang)\+\+$", word))
    kept: list[str] = []
    skips = False
    for word in words[start:]:
        if skips:
            skips = False
        elif word in ("-o", "-c", "-MT", "-MF", "-include"):
            skips = True
        elif word not in ("-MD", "-Winvalid-pch"):
            kept.append(word)
    return kept


def link_inputs(build: Path) -> tuple[list[str], list[str]]:
    """The objects and the libraries of ES"""
    rules = (build / "build.ninja").read_text()
    rule = re.search(r"^build (?:\S*/)?emulationstation(?: \S+)*: CXX_EXE\S* (.*?) \|", rules, re.MULTILINE)
    if rule is None:
        sys.exit("the program of ES is not in build.ninja")
    libraries = re.search(r"LINK_LIBRARIES = (.*)", rules[rule.end() :])
    objects = [name for name in rule.group(1).split() if not name.endswith("/main.cpp.o")]
    return objects, shlex.split(libraries.group(1)) if libraries else []


def main() -> None:
    build, program, *sources = (Path(argument).resolve() for argument in sys.argv[1:])
    command = compile_command(build)
    story_objects = [f"{program}-{source.stem}.o" for source in sources]
    for source, story_object in zip(sources, story_objects, strict=True):
        subprocess.run([*command, "-c", str(source), "-o", story_object], cwd=build, check=True)
    objects, libraries = link_inputs(build)
    subprocess.run(["c++", "-o", str(program), *story_objects, *objects, *libraries, "-ldl"], cwd=build, check=True)


if __name__ == "__main__":
    main()
