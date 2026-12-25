#!/bin/bash
# cliente de vita-agent para la Vita .79 (configuracion propia de Luna Nights, vita-agent-config-luna79)
MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -e bash -c '~/wsl-agent-luna79.sh "$@"' va "$@"
