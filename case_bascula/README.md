# Case de la báscula

130 × 160 mm y 31 mm de alto, más las patas de goma. La plataforma flota sobre la celda y no toca la franja de
pantalla y botones, así que tocar un botón no mueve el peso. `just case-ver` lo muestra armado en 3D.

## Con el bracket de metal siempre encima

Está pensado para cargar todo el tiempo un bracket de 500 g con base de 105 × 105 mm. Debajo de la plataforma el cuerpo
es 4 mm más bajo que la franja de la pantalla, y quedan **5 mm libres**. La celda queda a 5.1 mm del piso y solo toca la
base en su extremo fijo.

`just case-flexion` calcula cuánto baja con 1 kg (bracket más taza), recién impreso y con el plástico ya cedido por meses
de carga:

| Carga | Plataforma | Celda |
|-------|------------|-------|
| Al centro | 0.5 mm, luego 1.2 mm | 0.3 mm, luego 0.7 mm |
| 30 mm hacia el frente (el peor caso de la plataforma) | 1.0 mm, luego 2.4 mm | 0.4 mm, luego 0.9 mm |

Es un cálculo con PETG sólido, no una medición. Súmale cerca de 0.5 mm que baja la propia celda.

Usa una celda de **3 kg o más**: con una de 1 kg, el bracket ya ocupa la mitad del rango.

## Imprimir

Los STL ya están orientados y no necesitan soportes. Usa PETG: el calor de la cafetera ablanda el PLA.

| Pieza | Qué es |
|-------|--------|
| `base.stl` | Charola con todos los componentes |
| `tapa.stl` | Franja de pantalla y botones |
| `cubierta.stl` | Cubierta baja que va debajo de la plataforma, con bordes contra derrames |
| `soporte.stl` | Placa con costillas que se atornilla a la celda |
| `plataforma.stl` | Cubierta lisa que va sobre el soporte |
| `reflector.stl` | Caja de luz de dos botones. Imprime **dos, en blanco** |
| `grapas.stl` | Tres grapas que sujetan batería, HX711 y cargador |
| `prueba_tapa.stl`, `prueba_reflector.stl` | Un solo botón, para probar antes que lo demás |

`acrilico.dxf` es para corte láser: acrílico transparente de 2 mm, 129 × 41.2 mm. Cubre toda la franja, protege la
pantalla y se limpia de una pasada. Si usas otro grosor (1 a 3 mm), cambia `ACRYLIC_T` en `case.py`. Lleva cuatro agujeros de 2.4 mm para atornillarlo. No uses acrílico
con película metálica: anula los botones táctiles.

Capa de 0.2 mm, 4 perímetros. Imprime `soporte` y `base` con 6 perímetros y 60 % de relleno o más: de ellas depende que
la plataforma no se venza.

Imprime `tapa` en negro u otro color opaco: los microagujeros son de 1.2 mm y en negro el contorno se ve nítido.

## Prueba primero un botón

1. Imprime `prueba_tapa` en negro y `prueba_reflector` en blanco.
2. Pega la cinta de cobre de 15 × 12 mm en su hueco, con un cable a IO14 del LilyGo por una resistencia de 1 kΩ.
3. Pon un LED ámbar en el agujero del reflector, con 220 Ω entre IO39 y la pata larga, y la corta a GND.
4. Pon encima un pedazo del acrílico y abre `just logs`.

Revisa tres cosas: que los 24 puntos salgan abiertos y parejos, que el toque suba al menos 2 %, y que no cambie cuando
la luz sube o baja. Si los agujeros se cierran al imprimir, sube `DOT_D` en `case.py` a 1.4.

## Tornillos

Todo se arma con una caja surtida de tornillos de máquina M2, M3 y M4, con sus tuercas y rondanas:

| Unión | Tornillo | Cuántos | Entra por | Se sujeta en |
|-------|----------|---------|-----------|--------------|
| Celda a la base (extremo fijo, izquierda) | M4 × 10 con rondana | 2 | abajo | la rosca de la celda |
| Soporte a la celda (extremo libre, derecha) | M4 × 14 con rondana | 2 | arriba | la rosca de la celda |
| Cubierta interior | M3 × 16 | 4 | abajo | tuerca en el hueco de arriba |
| Franja de la pantalla | M3 × 12 | 4 | abajo | tuerca metida en la ranura del poste |
| PCB y reflectores (agujeros del frente) | M3 × 12 | 2 | abajo | el plástico del reflector |
| PCB (agujeros de atrás) | M3 × 8 | 2 | abajo | tuerca sobre el PCB |
| Grapas de batería, HX711 y cargador | M3 × 8 | 6 | arriba | el plástico de los postes |
| Plataforma al soporte | M2 × 12 | 4 | los lados | el plástico del soporte |
| Acrílico | M2 × 8 | 4 | arriba | el plástico de la tapa |

En total: 4 M2 × 8, 4 M2 × 12, 8 M3 × 8, 6 M3 × 12, 4 M3 × 16, 2 M4 × 10, 2 M4 × 14, 10 tuercas M3 y 4 rondanas M4.

**Prueba a mano los M4 en los cuatro agujeros de tu celda antes de armar.** Muchas traen M5 en un extremo, y ahí el M4 baila.
Si te pasa, usa M4 × 20 de lado a lado con una tuerca M4: en el extremo fijo con rondana bajo la cabeza, y en el libre sin ella.
El case ya tiene el espacio.

Donde el tornillo entra al plástico, él mismo hace la rosca: mételo derecho y despacio, y para en cuanto asiente.

## Lo demás

- Conector de panel GX12 de 6 pines con su enchufe, para el arnés de la cafetera. Trae su propia tuerca.
- Interruptor basculante KCD11 (corte de 13.5 × 8.5 mm), que entra a presión.
- 4 patas de goma adhesivas de 10 mm, **de 3 mm de alto**, 2 cinchos para los cables y cinta de cobre para los botones.

## Armar

1. Atornilla la celda a la base por el extremo fijo, a la izquierda. Su flecha debe apuntar hacia abajo.
2. Pon el HW-373 con el USB-C en la pared trasera y atornilla su grapa.
3. Pon la batería y el HX711 en sus huecos y atornilla sus grapas. La de la batería queda con holgura a propósito: no la
   rellenes ni la aprietes. Si el HX711 se mueve, pon un pedacito de espuma bajo la grapa.
4. Suelda seis cables al conector GX12, ponlo en el agujero CAFETERA y llévalos a J3. Los cables cruzan las costillas del
   piso por los pasos de los lados: amárralos a su puente con un cincho, para que nada roce la celda ni el soporte.
5. Pon el PCB con los dos M3 × 8 de atrás y sus tuercas. Asienta los reflectores sobre el PCB, con los LEDs en sus agujeros y
   las muescas hacia las paredes, y atorníllalos desde abajo. Enchufa el LilyGo.
6. Pon las cuatro tuercas en la cubierta y atorníllala desde abajo, con un dedo sobre cada tuerca al empezar.
7. Pega un cuadro de cobre de 15 × 12 mm en cada hueco interior de la tapa, sin tapar los microagujeros. Suelda un cable a cada
   uno, sácalo por la muesca del reflector y llévalo a J5, separado de los demás.
8. Mete una tuerca M3 en la ranura de cada poste de la tapa, baja la franja y atorníllala desde abajo.
9. Rellena los símbolos grabados con pintura blanca, limpia la pantalla y atornilla el acrílico, apenas hasta que asiente: si
   aprietas de más, se raja. Debe quedar pegado a la tapa, porque el aire les quita sensibilidad a los botones.
10. Atornilla el soporte a la celda, pon la plataforma encima y mete los cuatro M2 × 12 por los lados.
11. Pon el bracket al centro. Pasa una hoja de papel doblada por todo el espacio bajo la plataforma: no debe atorarse.

## Antes de imprimir todo

Mide tu HW-373 (hueco de 29 × 18.5 mm), tu HX711 (38.5 × 23.5 mm), tu celda (agujeros a 5 y 20 mm de cada extremo)
y tu conector GX12 (agujero de 12.6 mm, tuerca de 15 mm, 24 mm hacia adentro).
Si algo cambia, edita las medidas al inicio de `case.py` y corre `just case`: revisa que nada choque antes de exportar.

## Patas para la Gaggia Classic Pro

`gaggia.html` (con `just case-ver`) junta todo: la máquina, el bracket, la báscula con su pantalla y sus luces, el PCB y
el arnés. Ahí puedes sacar la báscula o desarmarla por piezas. `just gaggia` regenera el case y las patas, y revisa que
nada choque, ni con la plataforma doblada por el peso.

El portafiltro de bola está a 50° del frente (`HANDLE_ANGLE`) y la lanceta, de lado. El arnés sale por atrás de la báscula
y sube por detrás de la máquina; dónde entra (`CABLE_UP`) es un supuesto: decídelo en la tuya.

La máquina queda a **40 mm de la mesa**: 5 mm libres sobre la base del bracket. En total mide 411 mm.

El bracket va **recortado 25 mm** (de 98 a 73 mm libres por dentro), para que su placa quede a 8 mm de la charola. Para
la taza quedan 90 mm con portafiltro sin fondo y 65 mm con el original. Sin recortarlo serían 65 y 40 mm.

1. Con la máquina ya en sus patas y el bracket sobre la báscula, mide de la placa a la charola. Recorta esa distancia
   menos 8 mm; los 25 mm salen de medidas tomadas de fotos.
2. Corta esa cantidad del borde de abajo de la lámina del frente y lima el filo. Las ranuras quedan abiertas por abajo.
3. En la pieza de la base, haz los dos agujeros de los tornillos moleteados esa misma cantidad más abajo. Si esa pieza
   sobresale por arriba, recórtala también.

`pata.stl` es un cilindro de 30 mm de diámetro y 34 mm de alto; haz **4**. Puede ser PETG (6 perímetros, 60 % de relleno
o más, sin soportes) o torneado en acero o aluminio con `pata.step`. Abajo lleva una goma adhesiva de 25 × 3 mm. Las gomas
de la máquina entran en la copa de arriba y no hay que perforar nada.

**La máquina está dibujada a partir de fotos, con un error de unos 5 mm.** Antes de imprimir, mide esto en la tuya,
corrígelo al inicio de `gaggia.py` y corre `just gaggia`:

- Gomas: diámetro (22), alto (8), distancia entre centros a lo ancho (171) y del frente de la charola a cada una
  (17.5 y 211).
- De la parte de abajo de la máquina al borde de la charola (58), y del frente de la charola al tanque (141).
- El tubo de desagüe de la izquierda: pasa a unos 5 mm de la placa del bracket. Si la toca, altera el peso. Por eso el
  bracket va 8 mm a la derecha.

Para levantar o mover la máquina, vacía el tanque y desconéctala. Antes de usarla, comprueba que no se tambalee al
apretar el portafiltro.
