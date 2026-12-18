// DOOM para la báscula: lo único que ve el resto del programa. Ver README.md
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { DOOM_LEFT = 1, DOOM_RIGHT = 2, DOOM_WALK = 4, DOOM_RUN = 8, DOOM_FIRE = 16, DOOM_USE = 32 };
enum { DOOM_W = 320, DOOM_H = 200, DOOM_TICS = 35 };  // 35 pasos por segundo

// Las dos devuelven false si el motor falló; ya no se puede volver a usar hasta reiniciar
bool doomStart(const char *wadPath);
bool doomStep(int tics, int keys);  // Avanza y dibuja un cuadro en doomScreen

extern uint8_t *doomScreen;         // DOOM_W x DOOM_H, índices de doomPalette
extern uint16_t doomPalette[256];   // RGB565 con los bytes al revés, como los pide la pantalla
extern char doomError[80];

// Las pone quien usa el motor
void doomSound(const uint8_t *notes, int count, int loud);  // Notas del altavoz de PC, 140 por segundo; loud: %
void doomYield(void);                                       // Se llama seguido mientras carga

#ifdef __cplusplus
}
#endif
