# DOOM en la báscula

Motor de DOOM (id Software, 1993) tomado de [doomgeneric](https://github.com/ozkl/doomgeneric),
commit `e257a09`, que viene de Chocolate Doom. Licencia GPL-2.0 (`LICENSE`): si repartes el
firmware compilado, tienes que ofrecer también el código fuente completo.

Los datos del juego (`doom1.wad` 1.9, el episodio gratuito) no están en el repositorio: `just doom-wad`.

## Qué cambió respecto al original

- `port.h`, `port.c`: nuevos. Memoria, reloj, pantalla, teclas y sonido. Reemplazan a `i_*.c`,
  `m_config.c`, `statdump.c`, `dummy.c` y `doomgeneric.c`.
- `big.h`: nuevo. Las tablas grandes se piden a la PSRAM al abrir el juego, en vez de ocupar RAM
  rápida siempre. Se nota en las líneas `DOOM_BIG(...)`.
- `d_main.c`: la cortina que se derrite avanza un paso por cuadro; antes esperaba al reloj adentro.
- `s_sound.c`: un solo canal a todo volumen. Suenan los efectos para el altavoz de PC (`DP*`).
- `r_draw.c`, `d_net.c`, `w_file_stdc.c`, `p_switch.c`, `p_spec.c`: ajustes de memoria y lectura.
- No hay música, partidas guardadas, red ni archivo de configuración.

Los controles y la pantalla están en `doom_game.h`; la tarea y la recepción del WAD, en `doom_task.h`.
