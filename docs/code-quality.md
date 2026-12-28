# Code quality

[![Arch Linux x86_64](https://github.com/JyuHo/emulationstation-re/actions/workflows/build-arch.yml/badge.svg?branch=master)](https://github.com/JyuHo/emulationstation-re/actions/workflows/build-arch.yml)
[![Fedora x86_64](https://github.com/JyuHo/emulationstation-re/actions/workflows/build-fedora.yml/badge.svg?branch=master)](https://github.com/JyuHo/emulationstation-re/actions/workflows/build-fedora.yml)
[![Debian amd64](https://github.com/JyuHo/emulationstation-re/actions/workflows/build-debian-amd64.yml/badge.svg?branch=master)](https://github.com/JyuHo/emulationstation-re/actions/workflows/build-debian-amd64.yml)
[![Debian arm64](https://github.com/JyuHo/emulationstation-re/actions/workflows/build-debian-arm64.yml/badge.svg?branch=master)](https://github.com/JyuHo/emulationstation-re/actions/workflows/build-debian-arm64.yml)
[![Code quality](https://github.com/JyuHo/emulationstation-re/actions/workflows/quality.yml/badge.svg?branch=master)](https://github.com/JyuHo/emulationstation-re/actions/workflows/quality.yml)
[![Maintainability Index](https://github.com/JyuHo/emulationstation-re/actions/workflows/maintainability.yml/badge.svg?branch=master)](https://github.com/JyuHo/emulationstation-re/actions/workflows/maintainability.yml)
[![Maintainability grade](https://img.shields.io/endpoint?url=https%3A%2F%2Fraw.githubusercontent.com%2FJyuHo%2Femulationstation-re%2Fbadges%2Fmaintainability.json)](https://github.com/JyuHo/emulationstation-re/actions/workflows/maintainability.yml)
[![Linters and formatters](https://github.com/JyuHo/emulationstation-re/actions/workflows/linters.yml/badge.svg?branch=master)](https://github.com/JyuHo/emulationstation-re/actions/workflows/linters.yml)
[![CodeQL](https://github.com/JyuHo/emulationstation-re/actions/workflows/codeql.yml/badge.svg?branch=master)](https://github.com/JyuHo/emulationstation-re/actions/workflows/codeql.yml)

The [Code quality workflow](../.github/workflows/quality.yml) first builds the whole app **without
precompiled headers** (and runs the tests), then runs clang-tidy on the C++ lines each pull request
adds or changes, with the checks listed in [.clang-tidy](../.clang-tidy). The no-PCH build catches
missing includes that the precompiled headers used by the packages would hide; CodeQL builds
without PCH too. Only the changed clang-tidy lines are checked, not the code ES-RE inherited, and
the warnings appear on the lines of the pull request. For now clang-tidy warns without failing. To
check your changes before pushing, configure with
`-DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DES_PCH=OFF` and run
`.github/scripts/clang-tidy-changed.py master build`. A line can be excused with
`// NOLINT(check-name)` and a reason.

The [Maintainability Index workflow](../.github/workflows/maintainability.yml) measures the SEI
Maintainability Index of the C++ files a pull request changes, compares each one with its base,
and lists the lowest files of the whole code base on `master`. The index combines Halstead
volume, cyclomatic complexity, lines of code and the share of comments; the comment term is a
sine, so a few comments more or less can move a file by several points either way. Changes are
therefore judged on the code part of the index, without that term (the **Δ code** column): adding
or removing comments never fails a pull request. The check is strict: a pull request fails when
the code of a changed file drops 3 points or more, when it adds a production file below B (70),
or when a changed production file is below B because its code dropped by 1 point or more. A file
moved below B by its comments alone gets a notice, not a failure. A `.cpp` file of 12 lines of
code or less, without its code yet, is judged as a new file once it has grown. Third-party files and data
tables are left out. To run it locally:

```bash
pip install multimetric==2.4.5
STRICT=true python .github/scripts/maintainability.py --base master   # changed files, as in CI
python .github/scripts/maintainability.py                              # whole code base
```

The [Linters and formatters workflow](../.github/workflows/linters.yml) runs clang-format on the
changed C++ lines, ruff on the Python tools, shellcheck and shfmt on the shell scripts, and
actionlint and yamllint on the workflows and YAML files. The style files are
[.clang-format](../.clang-format), [ruff.toml](../ruff.toml) and [.yamllint](../.yamllint). To check your
changes before pushing:

```bash
git clang-format --binary clang-format master
ruff check . && ruff format .
shellcheck $(git ls-files '*.sh')
shfmt -d -i 4 -ci $(git ls-files '*.sh')
actionlint
yamllint -f github $(git ls-files '*.yml' '*.yaml')
```

The [CodeQL workflow](../.github/workflows/codeql.yml) looks for security issues in the whole code
(and in the workflows) on every push to `master` and once a week. Its alerts are in the
repository's **Security** tab.

## Maintainability

The SEI Maintainability Index of the production sources (tests and vendored code excluded)
is measured on every push to master. The **Maintainability grade** badge shows their mean
grade and index, and the grade of the lowest production file: it is green while every
production file is at B or above, and turns yellow or worse as soon as one falls below B.
Tests are exempt. The run's summary lists the lowest files. The baseline, grade distribution
and burn-down order are tracked in
[#141](https://github.com/JyuHo/emulationstation-re/issues/141).
The Maintainability Index check fails a pull request whose code leaves a changed production file below B.
