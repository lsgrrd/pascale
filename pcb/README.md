# Carrier PCB para el LilyGo T-Display-S3 AMOLED

PCB de 25.5 × 41.5 mm, 2 capas, que se suelda detrás del LilyGo (lado de componentes contra lado
de componentes) usando sus dos headers de 1×14. Reemplaza los cables soldados en los bordes por
conectores JST-PH e incluye el acondicionamiento de cada señal. Cabe en el case actual (`case/`).

![render](fab/render_3d.png)

## Conectores (JST-PH 2.0 mm vertical, pines de izquierda a derecha con el carrier visto desde atrás)

| Ref | Conector | Pines | GPIO |
|-----|----------|-------|------|
| J4 | HX711 | GND, DT, SCK, 3V3 (mismo orden que el módulo) | DT IO1, SCK IO2 |
| J2 | TEMP DS18B20 | GND, DQ, 3V3 (mismo orden que el TO-92) | IO10 |
| J5 | KEYS (las 2 Cherry MX) | KEY1, GND, KEY2 | KEY1 IO14 (tare), KEY2 IO15 |
| J1 | 5V IN | +5V, GND | VSYS |
| J3 | BREW | GND, +5V, SIG (estilo servo) | IO16 |

La serigrafía de cada conector repite el orden: `HX711: G DT SCK V`, `TEMP: G DQ 3V3`, `KEYS: K1 G K2`,
`5V IN: + G`, `BREW: G 5V S`.

## Circuito

- **Alimentación:** J1 (5 V de la placa USB-C en la bandeja de la báscula), polyfuse de 0.5 A, TVS SMF5.0A,
  Schottky B5819W y a VSYS del LilyGo. El Schottky evita que el USB-C del LilyGo alimente hacia atrás
  la fuente externa. El pin V+ de J3 sale de este mismo riel de 5 V.
- **DS18B20:** pull-up de 4.7 kΩ a 3V3 y un TVS PESD5V0S1BA, porque el cable llega a la caldera.
- **HX711:** alimentado a 3V3, así DT/SCK quedan en niveles del ESP32.
- **Brew:** 1 kΩ, 100 kΩ a GND (sin módulo conectado lee "no brewing") y 1 nF, y luego un buffer
  Schmitt 74LVC1G17 a 3V3, cuya entrada tolera 5 V. Acepta señales de 3.3 V o 5 V. Nivel alto =
  brewing, igual que hoy.
- **Buzzer:** buzzer magnético SMD MLT-8530 a 5 V, low-side con un AO3400A desde IO3 (`tone()`
  funciona igual). R8 (47 Ω, 1206) fija el volumen: menos ohms, más fuerte. El diodo 1N4148WS
  absorbe el pico de la bobina.
- **Teclas:** directas a GND, sin componentes. El firmware usa `INPUT_PULLUP`.

Los pines 3V3 (1, 26, 27), VSYS (12, 13) y GND del LilyGo se unen dentro del módulo. La huella lo
declara con `jumper_pad_groups` para que el DRC no pida unirlos otra vez en el carrier.

## Fabricación (JLCPCB u otro)

- PCB: `fab/ramsden_carrier_gerbers.zip`, 2 capas, 1.6 mm, cualquier color.
- Ensamblado SMT (opcional): `fab/bom_jlcpcb.csv` + `fab/cpl_jlcpcb.csv`, todo en la cara superior.
  Revisa en la vista previa de JLC la rotación del SOT-23, el SOT-23-5 y los diodos. A veces su
  librería gira 90° o 180° respecto a KiCad.
- Los JST son THT: pídelos con el ensamblado o suéldalos a mano.
- Otros: `fab/ramsden_carrier_schematic.pdf` (esquemático), `fab/ramsden_carrier_assembly.pdf`
  (posición de cada componente), renders `fab/render_*.png`.

## Montaje

1. Suelda los SMD y los JST en el carrier.
2. **Corta al ras, por debajo, las patas de los JST** y deja la soldadura baja: quedan a 2.5 mm del
   lado de componentes del LilyGo. Los pines de los conectores se colocaron lejos de la flash, del
   U.FL, del cristal y del LDO. Aun así, pon una capa de cinta Kapton sobre el lado de componentes
   del LilyGo, a la altura de los conectores.
3. Suelda los headers macho al LilyGo con el plástico (2.5 mm) del lado de componentes. Pásalos por
   el carrier con los componentes de ambas placas enfrentados y el USB-C del LilyGo hacia el borde
   marcado `USB-C END` en la cara inferior. El pin cuadrado (3V3) queda arriba a la izquierda,
   junto al conector HX711.
4. Suelda los 28 pines por arriba del carrier y córtalos al ras: el carrier queda casi pegado a la
   placa del stand.

En el case, la abertura de la placa del stand se extendió de `y=15` a `y=12` para que entre el
conector BREW (`case/case.py`, STL/STEP regenerados). Con los plugs puestos queda ~10 mm de
espacio detrás del carrier en ambas variantes del stand; dobla los cables apenas salen del plug.

## Firmware

Los pines no cambian (`pascale.ino`). Lo único nuevo es la segunda tecla en **IO15**, que hoy
no se usa: hay que agregarle `pinMode(15, INPUT_PULLUP)` y una función.

## Regenerar

Todo el proyecto KiCad (esquemático, huellas propias, PCB y ruteo) se genera desde
`tools/design.py` (partes y nets) y `tools/layout.py` (posiciones y pistas):

```
"%LOCALAPPDATA%/Programs/KiCad/10.0/bin/python.exe" tools/build.py
```

El script corre el ERC y el DRC con paridad esquemático↔PCB, y se detiene si encuentra cualquier
error o advertencia. Después exporta todo `fab/`. Si editas el PCB a mano en KiCad, deja de usar el
generador o pasa los cambios a `layout.py`.
