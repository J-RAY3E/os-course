#!/usr/bin/env bash
# Arranca el servidor cargando las variables de .env.
#   cp .env.example .env      # una sola vez, y edita .env
#   ./run.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ENV_FILE="$HERE/.env"
if [[ ! -f "$ENV_FILE" ]]; then
  echo "Falta $ENV_FILE. Copia la plantilla: cp .env.example .env" >&2
  exit 1
fi
set -a
# shellcheck disable=SC1090
source "$ENV_FILE"
set +a
exec python3 "$HERE/server.py"
