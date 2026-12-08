#!/usr/bin/env bash
# Opens PCSX2 without a ROM, using the same configuration as EmulationStation-RE.
exec "$(dirname "$0")/es-config-launch" pcsx2
