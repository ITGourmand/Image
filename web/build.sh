#!/bin/bash
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$SCRIPT_DIR/.."

echo "--- Compilation GD_Library vers WebAssembly ---"

emcc \
  "$SCRIPT_DIR/bindings.cpp" \
  "$ROOT_DIR/Pixel.cpp" \
  "$ROOT_DIR/Filter.cpp" \
  "$ROOT_DIR/FilterRemap.cpp" \
  "$ROOT_DIR/Image.cpp" \
  "$ROOT_DIR/PaletteIO.cpp" \
  "$ROOT_DIR/Transformer.cpp" \
  "$ROOT_DIR/Utils.cpp" \
  "$ROOT_DIR/mixbox.cpp" \
  -I"$ROOT_DIR" \
  -I"$ROOT_DIR/stb" \
  -std=c++23 \
  -O3 \
  --bind \
  -s WASM=1 \
  -s ALLOW_MEMORY_GROWTH=1 \
  -s MODULARIZE=1 \
  -s EXPORT_NAME="createGdModule" \
  -s FILESYSTEM=1 \
  -s ENVIRONMENT=web,worker,node \
  -o "$SCRIPT_DIR/gd_core.js"

if [ $? -eq 0 ]; then
    echo ""
    echo "[OK] Succes ! gd_core.js et gd_core.wasm ont été générés."
else
    echo ""
    echo "[!] Échec de la compilation."
    exit 1
fi
