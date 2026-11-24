#!/bin/bash
# Runs the framework's signing tool with its one dependency, without installing anything.
set -euo pipefail
core="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
exec uv run --no-project --quiet --python 3.12 --with cryptography python \
  "$core/packages/framework-arduinoespressif32/tools/bin_signing.py" "$@"
