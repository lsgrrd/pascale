# paSCALE Nadir

Báscula para espresso que pesa el café mientras cae, aprende cuánto gotea tu cafetera y avisa antes de llegar a tu peso.
Corre en un LilyGo T-Display-S3 AMOLED. El programa, los circuitos y la caja son abiertos.

*paSCALE Nadir is an open-source espresso scale (ESP32-S3, AMOLED screen, HX711 load cell). It learns how much your machine drips
after you stop the pump and tells you when to cut the shot. The docs are in Spanish; issues in English are welcome.*

![paSCALE Nadir](docs/portada.jpg)

## Qué hace

- **Avisa cuándo cortar.** Aprende el goteo de tu máquina y cuánto tardas en reaccionar.
- **Dibuja cada shot.** 14 figuras que crecen con el peso; el color dice si va lento, justo o rápido.
- **Ayuda a calibrar la molienda.** Guarda peso, flujo y temperatura, y pone cada curva encima de la anterior.
- **Muestra la temperatura de la caldera** de los últimos diez minutos, para café y para vapor.
- **Se conecta por WiFi** a Home Assistant (MQTT), se configura desde el celular y se actualiza sin cables.
- **Manda sus datos a una segunda pantalla**, la paSCALE Zenith, sin cables (ESP-NOW).
- **Trae ocho juegos** que se controlan empujando la báscula. Y DOOM.

![Pantallas](docs/pantallas.png)

## Pruébala sin hardware

El simulador usa el mismo código que dibuja la pantalla de la báscula. Necesitas [just](https://just.systems), Python 3,
un compilador de C++ y la librería TFT_eSPI (la instala `just install`, junto con lo demás, usando
[arduino-cli](https://arduino.github.io/arduino-cli/)):

```bash
just install
```

```bash
just sim
```

Abre http://localhost:8420. `just` sin nada más lista todos los comandos.

`just sim-horizon` abre en http://localhost:8421 la paSCALE Horizon, el modelo de pantalla larga (640×180) que se maneja
tocando la pantalla: ahí el mouse es el dedo. Su programa corre solo en el simulador; su PCB está en
[`pcb_horizon/`](pcb_horizon/README.md) y su caja en [`case_horizon/`](case_horizon/README.md), aún sin probar con la placa.

## Construye una

| Parte | Dónde está | Qué trae |
|-------|-----------|----------|
| Circuito | [`pcb_tht/`](pcb_tht/README.md) | PCB para soldar en casa, gerbers, esquema, lista de compras, conexiones y armado |
| Caja | [`case_bascula/`](case_bascula/README.md) | STL y STEP, tornillos, cómo imprimir y armar, y patas para una Gaggia Classic |
| Programa | `pascale.ino` | Se compila con `just build` |

`pcb/` y `case/` son la versión anterior, con botones Cherry MX y componentes SMD. Sirven, pero ya no se actualizan.

![Por dentro](docs/por_dentro.jpg)

### Carga el programa

1. Copia `env.example.h` como `env.h`. Ahí van la red y los ajustes de tu máquina. Git lo ignora.
2. Si usas el PCB de `pcb_tht`, pon `#define touchButtons true`.
3. Conecta el LilyGo por USB y corre:

```bash
just upload
```

4. Calibra en la báscula: menú, calibrar. También puedes cambiar ahí el WiFi (menú, wifi) y el servidor MQTT (menú, mqtt).

Home Assistant encuentra la báscula solo, por MQTT discovery. Los datos salen en `pascale/state`; el nombre se cambia con
`mqttId` en `env.h`.

### La segunda pantalla

La báscula transmite peso, meta, tiempo y temperatura diez veces por segundo, y avisa cuándo cortar. La paSCALE Zenith es
un cubo con pantalla de 1.54" que lo muestra donde lo veas mejor. Su programa está en [`zenith/`](zenith/README.md), con
qué cubo comprar, cómo cargarlo y cómo enlazarlo (menú, zenith).

El formato del mensaje está en [`pascale_link.h`](pascale_link.h): cualquier ESP8266 o ESP32 que escuche ESP-NOW en el
canal de tu WiFi puede mostrarlo.

## Antes de conectarla a tu cafetera

- **Dentro de la cafetera hay voltaje de red (110/220 V), que puede matar.** Desconéctala y espera a que se enfríe antes de
  abrirla. Si no tienes experiencia, que lo haga un técnico.
- **Nunca lleves voltaje de red a la báscula.** Si el botón de tu máquina lo maneja, usa un detector aislado. Está explicado
  en [`pcb_tht/README.md`](pcb_tht/README.md#señal-de-shot-j3-pines-4-a-6).
- Abrir la cafetera puede anular su garantía.
- La actualización por WiFi no pide contraseña: cualquiera en tu red puede cargarle un programa. Úsala en una red de confianza.

El proyecto se entrega sin garantía. Lo que construyas y conectes es bajo tu responsabilidad.

## Cómo está organizado

| Archivo | Qué es |
|---------|--------|
| `pascale.ino` | Sensores, shots, WiFi, MQTT e historial |
| `ui.h`, `art.h`, `art3d.h`, `menu.h`, `cup3d.h` | Todo lo que se ve en la pantalla |
| `games.h`, `doom_*.h`, `src/doom/` | Juegos |
| `sound.h`, `touch_keys.h` | Sonidos y botones táctiles |
| `wifi_setup.h`, `wifi_page.h`, `qr.h` | Configuración desde el celular |
| `zenith/` | El programa de la segunda pantalla |
| `simulator/` | Las dos pantallas en el navegador, con una cafetera simulada |
| `preventa/firmware/` | La pantalla compilada a WebAssembly, para ponerla en una página web |
| `pcb_tht/tools/`, `pcb_horizon/tools/`, `case_bascula/*.py`, `case_horizon/case.py` | El PCB y la caja se generan con código |

¿Quieres ayudar? Lee [CONTRIBUTING.md](CONTRIBUTING.md).

## Licencias

- **Programa:** [GPL v3 o posterior](LICENSE). Si repartes una versión modificada, comparte también su código.
- **Circuitos y caja** (`pcb/`, `pcb_tht/`, `pcb_horizon/`, `case/`, `case_bascula/`, `case_horizon/`): [CERN-OHL-S v2](LICENSE-HARDWARE). Igual: puedes
  fabricarlos y venderlos, y los cambios se comparten.
- **Código y tipografías de otros proyectos:** [AVISOS.md](AVISOS.md).

El nombre paSCALE no está incluido en estas licencias: si vendes la tuya, ponle otro. Gaggia, La Marzocco, Loveramics, LilyGo,
Home Assistant y DOOM son marcas de sus dueños. Este proyecto no tiene relación con ellos.
