#!/bin/bash
# cliente de vita-agent dentro de WSL; la consola la elige tools/local.env (solo de este PC)
. "$(dirname "$0")/local.env"
MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -e bash -c "$VITA_AGENT_SCRIPT \"\$@\"" va "$@"
