#!/bin/bash
# record_library.sh [number of stories]: plays the stories of library_scenario.cpp with the whole v4.0.0, and keeps what they
# wrote in reference/library-v4.0.0. Only needed when a story changes, or a resource that it reads.
set -euo pipefail

repository=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
work=${LIBRARY_WORK:-$HOME/.cache/es-library-v4}
count=${1:-20}

if [ ! -e "$work/source/CMakeLists.txt" ]; then
    git clone --quiet --branch v4.0.0 --recurse-submodules "$repository" "$work/source"
fi
cmake -S "$work/source" -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Release >"$work/cmake.log"
cmake --build "$work/build"

python3 "$repository/rust/tests/link_story.py" "$work/build" "$work/story" \
    "$repository/rust/tests/library_scenario.cpp" "$repository/rust/tests/story_folders.cpp"

# The path of the home is in the lists of games, which write their own size: it always has 100 characters, as in
# scenario_parity_tests.cpp
home="$work/home"
while [ "${#home}" -lt 100 ]; do
    home+=_
done

# the resources are the ones of this repository
cd "$repository"
for story in $(seq "$count"); do
    rm -rf "$home"
    mkdir -p "$home/XDG_RUNTIME_DIR" "$home/bin"
    env -i LANG="${LANG:-C.UTF-8}" HOME="$home" XDG_CONFIG_HOME="$home/XDG_CONFIG_HOME" XDG_DATA_HOME="$home/XDG_DATA_HOME" \
        XDG_CACHE_HOME="$home/XDG_CACHE_HOME" XDG_STATE_HOME="$home/XDG_STATE_HOME" XDG_RUNTIME_DIR="$home/XDG_RUNTIME_DIR" \
        XDG_CONFIG_DIRS="$home/etc" XDG_DATA_DIRS="$home/share" TZ=UTC SDL_AUDIO_DRIVER=dummy ALSA_CONFIG_PATH=/dev/null \
        PATH="$home/bin:/usr/bin:/bin" "$work/story" "$home" "$story" 0 >/dev/null 2>"$work/errors.txt"
    gzip -9nc "$home/report.txt" >"rust/tests/reference/library-v4.0.0/story-$story.txt.gz"
done
echo "$count stories are recorded"
