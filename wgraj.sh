#!/usr/bin/env bash
set -euo pipefail

if [ $# -ne 1 ] || [ -z "${PORT:-}" ] || [ ! -d "$(dirname "$0")/$1" ]; then
  echo "Uzycie: PORT=/dev/cu.usbmodemXXXX ./wgraj.sh modul|bramka"
  exit 1
fi

cd "$(dirname "$0")"

wgraj() {
  local katalog
  katalog=$(dirname "$2")
  if [ "$katalog" != "." ]; then
    mpremote connect "$PORT" mkdir ":$katalog" </dev/null >/dev/null 2>&1 || true
  fi
  echo "$1 -> :$2"
  mpremote connect "$PORT" cp "$1" ":$2" </dev/null >/dev/null
}

find "$1" -name '*.py' | while read -r plik; do wgraj "$plik" "${plik#$1/}"; done
find wspolne -name '*.py' | while read -r plik; do wgraj "$plik" "$plik"; done

echo "Gotowe. Na plytce:"
mpremote connect "$PORT" ls </dev/null
