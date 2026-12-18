# PCB THT de la báscula

PCB de 90 × 53 mm, 2 capas, todo THT para soldar en casa. El LilyGo T-Display-S3 AMOLED se enchufa encima
con la pantalla hacia arriba. Va dentro del case de `case_bascula/`.

![PCB](fab/render_top.png)

## Pedirlo

Sube `fab/bascula_tht_gerbers.zip` a PCBWay o JLCPCB con las opciones normales: 2 capas, 1.6 mm, cobre de 1 oz,
cualquier color. No pidas ensamblado. Los componentes están en `fab/lista_de_compras.csv` y el circuito en
`fab/esquematico.pdf`.

## Conectores (JST-XH 2.5 mm, pines de izquierda a derecha)

| Ref | Va a | Pines | GPIO |
|-----|------|-------|------|
| J4 | HX711 | G, DT, SCK, 3V3 | DT IO1, SCK IO2 |
| J3 | Arnés a la cafetera | G, DQ, 3V3 (termómetro) y V, S, G (shot) | DQ IO10, S IO16 |
| J5 | Cintas de cobre | −, MODO, +, TARA | IO11, IO12, IO13, IO14 |
| J2 | Interruptor de encendido | 2 hilos, sin polaridad | |
| J1 | HW-373 | IN+, OUT+, OUT− | |
| J7 | Conector BAT del LilyGo (opcional) | +, − | IO4 lee la batería |

Cada par de conectores iguales hay que marcarlo: J4 con J5 (4 pines) y J2 con J7 (2 pines). No los cruces.

## Arnés a la cafetera

Una sola salida atrás de la báscula: un conector de panel GX12 de 6 pines. Adentro, seis cables cortos a J3. Afuera, el
arnés se divide en dos ramas de tres hilos, cada una con su propia tierra, así que no hay que empalmar nada.

| Pin GX12 y J3 | Señal | Rama |
|---------------|-------|------|
| 1 | GND | Termómetro, negro |
| 2 | DQ | Termómetro, amarillo |
| 3 | 3V3 | Termómetro, rojo |
| 4 | V | Shot |
| 5 | S | Shot |
| 6 | GND | Shot |

Los colores son los habituales del DS18B20; confírmalos con el tuyo. Apaga la báscula antes de desconectar el
arnés: los pines del conector de panel quedan expuestos con 3.3 V. Usa cable que aguante calor cerca de la caldera.

## Luces de los botones

D5 a D8 son LEDs ámbar difusos de 3 mm, uno debajo de cada botón: − en IO42, modo en IO41, + en IO40 y tara en IO39.
Usa ámbar, naranja, amarillo o rojo (cerca de 2 V). **Los blancos y azules no sirven aquí**: piden unos 3 V y con los
3.3 V del pin quedarían débiles y disparejos. Cada uno gasta unos 5 mA a todo brillo, y mucho menos en reposo.

Suéldalos pegados al PCB y derechos, para que entren en el reflector. La pata corta va en el pad cuadrado.

## Alimentación

```
USB-C → HW-373 ─ IN+  ─────────────── D2 ─┐
              └─ OUT+ ─ interruptor ─ D1 ─┴─ VSYS del LilyGo
              └─ B+ / B− ─ batería
```

Con USB conectado, la báscula usa los 5 V del USB y la batería solo se carga. Sin USB, pasa sola a la batería.
El interruptor corta solo la batería: con USB conectado la báscula siempre está encendida.

- La batería se suelda a **B+ y B−** del HW-373. **Mide la polaridad con multímetro antes de soldar**; el color
  de los cables no siempre es confiable.
- IN+ es el pad junto al USB-C del HW-373. Búscalo con multímetro: debe dar 5 V contra OUT− con el USB conectado.
- El HW-373 suele venir a 1 A, casi 1C para una batería de 1100 mAh. Para cuidarla, cambia su resistencia PROG
  de 1.2 kΩ (marcada `122`) por una de 2.4 kΩ: baja a unos 0.5 A.
- Con J7 conectado, no uses a la vez el USB del LilyGo y el del HW-373: los dos cargarían la batería. Revisa la
  polaridad del cable de J7; el conector del LilyGo es de 1.25 mm y va marcado + y −.

## Señal de shot (J3, pines 4 a 6)

Nivel alto = extrayendo, como en el firmware actual. El jumper JP1 elige qué sale por V: 3V3 o SYS (4.7 V con USB,
3.2 a 4 V con batería).

- Módulo detector: G, V y S a sus tres pines. Pon JP1 según el voltaje que pida.
- Contacto seco (un interruptor sin voltaje): entre V y S, con JP1 en 3V3.

**Nunca conectes aquí un cable con 110/220 V.** El botón de muchas cafeteras maneja voltaje de red. En ese caso usa
un módulo detector aislado (optoacoplador o relevador) montado fuera de la báscula.

## Armado

1. Suelda primero lo más bajo: resistencias y diodos. La banda del diodo va hacia el pad cuadrado.
2. Después los cerámicos, las tiras hembra, el transistor, los conectores, los electrolíticos y el buzzer.
3. Para que las tiras queden derechas, enchúfalas en el LilyGo con sus pines y suelda todo junto.
4. Recorta las puntas por debajo a 2 mm o menos.
5. Antes de poner el LilyGo, conecta el USB y mide VSYS contra GND: unos 4.7 V. Mide 3V3 contra GND: no debe
   haber corto.

El LilyGo lleva los pines macho del lado de los componentes. Va con la antena a la izquierda y el USB-C a la
derecha; con una orientación al revés se quema. Si la imagen sale de cabeza, cambia `lcd_setRotation(3)` por
`lcd_setRotation(1)` en el firmware.

## Firmware

HX711, temperatura, shot y buzzer usan los mismos pines de siempre. Para los botones táctiles, agrega esto a tu `env.h`
antes de compilar para este PCB:

```c
#define touchButtons true
```

Las luces se controlan solas: tenues en los botones que sirven en esa pantalla, a todo brillo en el que tocas y
apagadas con la pantalla en reposo. `#define touchGlow 40` cambia el brillo tenue, de 0 a 255.

Sin `touchButtons`, IO14 sigue siendo el botón de tara a GND de la báscula anterior.

| Botón | Toque | Sostener |
|-------|-------|----------|
| − y + | Principal: ratio. Historial: más viejo, más nuevo. Consumo: tarifa, unidad. Menú: recorrer | Recorre la lista |
| modo | Siguiente pantalla; en un menú, regresar | Ir a la principal |
| tara | Tara; en un menú, aceptar | Fijar la dosis con lo que pesa |

El primer toque con la pantalla en reposo solo la despierta.

**Ajusta la sensibilidad antes de pegar el acrílico.** Ponlo encima sin pegar, conecta el USB del LilyGo y corre
`just logs`: al acercar el dedo dice cuánto sube cada botón. Un toque normal debería subir al menos el doble de
`touchThreshold` (1.0 %). Si sube menos, baja ese valor en `env.h`; si se activan solos, súbelo.

`just test-tactil` prueba la lógica con lecturas simuladas.

## Cambiar el diseño

`just pcb` regenera todo desde `tools/design.py` (partes, conexiones y posiciones), rutea, corre ERC y DRC, y se
detiene ante cualquier aviso. Si editas el PCB a mano en KiCad, ese comando borra tus cambios.
