#!/usr/bin/env python3
"""Reports the Maintainability Index (MI) of the C++ code with multimetric.

Usage: maintainability.py [--base <commit>]

With --base, the files a change touches are measured on the base commit and on HEAD, and a
warning is posted when their index drops. Without --base, the whole code base is measured and
the lowest files are listed (used on master and for manual runs).

The MI is the SEI index: it combines the Halstead volume, the cyclomatic complexity and the
number of lines of code. Higher is better; 85+ is easy to maintain, 65-85 moderate, 20-65 hard,
and below 20 very hard. Multimetric only reads the sources, so this needs no build.

The check warns by default, like clang-tidy. Set STRICT=true to fail a change that drops a
file's index by REGRESSION points or more, or that adds a file below POOR.
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE_DIRS = ("es-app", "es-core", "es-launcher")
SOURCE_EXT = (".cpp", ".cc", ".cxx", ".h", ".hpp")
# Third-party code and data tables kept in the tree: their index says nothing about ES-RE.
BUNDLED = {
    "es-app/src/services/httplib.h",
    "es-core/src/utils/han.h",
    "es-core/src/utils/zip_file.hpp",
}
POOR = 20.0
# Production files target B; tests are exempt from the minimum.
MINIMUM = 70.0
REGRESSION = 3.0
IMPROVEMENT = 3.0
MODERATE = 65.0

# Letter grades shown next to the MI: A is the easiest to maintain, F the hardest.
GRADE_BANDS = (
    (85.0, "A"),
    (70.0, "B"),
    (55.0, "C"),
    (40.0, "D"),
    (20.0, "E"),
)


def git(*args: str, check: bool = True) -> subprocess.CompletedProcess:
    return subprocess.run(["git", *args], cwd=ROOT, check=check, capture_output=True, text=True)


def source_files() -> list[str]:
    listed = git("ls-files", "--", *SOURCE_DIRS).stdout.splitlines()
    return [path for path in listed if path.endswith(SOURCE_EXT) and path not in BUNDLED]


def is_test_path(path: str) -> bool:
    return "/tests/" in path or path.endswith("_tests.cpp")


def changed_files(base: str) -> list[str]:
    listed = git("diff", "--name-only", "--diff-filter=AM", base, "HEAD", "--", *SOURCE_DIRS).stdout
    return [path for path in listed.splitlines() if path.endswith(SOURCE_EXT) and path not in BUNDLED]


def run_multimetric(paths: list[str], labels: dict[str, str]) -> dict[str, dict]:
    """Measures absolute paths; labels maps their real path back to the repo path."""
    if not paths:
        return {}

    # The console script is required: `python -m multimetric` cannot pickle its worker on
    # Python 3.14 (multiprocessing sees the module as __main__).
    multimetric = os.environ.get("MULTIMETRIC") or str(Path(sys.executable).with_name("multimetric"))
    if not Path(multimetric).exists():
        multimetric = shutil.which("multimetric")
    if not multimetric:
        raise SystemExit("multimetric is not installed; run `pip install multimetric==2.4.5`")

    command = [
        multimetric,
        "--maintindex",
        "sei",
        "--jobs",
        str(min(8, os.cpu_count() or 2)),
        *sorted(paths),
    ]
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        print(result.stdout)
        print(result.stderr, file=sys.stderr)
        raise SystemExit(f"multimetric failed with status {result.returncode}")

    try:
        measured = json.loads(result.stdout)["files"]
    except (json.JSONDecodeError, KeyError) as error:
        raise SystemExit(f"cannot read multimetric output: {error}") from error

    metrics = {}
    for path, values in measured.items():
        repo_path = labels.get(os.path.realpath(path))
        if repo_path and values and "maintainability_index" in values:
            metrics[repo_path] = values
    return metrics


def measure_base(base: str, paths: list[str]) -> dict[str, dict]:
    """Measures the same paths as they were at the base commit."""
    with tempfile.TemporaryDirectory(prefix="es-re-maintainability-") as folder:
        labels, files = {}, []
        for path in paths:
            shown = subprocess.run(["git", "show", f"{base}:{path}"], cwd=ROOT, capture_output=True)
            if shown.returncode != 0:
                continue  # added since the base
            destination = Path(folder) / path
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(shown.stdout)
            files.append(str(destination))
            labels[os.path.realpath(destination)] = path

        return run_multimetric(files, labels)


def label(metrics: dict | None) -> str:
    if metrics is None:
        return "—"
    return f"{metrics['maintainability_index']:.1f}"


def grade(metrics: dict | None) -> str:
    if metrics is None:
        return "—"

    index = metrics["maintainability_index"]
    for threshold, letter in GRADE_BANDS:
        if index >= threshold:
            return letter
    return "F"


def grade_text(base: dict | None, head: dict | None) -> str:
    if base is None and head is None:
        return "—"
    if base is None:
        return grade(head)
    if head is None:
        return grade(base)
    return f"{grade(base)} → {grade(head)}"


def delta_text(base: dict | None, head: dict | None) -> str:
    if base is None or head is None:
        return "new" if base is None else "—"
    return f"{head['maintainability_index'] - base['maintainability_index']:+.1f}"


def escape(text: str) -> str:
    return text.replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")


def warning(file: str, text: str) -> None:
    print(f"::warning file={escape(file)},line=1,title=Maintainability Index::{escape(text)}")


def summary(text: str) -> None:
    print(text)
    path = os.environ.get("GITHUB_STEP_SUMMARY")
    if path:
        with open(path, "a", encoding="utf-8") as out:
            out.write(text + "\n")


def check_changes(base: str) -> int:
    changed = changed_files(base)
    if not changed:
        summary("### Maintainability Index\n\nNo C++ file changed, nothing to measure.")
        return 0

    head = run_multimetric(
        [str(ROOT / path) for path in changed], {os.path.realpath(ROOT / path): path for path in changed}
    )
    old = measure_base(base, changed)

    rows, findings = [], []
    for path in changed:
        new, previous = head.get(path), old.get(path)
        text = delta_text(previous, new)

        if new is None:
            note = "not measured"
        elif previous is None:
            note = "new file"
            if new["maintainability_index"] < POOR:
                findings.append((path, f"new file with MI {label(new)} ({grade(new)}, below {POOR:.0f})"))
            elif not is_test_path(path) and new["maintainability_index"] < MINIMUM:
                note = "new file, below B"
                findings.append((path, f"new file with MI {label(new)} ({grade(new)}, below B)"))
        elif new["maintainability_index"] - previous["maintainability_index"] <= -REGRESSION:
            note = "regression"
            below = not is_test_path(path) and new["maintainability_index"] < MINIMUM
            findings.append(
                (
                    path,
                    f"MI {label(previous)} ({grade(previous)}) -> {label(new)} ({grade(new)}) ({delta_text(previous, new)})"
                    + (", below B" if below else ""),
                )
            )
        elif previous["maintainability_index"] >= POOR > new["maintainability_index"]:
            note = "now poor"
            findings.append(
                (path, f"MI {label(previous)} ({grade(previous)}) -> {label(new)} ({grade(new)}) (below {POOR:.0f})")
            )
        elif not is_test_path(path) and new["maintainability_index"] < MINIMUM:
            note = "below B"
            findings.append((path, f"MI {label(new)} ({grade(new)}, below B)"))
        elif new["maintainability_index"] - previous["maintainability_index"] >= IMPROVEMENT:
            note = (
                "recovered"
                if previous["maintainability_index"] < MODERATE <= new["maintainability_index"]
                else "improved"
            )
        else:
            note = ""

        rows.append(
            (
                path,
                label(previous),
                label(new),
                grade_text(previous, new),
                text,
                new["cyclomatic_complexity"] if new else "—",
                new["loc"] if new else "—",
                note,
            )
        )

    rows.sort(key=lambda row: (row[4] == "new", float(row[4].replace("+", "")) if row[4] not in ("—", "new") else 0))
    table = ["| File | Base MI | Head MI | Grade | Δ | CCN | LOC | Note |", "|---|---|---|---|---|---|---|---|"]
    for path, before, after, letters, change, ccn, loc, note in rows:
        table.append(f"| `{path}` | {before} | {after} | {letters} | {change} | {ccn} | {loc} | {note} |")

    for path, text in findings:
        warning(path, text)

    if findings:
        verdict = f"**{len(findings)}** maintainability finding(s) on the changed files."
    else:
        verdict = "No maintainability regression on the changed files."
    summary(
        "### Maintainability Index\n\n"
        + verdict
        + "\n\n"
        + "\n".join(table)
        + "\n\nThe index is the SEI MI (Halstead volume, cyclomatic complexity, lines of code); "
        "large files naturally score low. Grades: A >= 85, B >= 70, C >= 55, D >= 40, E >= 20, F below 20. "
        "The check warns by default; set STRICT=true to fail on these findings."
    )
    return 1 if findings and os.environ.get("STRICT") == "true" else 0


def full_report() -> int:
    files = source_files()
    metrics = run_multimetric(
        [str(ROOT / path) for path in files], {os.path.realpath(ROOT / path): path for path in files}
    )
    if not metrics:
        summary("### Maintainability Index\n\nNo C++ file could be measured.")
        return 0

    values = [item["maintainability_index"] for item in metrics.values()]
    bands = [
        ("below 20", sum(value < 20 for value in values)),
        ("20 to 64", sum(20 <= value < 65 for value in values)),
        ("65 to 84", sum(65 <= value < 85 for value in values)),
        ("85 and above", sum(value >= 85 for value in values)),
    ]
    lowest = sorted(metrics.items(), key=lambda item: item[1]["maintainability_index"])[:15]

    table = ["| File | MI | CCN | LOC |", "|---|---|---|---|"]
    for path, item in lowest:
        table.append(
            f"| `{path}` | {item['maintainability_index']:.1f} | {item['cyclomatic_complexity']} | {item['loc']} |"
        )

    summary(
        "### Maintainability Index\n\n"
        f"Measured **{len(metrics)}** C++ file(s), "
        f"**{sum(item['loc'] for item in metrics.values()):,}** lines of code.\n\n"
        f"Mean MI **{statistics.mean(values):.1f}**, median **{statistics.median(values):.1f}**.\n\n"
        + "\n".join(f"- {name}: **{count}** file(s)" for name, count in bands)
        + "\n\nLowest files:\n\n"
        + "\n".join(table)
        + "\n\nThe index is the SEI MI (Halstead volume, cyclomatic complexity, lines of code); "
        "large files naturally score low. This report never fails."
    )
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", help="measure the files changed since this commit")
    args = parser.parse_args()
    return check_changes(args.base) if args.base else full_report()


if __name__ == "__main__":
    sys.exit(main())
