#!/usr/bin/env bash
# Opens Dolphin without a ROM, using the same configuration as EmulationStation-RE.
exec "$(dirname "$0")/es-config-launch" dolphin
