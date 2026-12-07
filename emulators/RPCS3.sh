#!/usr/bin/env bash
# Opens RPCS3 without a ROM, using the same configuration as EmulationStation-RE.
exec "$(dirname "$0")/es-config-launch" rpcs3
