# Case de paSCALE Horizon

Mide 130 × 160 mm y 31 mm de alto, más las patas, igual que Nadir. Todo lo que está detrás de la franja es de Nadir:
la celda, la plataforma flotante, la cubierta, las bolsas de la batería y del HX711 y la pared de atrás. Eso vale
también para el cálculo de flexión y los límites de carga de `case_bascula/README.md`.

En la franja de adelante cambian tres cosas:

- **Ventana abierta:** se toca directo el vidrio de la LilyGo T-Display-S3-Long, sin acrílico. A través del acrílico
  el táctil de la pantalla no funciona.
- **Vidrio un poco hundido:** queda 0.8 mm bajo la superficie, con la orilla de la ventana biselada para que el dedo
  llegue al borde.
- **Ledges en las puntas:** dos bordes pasan 1.2 mm sobre el marco negro del vidrio y lo sujetan desde arriba.

Desde abajo, el LilyGo descansa en cuatro pilares de la base, que lo toman de las puntas de su placa. Llega al PCB por
un cable plano (ver `pcb_horizon/README.md`).

`just case-horizon-ver` lo muestra armado en 3D (http://localhost:8767/viewer.html).

## Antes de imprimir

Las medidas de la Long salen del modelo 3D de LilyGO, no de una placa medida. Con la placa en mano, revisa:

1. **Del fondo de su placa a la cara del vidrio:** según el modelo, 4.8 mm. De ahí salen la altura de los ganchos y la
   de los ledges.
2. **Que los ledges no tapen pixeles.** El marco negro del vidrio mide 2.8 mm en cada punta si la imagen va centrada.
   Si en una punta es más angosto, baja `LEDGE_IN` en `case.py`.
3. **Que no haya componentes en la orilla de las puntas de su placa.** Los ganchos entran 0.8 mm bajo ella.
4. **Dónde queda el conector de batería** (JST-GH, por detrás) y por dónde sale su cable.

Si algo cambia, ajusta las constantes de arriba de `case.py` y corre `just case-horizon`.

## Imprimir

Los STL ya están orientados y no necesitan soportes. Usa PETG: el calor de la cafetera ablanda el PLA.

| Pieza | Qué es |
|-------|--------|
| `base.stl` | Charola de Nadir, más los cuatro pilares del LilyGo |
| `tapa.stl` | Franja con la ventana de la pantalla. Imprímela en negro |
| `cubierta.stl` | Cubierta baja bajo la plataforma, igual a la de Nadir |
| `soporte.stl` | Placa con costillas que se atornilla a la celda, igual a la de Nadir |
| `plataforma.stl` | Cubierta lisa sobre el soporte, igual a la de Nadir |
| `grapas.stl` | Tres grapas: batería, HX711 y HW-373 |

Capa de 0.2 mm, 4 perímetros. Imprime `soporte` y `base` con 6 perímetros y 60 % de relleno o más.

## Armado

1. Atornilla la celda, el PCB, los módulos y sus grapas como en Nadir.
2. Pon el interruptor del LilyGo en ON: dentro del case ya no se alcanza.
3. Conecta al LilyGo el cable plano y el de su batería. Revisa el cable plano antes de conectarlo al PCB (ver
   `pcb_horizon/README.md`).
4. Baja el LilyGo entre los cuatro pilares, con la pantalla hacia arriba y el USB-C a la derecha, hasta que su placa
   asiente en los ganchos.
5. Pon la tapa: el vidrio entra en su hueco y los ledges lo sujetan.

## Tornillos

Los mismos que en Nadir, sin los M2 × 8 del acrílico. Los dos agujeros del frente del PCB llevan M3 × 8 con tuerca,
como los de atrás, porque aquí no hay reflectores.

| Unión | Tornillo | Cuántos | Entra por | Se sujeta en |
|-------|----------|---------|-----------|--------------|
| Celda a la base (extremo fijo, izquierda) | M4 × 10 con rondana | 2 | abajo | la rosca de la celda |
| Soporte a la celda (extremo libre, derecha) | M4 × 14 con rondana | 2 | arriba | la rosca de la celda |
| Cubierta interior | M3 × 16 | 4 | abajo | tuerca en el hueco de arriba |
| Franja de la pantalla | M3 × 12 | 4 | abajo | tuerca metida en la ranura del poste |
| PCB | M3 × 8 | 4 | abajo | tuerca sobre el PCB |
| Grapas de batería, HX711 y cargador | M3 × 8 | 6 | arriba | el plástico de los postes |
| Plataforma al soporte | M2 × 12 | 4 | los lados | el plástico del soporte |

En total: 4 M2 × 12, 10 M3 × 8, 4 M3 × 12, 4 M3 × 16, 2 M4 × 10, 2 M4 × 14, 12 tuercas M3 y 4 rondanas M4.

La advertencia de Nadir sobre las celdas con rosca M5 aplica igual.
