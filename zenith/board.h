// Pines de cada cubo. Todos traen la misma pantalla: ST7789 de 1.54", 240x240, sin CS y en modo 3 de SPI.
// Fuente: https://github.com/giovi321/smalltv-mod (src/board_*.h), probados por su comunidad.
#pragma once
#if __has_include("cube.h")
#include "cube.h"  // Lo escribe `just zenith`: cuál de los dos cubos con ESP32
#endif

#if defined(ESP8266)            // GeekMagic SmallTV, Ultra y la mayoría de las copias (ESP-12F)
#define ZENITH_BOARD "esp8266"
const int pinClock = 14, pinData = 13, pinDc = 0, pinReset = 2, pinSelect = 15, pinLight = 5, pinPower = -1;
#elif defined(ZENITH_PRO)       // GeekMagic SmallTV Pro (ESP32)
#define ZENITH_BOARD "pro"
const int pinClock = 18, pinData = 23, pinDc = 2, pinReset = 4, pinSelect = -1, pinLight = 25, pinPower = -1;
#elif defined(ZENITH_NMTV)      // NM-TV-154 (ESP32)
#define ZENITH_BOARD "nmtv"
const int pinClock = 14, pinData = 13, pinDc = 2, pinReset = -1, pinSelect = 15, pinLight = 19, pinPower = 21;
#else
#error "Escoge el cubo: just zenith esp8266, just zenith pro o just zenith nmtv"
#endif

const bool swapRedBlue = false;  // Si el verde lima se ve bien pero el azul sale rojo, ponlo en true
