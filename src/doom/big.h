// Añadido para la báscula. El DOOM original declara ~240 KB de tablas fijas, que aquí le quitarían
// la memoria rápida al WiFi aunque nunca se juegue. Cada tabla grande es un puntero que se llena al
// abrir el juego con doomBigAlloc() (port.c); las que traen valores se copian desde la flash.
#ifndef DOOM_BIG_H
#define DOOM_BIG_H

#include <stddef.h>

// Arduino compila para ahorrar espacio; aquí importa más la velocidad
#ifdef ESP_PLATFORM
#pragma GCC optimize ("O2", "no-strict-aliasing")
#endif

typedef struct doom_big_s
{
    void **at;
    const void *rom;
    size_t size;
    struct doom_big_s *next;
} doom_big_t;

extern doom_big_t *doomBigs;

#define DOOM_BIG_ROM(pointer, original) \
    static void __attribute__((constructor)) pointer##_add(void) \
    { \
        static doom_big_t big; \
        big.at = (void **) &pointer; \
        big.rom = original; \
        big.size = sizeof(*pointer); \
        big.next = doomBigs; \
        doomBigs = &big; \
    }
#define DOOM_BIG(pointer) DOOM_BIG_ROM(pointer, NULL)

#endif
