# paSCALE Zenith

El programa de la mini pantalla. Muestra lo que pesa la [paSCALE Nadir](../README.md): peso, meta, tiempo y
temperatura, y se pone verde lima cuando toca cortar. Lo recibe por radio (ESP-NOW), diez veces por segundo. No entra
al WiFi de la casa ni guarda claves.

Para verla sin tener el cubo, `just sim` la muestra junto a la báscula, y `just test-zenith` prueba el enlace y guarda
cada pantalla en `build/zenith`.

## El cubo

Es un cubo de 35 × 40 × 45 mm con pantalla de 1.54" (ST7789, 240 × 240) que se vende como GeekMagic SmallTV, y con
otros nombres. Por fuera todos son iguales; por dentro traen chips distintos, y cada uno lleva su archivo:

| Cubo | Chip | Comando | Estado |
|------|------|---------|--------|
| SmallTV, SmallTV Ultra y la mayoría de las copias | ESP8266 (ESP-12F) | `just zenith esp8266` | Compila; sin probar en un cubo |
| SmallTV Pro | ESP32 | `just zenith pro` | Compila; sin probar en un cubo |
| NM-TV-154 | ESP32 | `just zenith nmtv` | Compila; sin probar en un cubo |
| Copias con ESP32-C2 (ESP8684) | ESP32-C2 | No hay | El core de Arduino no trae ese chip |

Los pines salen de [smalltv-mod](https://github.com/giovi321/smalltv-mod), que los tiene probados en cada cubo. Están
en [`board.h`](board.h). Antes de comprar varios, pide uno y confirma qué chip trae.

`just zenith esp8266` necesita el core de ESP8266, que pesa unos 350 MB:

```bash
just install-zenith
```

## Cargarlo la primera vez

El archivo queda en `build/zenith-CUBO.bin`.

- **Por WiFi, sin abrirlo.** El programa de fábrica tiene una página para actualizar: conecta el cubo a tu red como dice
  su instructivo, abre `http://SU-IP/update` y sube el archivo. En el Ultra y el Pro esa página solo acepta archivos del
  fabricante: [smalltv-mod explica cómo pasar](https://giovi321.github.io/smalltv-mod/getting-started/hardware/).
- **Por USB**, si tu cubo trae convertidor (CH340). Con el cubo conectado: `arduino-cli upload`.

El programa de fábrica no se puede recuperar si no lo respaldaste antes.

## Enlazarla

1. Conecta la Zenith. Dice «sin enlazar».
2. En la Nadir abre el menú, ve a **zenith** y presiona **enlazar**. Tienes un minuto.
3. La Zenith dice «enlazada» y la Nadir suena.

Desde ahí solo escucha a esa Nadir, aunque haya otra cerca. Encuentra sola el canal del WiFi, también si el router lo
cambia. Si la Nadir no aparece en dos minutos, apaga la pantalla; se prende cuando vuelve.

## Actualizarla o cambiarla de Nadir

Conéctala y desconéctala tres veces seguidas, con menos de cinco segundos encendida cada vez. Abre su propia red,
`pascale-zenith`, con una clave que solo se ve en su pantalla. Entra desde el celular a `192.168.4.1`: ahí subes el
archivo nuevo o eliges «Olvidar la Nadir». Se cierra sola a los diez minutos.

## Lo que hay que saber

- Los datos viajan sin cifrar: alguien cerca, con el equipo adecuado, puede ver cuánto pesa tu café. La Zenith no
  recibe órdenes por radio; solo muestra.
- Una Nadir puede tener varias Zenith.
- La Nadir sin WiFi también transmite, en el canal 1.

## Archivos

| Archivo | Qué es |
|---------|--------|
| `zenith.ino` | Radio, pantalla, memoria y actualización |
| `receiver.h` | A qué Nadir escucha, en qué canal y qué tan viejo es el último dato |
| `face.h` | Lo que se ve. Lo usan también el simulador y la página |
| `face_fonts.h` | Tipografías, generadas con `just fonts` |
| `board.h` | Pines de cada cubo |
| `../pascale_link.h` | El mensaje. `just zenith` lo copia junto al programa |
