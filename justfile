# paSCALE Nadir — báscula de espresso (ESP32-S3 LilyGO T-Display S3 AMOLED) con HX711, temperatura y OTA

# Para ver tu báscula en el simulador: MQTT_HOST, MQTT_USER y MQTT_PASSWORD en .env (no va a git)
set dotenv-load

# Comandos de la página de venta, si está la carpeta
import? 'preventa/comandos.just'

fqbn := "esp32:esp32:lilygo_t_display_s3:USBMode=hwcdc,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB"
port := env_var_or_default("PORT", "/dev/ttyACM0")
mqtt := env_var_or_default("MQTT_HOST", "")
host := env_var_or_default("OTA_HOST", "pascale.local")

# Muestra los comandos disponibles
default:
    @just --list --unsorted

# Instala el core ESP32 3.0.2 y las librerías con arduino-cli (requiere arduino-cli)
install:
    arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
    arduino-cli core install esp32:esp32@3.0.2 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
    arduino-cli lib install OneWire@2.3.8 DallasTemperature@4.1.0 OneButton@2.6.2 TFT_eSPI@2.5.43 "HX711@0.7.0" ArduinoJson@7.4.3 PubSubClient@2.8

# Simulador de la pantalla; con MQTT_HOST en .env muestra tu báscula en vivo, solo lee (http://localhost:8420)
sim:
    python3 simulator/build.py
    ./build/simulator/sim simulator {{mqtt}}

# Simulador de la paSCALE Horizon, 640x180 y táctil: toca y desliza con el mouse (http://localhost:8421)
sim-horizon:
    MODEL=horizon python3 simulator/build.py
    SIM_PORT=8421 ./build/simulator-horizon/sim simulator {{mqtt}}

# Prueba el peso final y el aviso anticipado con tus shots guardados en simulator/reales.txt (no van a git)
test:
    python3 simulator/build.py
    ./build/simulator/sim simulator --aviso

# Prueba los botones táctiles con lecturas simuladas y lo que hace cada uno en cada pantalla
test-tactil:
    python3 simulator/build.py
    ./build/simulator/sim --tactil

# Guarda cada sonido y cuatro shots completos como WAV en build/sonidos
sonidos:
    python3 simulator/build.py
    mkdir -p build/sonidos
    ./build/simulator/sim --sonidos build/sonidos

# Detiene el simulador
stop:
    -fuser -k 8420/tcp
    -fuser -k 8421/tcp

# Compila el sketch en ./build (necesita env.h: copia env.example.h y pon tus datos)
build:
    #!/usr/bin/env bash
    set -euo pipefail
    [ -f env.h ] || { echo "Falta env.h: copia env.example.h como env.h y pon tus datos"; exit 1; }
    sketch=.
    # Arduino pide que la carpeta se llame como el sketch: si clonaste con otro nombre, compila una copia
    if [ "$(basename "$PWD")" != pascale ]; then
        sketch=build/sketch/pascale
        rm -rf build/sketch && mkdir -p "$sketch" && cp -pr ./*.ino ./*.h ./*.cpp src "$sketch"
    fi
    arduino-cli compile --fqbn {{fqbn}} --output-dir build "$sketch"

# Instala el core ESP8266 3.1.2, solo para la Zenith de ese chip (unos 350 MB)
install-zenith:
    arduino-cli core update-index --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
    arduino-cli core install esp8266:esp8266@3.1.2 --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json

# Compila la Zenith en build/zenith-CUBO.bin: just zenith esp8266, just zenith pro o just zenith nmtv
zenith cubo="esp8266":
    #!/usr/bin/env bash
    set -euo pipefail
    case "{{cubo}}" in
        esp8266) board="esp8266:esp8266:generic:eesz=4M1M,xtal=160,ResetMethod=nodemcu"; cube= ;;
        pro)     board="esp32:esp32:esp32:PartitionScheme=min_spiffs"; cube=ZENITH_PRO ;;
        nmtv)    board="esp32:esp32:esp32:PartitionScheme=min_spiffs"; cube=ZENITH_NMTV ;;
        *) echo "No conozco ese cubo: usa esp8266, pro o nmtv"; exit 1 ;;
    esac
    # El mensaje de la Nadir está una sola vez, en la raíz
    sketch="build/sketch-{{cubo}}/zenith"
    mkdir -p "$sketch" && cp zenith/*.ino zenith/*.h pascale_link.h "$sketch"
    echo "${cube:+#define $cube}" > "$sketch/cube.h"
    arduino-cli compile --fqbn "$board" --output-dir "$sketch/listo" "$sketch"
    cp "$sketch/listo/zenith.ino.bin" "build/zenith-{{cubo}}.bin"
    echo "Listo: build/zenith-{{cubo}}.bin"

# Prueba el enlace, el canal y las pantallas de la Zenith; guarda las imágenes en build/zenith
test-zenith:
    python3 simulator/build.py
    mkdir -p build/zenith
    ./build/simulator/sim --zenith build/zenith

# Sube por USB (PORT=/dev/ttyACM0 por defecto: just upload o PORT=/dev/ttyUSB0 just upload)
upload: build
    arduino-cli upload --fqbn {{fqbn}} --port {{port}} --input-dir build .

# Sube por WiFi (OTA). El nombre de la báscula en la red sale de OTA_HOST en .env, o pascale.local
upload-ota: build
    python3 ~/.arduino15/packages/esp32/hardware/esp32/3.0.2/tools/espota.py -r -i {{host}} -p 3232 -f build/pascale.ino.bin

# Abre el monitor serial a 9600 baudios
logs:
    arduino-cli monitor --port {{port}} --config baudrate=9600

# Baja doom1.wad, el episodio gratuito de DOOM, para el simulador y la báscula (Ubuntu/Debian)
doom-wad:
    #!/usr/bin/env bash
    set -euo pipefail
    [ -f simulator/doom1.wad ] && exit 0
    tmp=$(mktemp -d)
    (cd "$tmp" && apt-get download doom-wad-shareware && dpkg-deb -x ./*.deb wad)
    cp "$tmp/wad/usr/share/games/doom/doom1.wad" simulator/doom1.wad

# Manda doom1.wad a la báscula; solo la primera vez, con su pantalla "falta doom1.wad" abierta (puerto 666)
doom host=host: doom-wad
    curl --fail-with-body -H "Expect:" --data-binary @simulator/doom1.wad http://{{host}}:666/

# Regenera ui_fonts.h (tipografías de la pantalla)
fonts:
    python3 tools/make_fonts.py

# Revisa el PCB THT y regenera los gerbers en pcb_tht/fab (requiere KiCad 10 de Flathub)
pcb:
    cd pcb_tht && flatpak run --command=python3 org.kicad.KiCad tools/build.py

# Revisa que todo quepa y regenera los STL del case en case_bascula (requiere uv)
case:
    uv run --no-project --python 3.12 --with cadquery python case_bascula/case.py

# Calcula cuánto se dobla el case con el bracket de metal y cuánto espacio queda (requiere uv)
case-flexion:
    uv run --no-project --python 3.12 --with cadquery --with gmsh --with scipy python case_bascula/flexion.py

# Revisa el case, que quepa bajo la Gaggia con su arnés, y regenera todos los STL (requiere uv)
gaggia: case
    uv run --no-project --python 3.12 --with cadquery python case_bascula/gaggia.py

# Muestra en 3D la Gaggia con la báscula completa (http://localhost:8766/gaggia.html); solo el case en /viewer.html
case-ver:
    python3 -m http.server 8766 --directory case_bascula

# Detiene los visores del case
case-stop:
    -fuser -k 8766/tcp
    -fuser -k 8767/tcp

# Revisa el PCB de paSCALE Horizon y regenera sus gerbers en pcb_horizon/fab (requiere KiCad 10 de Flathub)
pcb-horizon:
    cd pcb_horizon && flatpak run --command=python3 org.kicad.KiCad tools/build.py

# Revisa que todo quepa y regenera los STL del case de Horizon en case_horizon (corre antes pcb-horizon; requiere uv)
case-horizon:
    uv run --no-project --python 3.12 --with cadquery python case_horizon/case.py

# Muestra en 3D el case de Horizon (http://localhost:8767/viewer.html)
case-horizon-ver:
    python3 -m http.server 8767 --directory case_horizon
