#!/usr/bin/env bash
# Compila la báscula a WebAssembly con Zig (uv lo baja solo) y la deja en public/assets/bascula.wasm.gz
# MODEL=horizon compila la Horizon (640x180, táctil) en public/assets/horizon.wasm.gz
# Usa env.example.h a propósito: env.h trae tus claves de WiFi y MQTT y esto se publica.
set -euo pipefail
cd "$(dirname "$0")/../.."
MODEL="${MODEL:-nadir}" python3 simulator/build.py
model="${MODEL:-nadir}"
if [ "$model" = horizon ]; then name=horizon; gen=build/simulator-horizon; flags=-DPASCALE_HORIZON; else name=bascula; gen=build/simulator; flags=; fi
tft="${TFT_ESPI:-$HOME/Arduino/libraries/TFT_eSPI}"
out=build/preventa; mkdir -p "$out" preventa/public/assets
uv run --no-project --with ziglang python -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -O3 -w \
  -fpermissive -fno-exceptions -fno-strict-aliasing -D_WASI_EMULATED_SIGNAL -D_WASI_EMULATED_PROCESS_CLOCKS \
  -Ipreventa/firmware/shim -Isimulator/shim -I"$tft" -I. -I"$gen" $flags "-DENV_FILE=\"$PWD/env.example.h\"" \
  preventa/firmware/web.cpp "$tft/TFT_eSPI.cpp" -Wl,--strip-all -Wl,-z,stack-size=1048576 -o "$out/$name.wasm"
# Nada de env.h puede acabar en el archivo público
if [ -f env.h ]; then
  while read -r secret; do
    if grep -qF -- "\"$secret\"" env.example.h; then continue; fi  # Sigue siendo el de ejemplo
    if [ ${#secret} -ge 5 ] && grep -qaF -- "$secret" "$out/$name.wasm"; then
      echo "ALTO: el wasm contiene un valor privado de env.h" >&2; exit 1
    fi
  done < <(grep -E '(Ssid|Password|mqttUser|mqttServer)\b' env.h | grep -oP '"\K[^"]+' || true)
fi
gzip -9 -n -c "$out/$name.wasm" > "preventa/public/assets/$name.wasm.gz"
ls -la "$out/$name.wasm" "preventa/public/assets/$name.wasm.gz"
