#!/usr/bin/env bash
# Build / flash / monitor the game on the WS28P (ESP32-S3) — macOS & Linux.
#
#   scripts/deploy.sh build            # compile only
#   scripts/deploy.sh flash            # build + flash
#   scripts/deploy.sh all              # build + flash + serial monitor
#   scripts/deploy.sh monitor          # serial monitor only (Ctrl+] to quit)
#   scripts/deploy.sh clean            # idf.py fullclean
#   scripts/deploy.sh ports            # list serial ports
#
# Options: -p <port>   (default: first /dev/cu.usbmodem* or /dev/ttyACM*)
#          -b <board>  ws28p (default) | es3c28p
# Env:     IDF_PATH    (default: ~/esp/esp-idf)   ESPPORT  (same as -p)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
FW="$ROOT/firmware"
CMD="${1:-all}"
shift || true
PORT="${ESPPORT:-}"
BOARD="ws28p"

while getopts "p:b:" opt; do
  case "$opt" in
    p) PORT="$OPTARG" ;;
    b) BOARD="$OPTARG" ;;
    *) exit 2 ;;
  esac
done

find_port() {
  local p
  for p in /dev/cu.usbmodem* /dev/ttyACM* /dev/cu.usbserial* /dev/ttyUSB*; do
    [[ -e "$p" ]] && { echo "$p"; return 0; }
  done
  return 1
}

need_port() {
  if [[ -z "$PORT" ]]; then
    PORT="$(find_port)" || {
      echo "error: no board serial port found." >&2
      echo "  plug the WS28P in with a USB-C data cable, then: $0 ports" >&2
      exit 1
    }
  fi
  echo "port:  $PORT"
}

load_idf() {
  # An active Python venv (e.g. another project's .venv) makes export.sh
  # look for the wrong IDF Python env — drop it for this script.
  if [[ -n "${VIRTUAL_ENV:-}" ]]; then
    PATH="$(printf '%s' "$PATH" | tr ':' '\n' | grep -vx "$VIRTUAL_ENV/bin" | paste -sd: -)"
    unset VIRTUAL_ENV PYTHONHOME
    export PATH
  fi
  if ! command -v idf.py >/dev/null 2>&1; then
    local idf="${IDF_PATH:-$HOME/esp/esp-idf}"
    if [[ ! -f "$idf/export.sh" ]]; then
      echo "error: ESP-IDF not found at $idf (set IDF_PATH)" >&2
      exit 1
    fi
    # shellcheck disable=SC1091
    . "$idf/export.sh" >/dev/null
  fi
}

check_submodule() {
  if [[ ! -f "$ROOT/third_party/firmware-esp32-s3-workshop/lib/librobotos_fw.a" ]]; then
    echo "workshop submodule missing — fetching..."
    git -C "$ROOT" submodule update --init --recursive
  fi
}

idf() { idf.py -C "$FW" -DBOARD="$BOARD" "$@"; }

ensure_target() {
  if [[ ! -f "$FW/sdkconfig" ]] || ! grep -q '^CONFIG_IDF_TARGET="esp32s3"' "$FW/sdkconfig"; then
    idf set-target esp32s3
  fi
}

case "$CMD" in
  ports)
    ls /dev/cu.* /dev/tty.usb* /dev/ttyACM* /dev/ttyUSB* 2>/dev/null || true
    ;;
  build)
    check_submodule; load_idf; ensure_target
    idf build
    ;;
  flash)
    check_submodule; load_idf; ensure_target; need_port
    idf build flash -p "$PORT"
    ;;
  monitor)
    load_idf; need_port
    idf monitor -p "$PORT"
    ;;
  all)
    check_submodule; load_idf; ensure_target; need_port
    idf build flash monitor -p "$PORT"
    ;;
  clean)
    load_idf
    idf fullclean
    ;;
  *)
    sed -n '2,15p' "$0"; exit 2
    ;;
esac
