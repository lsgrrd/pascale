# PCB de paSCALE Horizon

PCB de 90 × 53 mm, 2 capas, todo THT para soldar en casa. Va en el mismo lugar y con los mismos cuatro agujeros que
el de Nadir, dentro del case de `case_horizon/`.

![PCB](fab/render_top.png)

La LilyGo T-Display-S3-Long no se enchufa encima: va 14 mm más arriba, bajo la ventana de la tapa, y llega aquí por un
cable plano. Su conector es un 2 × 15 macho de 1.27 mm, por detrás. Encima del PCB no quedaría altura para los conectores.

**Todo esto sale del esquemático y del modelo 3D que publica LilyGO, no de una placa medida.** Antes de mandar a
fabricar, confírmalo con la placa en mano: que traiga el conector 2 × 15 soldado y qué chip táctil trae.

## Pedirlo

Sube `fab/horizon_gerbers.zip` a PCBWay o JLCPCB con las opciones normales: 2 capas, 1.6 mm, cobre de 1 oz,
cualquier color. No pidas ensamblado. Los componentes están en `fab/lista_de_compras.csv` y el circuito en
`fab/esquematico.pdf`.

## Conectores (JST-XH 2.5 mm, pines de izquierda a derecha)

| Ref | Va a | Pines | GPIO |
|-----|------|-------|------|
| J8 | LilyGo, por el cable plano | 2 × 15 de 1.27 mm, pin 1 con pin 1 | |
| J4 | HX711 | G, DT, SCK, 3V3 | DT IO5, SCK IO4 |
| J3 | Arnés a la cafetera | G, DQ, 3V3 (termómetro) y V, S, G (shot) | DQ IO6, S IO7 |
| J9 | Batería | +, − | |
| J2 | Interruptor de encendido | 2 hilos, sin polaridad | |
| J7 | Conector de batería del LilyGo (JST-GH 1.25 mm) | +, − | IO2 lee la batería |
| J1 | HW-373, solo su USB-C | IN+, IN− | |

El buzzer va en IO8. Los conectores de 2 pines son iguales: márcalos antes de armar para no cruzarlos.

El arnés a la cafetera es el de Nadir, con los mismos 6 pines y el mismo GX12 (ver `pcb_tht/README.md`).

## Cable plano al LilyGo

- 4 cm de cable plano de 1.27 mm, 30 hilos.
- Dos conectores IDC hembra 2 × 15 de 1.27 mm. Su tamaño es como el de los conectores SWD de 10 pines, pero más largos.

Crimpa un conector en cada punta, a 3 cm de centro a centro, con una prensa o un tornillo de banco. El hilo rojo es el
pin 1 en las dos puntas. En el LilyGo, el pin 1 es el extremo del conector que queda más lejos del USB-C.

Ya armado:
- El conector del LilyGo queda con los contactos hacia arriba y el cable sale por debajo, hacia atrás.
- El de J8 queda con los contactos hacia abajo y el cable llega por encima, desde adelante.

**Antes de conectar el LilyGo, revisa el cable.** Ponlo solo en J8 y busca con el multímetro en modo continuidad:

1. El contacto del conector libre que irá al **pin 30**: la esquina del lado del USB-C, en la fila de adelante. Debe
   sonar con el pin 3V3 de J4.
2. El contacto del **pin 29**, junto a él en la otra fila. Debe sonar con el pin 3 de JP1 (marcado USB).

Si suenan al revés, las filas quedaron cruzadas: el 3V3 del LilyGo quedaría contra los 5 V del USB. Vuelve a crimpar
uno de los dos conectores girado. La cara de abajo del PCB tiene el recordatorio.

## Alimentación

```
USB-C → HW-373 ─ IN+ ─ D1 ─ VBUS del LilyGo (cargador SY6970)
batería ─ J9 ─ interruptor (J2) ─ J7 ─ conector de batería del LilyGo
```

La Long trae su propio cargador, así que el HW-373 solo pone el USB-C en la pared de atrás:

- Usa sus pads IN+ e IN−, junto al USB-C. **No conectes nada a B+, B−, OUT+ ni OUT−.**
- IN− es la tierra del USB. OUT− no sirve: queda suelto mientras no haya batería en B+.
- Mide con el USB conectado: IN+ contra IN− debe dar 5 V.

El LilyGo limita la entrada a 0.53 A, y D1 evita que su propio USB-C alimente al HW-373.

Si no hay USB, la báscula corre con la batería. El interruptor de la pared corta solo la batería: con USB conectado, la
báscula siempre está encendida.

- **Deja en ON el interruptor del LilyGo:** dentro del case ya no se alcanza.
- Para el cable de J7 compra un conector JST-GH de 1.25 mm y 2 pines con cable, y ponle un JST-XH en la otra punta.
- Según el esquemático, el pin 1 del conector del LilyGo es el + (va a su protección y a su interruptor). **Mide la
  polaridad antes de conectar**: los cables de colores no son confiables.

## Señal de shot (J3, pines 4 a 6)

Nivel alto = extrayendo, como en Nadir. JP1 elige qué sale por V:
- **3V3**, siempre.
- **USB**: 5 V, pero solo con el USB conectado.

- Módulo detector: G, V y S a sus tres pines.
- Contacto seco: entre V y S, con JP1 en 3V3.

**Nunca conectes aquí un cable con 110/220 V.** Usa un módulo detector aislado, montado fuera de la báscula.

## Buzzer

Buzzer magnético pasivo de 12 mm, 3 V. Va a 3V3 porque con batería no hay 5 V. R6 (22 Ω) fija el volumen: menos ohms,
más fuerte.

## Armado

1. Suelda primero lo más bajo: resistencias y diodos. La banda del diodo va hacia el pad cuadrado.
2. Luego J8, los cerámicos, el transistor, los conectores, JP1, el electrolítico y el buzzer.
3. J8 tiene pines a 1.27 mm: usa punta fina y poca soldadura, y revisa con lupa que no haya puentes.
4. Recorta las puntas por debajo a 2 mm o menos.
5. Antes de conectar el cable plano, conecta el USB y mide JP1 pin 3 (USB) contra GND: unos 4.7 V.

## Firmware

Aún no hay firmware para la placa real. Estos son los pines que usará:

| Qué | GPIO |
|-----|------|
| HX711 | DT IO5, SCK IO4 |
| DS18B20 | IO6 |
| Shot | IO7 |
| Buzzer | IO8 |
| Batería (del LilyGo) | IO2 |
| Pantalla QSPI | CS 12, SCK 17, D0 13, D1 18, D2 21, D3 14, RST 16, luz 1 |
| Táctil y cargador (I2C) | SDA 15, SCL 10, INT 11 |

Quedan libres IO3, IO9, IO38 a IO42, IO47, IO48, TX y RX. Evita IO45 e IO46: deciden cómo arranca el ESP32.

## Cambiar el diseño

`just pcb-horizon` regenera todo desde `tools/design.py` (partes, conexiones y posiciones). También rutea y corre ERC y
DRC, y se detiene ante cualquier aviso. Después corre `just case-horizon`: usa el modelo 3D del PCB para revisar que
todo quepa en el case. Si editas el PCB a mano en KiCad, `just pcb-horizon` borra tus cambios.
