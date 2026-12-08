#!/usr/bin/env bash
# Opens Cemu without a ROM, using the same configuration as EmulationStation-RE.
exec "$(dirname "$0")/es-config-launch" cemu
