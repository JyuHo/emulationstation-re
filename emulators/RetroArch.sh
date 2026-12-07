#!/usr/bin/env bash
# Opens RetroArch without a ROM, using the same configuration as EmulationStation-RE.
exec "$(dirname "$0")/es-config-launch" retroarch
