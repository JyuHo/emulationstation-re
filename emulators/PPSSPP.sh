#!/usr/bin/env bash
# Opens PPSSPP without a ROM, using the same configuration as EmulationStation-RE.
exec "$(dirname "$0")/es-config-launch" ppsspp
