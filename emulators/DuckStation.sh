#!/usr/bin/env bash
# Opens DuckStation without a ROM, using the same configuration as EmulationStation-RE.
exec "$(dirname "$0")/es-config-launch" duckstation
