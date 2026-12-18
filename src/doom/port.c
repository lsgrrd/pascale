// Lo que el motor le pide a la máquina: memoria, reloj, pantalla, teclas y sonido.
// Reemplaza a i_video, i_input, i_system, i_timer, i_sound, i_joystick, m_config, statdump y dummy.
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif

#include "port.h"
#include "d_event.h"
#include "d_loop.h"
#include "d_main.h"
#include "doomkeys.h"
#include "doomstat.h"
#include "g_game.h"
#include "i_joystick.h"
#include "i_sound.h"
#include "i_swap.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_config.h"
#include "s_sound.h"
#include "sounds.h"
#include "statdump.h"
#include "v_video.h"
#include "w_wad.h"
#include "z_zone.h"

extern boolean singletics, doomWiping;
extern int doomWipeTics, finalestage;
extern gamestate_t wipegamestate;
void D_DoomMain(void);
void D_Display(void);

uint8_t *doomScreen;
uint16_t doomPalette[256];
char doomError[80];
doom_big_t *doomBigs;

static jmp_buf escape;
static int clockTics;       // El único reloj del motor: si nadie juega, no avanza
static int heldKeys, sentKeys;
static int soundUntil;

// ---------------------------------------------------------------- Memoria
static void *doomAlloc(size_t size)
{
#ifdef ESP_PLATFORM
    return heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM);
#else
    return calloc(1, size);
#endif
}

static void doomBigAlloc(void)
{
    for (doom_big_t *big = doomBigs; big; big = big->next)
    {
        *big->at = doomAlloc(big->size);
        if (!*big->at) I_Error("Sin memoria para las tablas");
        if (big->rom) memcpy(*big->at, big->rom, big->size);
    }
    // Las copiadas de la flash se apuntan entre ellas
    for (int i = 0; i < NUMSFX; i++)
        if (S_sfx[i].link) S_sfx[i].link = &S_sfx[sfx_pistol];
}

byte *I_ZoneBase(int *size)
{
    *size = (sizeof(void *) == 8 ? 8 : 4) * 1024 * 1024;
    byte *zone = doomAlloc(*size);
    if (!zone) I_Error("Sin memoria para el juego");
    return zone;
}

// ---------------------------------------------------------------- Sistema
void I_Error(char *error, ...)
{
    va_list args;
    va_start(args, error);
    vsnprintf(doomError, sizeof(doomError), error, args);
    va_end(args);
    longjmp(escape, 1);
}

void I_Quit(void) { I_Error("Fin"); }
void I_AtExit(atexit_func_t func, boolean run_on_error) {}
void I_Tactile(int on, int off, int total) {}
void I_PrintBanner(char *msg) {}
void I_PrintDivider(void) {}
void I_PrintStartupBanner(char *description) {}
boolean I_ConsoleStdout(void) { return false; }
boolean I_GetMemoryValue(unsigned int offset, void *value, int size) { return false; }
void I_Endoom(byte *data) {}

int I_GetTime(void) { return clockTics; }
int I_GetTimeMS(void) { return clockTics * 1000 / TICRATE; }
void I_Sleep(int ms) { clockTics++; }  // Nadie espera de verdad aquí dentro
void I_WaitVBL(int count) {}
void I_InitTimer(void) {}

// ---------------------------------------------------------------- Pantalla
byte *I_VideoBuffer;
boolean screenvisible = true, screensaver_mode = false;
int usemouse = 0, mouse_threshold = 0, vanilla_keyboard_mapping = 1;
float mouse_acceleration = 1;
int usegamma = 1;  // Los cuartos oscuros de DOOM casi no se ven en una pantalla tan chica

void I_InitGraphics(void)
{
    I_VideoBuffer = doomScreen = Z_Malloc(SCREENWIDTH * SCREENHEIGHT, PU_STATIC, NULL);
    memset(doomScreen, 0, SCREENWIDTH * SCREENHEIGHT);
}

void I_SetPalette(byte *palette)
{
    for (int i = 0; i < 256; i++, palette += 3)
    {
        int r = gammatable[usegamma][palette[0]], g = gammatable[usegamma][palette[1]], b = gammatable[usegamma][palette[2]];
        uint16_t color = (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3;
        doomPalette[i] = color >> 8 | color << 8;
    }
}

int I_GetPaletteIndex(int r, int g, int b) { return 0; }
void I_ReadScreen(byte *out) { memcpy(out, I_VideoBuffer, SCREENWIDTH * SCREENHEIGHT); }
void I_BeginRead(void) { doomYield(); }
void I_EndRead(void) {}
void I_FinishUpdate(void) {}
void I_UpdateNoBlit(void) {}
void I_StartFrame(void) {}
void I_SetWindowTitle(char *title) {}
void I_CheckIsScreensaver(void) {}
void I_SetGrabMouseCallback(grabmouse_callback_t func) {}
void I_DisplayFPSDots(boolean on) {}
void I_GraphicsCheckCommandLine(void) {}
void I_EnableLoadingDisk(void) {}
void I_BindVideoVariables(void) {}
void I_InitJoystick(void) {}
void I_BindJoystickVariables(void) {}

// ---------------------------------------------------------------- Teclas
void I_StartTic(void)
{
    const int keys[] = {KEY_LEFTARROW, KEY_RIGHTARROW, KEY_UPARROW, KEY_RSHIFT, KEY_FIRE, KEY_USE};
    int want = heldKeys;
    // Muerto, el mismo botón de disparar revive
    if (gamestate == GS_LEVEL && players[consoleplayer].playerstate == PST_DEAD && (want & DOOM_FIRE)) want |= DOOM_USE;
    for (int i = 0; i < 6; i++)
    {
        if (!((want ^ sentKeys) >> i & 1)) continue;
        event_t event = {want >> i & 1 ? ev_keydown : ev_keyup, keys[i]};
        D_PostEvent(&event);
    }
    sentKeys = want;
}

// ---------------------------------------------------------------- Sonido
// El WAD trae cada efecto también para el altavoz de las PC de 1993 (DPPISTOL, DPDOROPN...):
// una sola voz, justo lo que hay aquí
int snd_sfxdevice = SNDDEVICE_PCSPEAKER, snd_musicdevice = SNDDEVICE_NONE;
int snd_samplerate, snd_cachesize, snd_maxslicetime_ms;
char *snd_musiccmd = "";

void I_InitSound(boolean prefix) {}
void I_ShutdownSound(void) {}
void I_UpdateSound(void) {}
void I_UpdateSoundParams(int channel, int vol, int sep) {}
void I_PrecacheSounds(sfxinfo_t *sounds, int count) {}
void I_BindSoundVariables(void) {}

int I_GetSfxLumpNum(sfxinfo_t *sfx)
{
    char name[9];
    snprintf(name, sizeof(name), "dp%s", (sfx->link ? sfx->link : sfx)->name);
    int lump = W_CheckNumForName(name);
    return lump < 0 ? 0 : lump;  // 0 = no está en este WAD
}

int I_StartSound(sfxinfo_t *sfx, int channel, int vol, int sep)
{
    if (sfx->lumpnum <= 0) return -1;
    int size = W_LumpLength(sfx->lumpnum);
    const byte *lump = W_CacheLumpNum(sfx->lumpnum, PU_STATIC);
    int count = size >= 4 ? lump[2] | lump[3] << 8 : 0;  // Dos bytes en cero, cuántas notas, las notas
    if (count > size - 4) count = size - 4;
    if (count > 0)
    {
        doomSound(lump + 4, count, vol * 100 / 127);
        soundUntil = clockTics + count * TICRATE / 140 + 1;
    }
    W_ReleaseLumpNum(sfx->lumpnum);
    return channel;
}

void I_StopSound(int channel) { soundUntil = 0; }
boolean I_SoundIsPlaying(int channel) { return clockTics < soundUntil; }

void I_InitMusic(void) {}
void I_ShutdownMusic(void) {}
void I_SetMusicVolume(int volume) {}
void I_PauseSong(void) {}
void I_ResumeSong(void) {}
void *I_RegisterSong(void *data, int len) { return NULL; }
void I_UnRegisterSong(void *handle) {}
void I_PlaySong(void *handle, boolean looping) {}
void I_StopSong(void) {}
boolean I_MusicIsPlaying(void) { return false; }

// ---------------------------------------------------------------- Lo que aquí no existe
char *configdir = "";
boolean net_client_connected = false, drone = false;

void M_LoadDefaults(void) {}
void M_SaveDefaults(void) {}
void M_SetConfigDir(char *dir) {}
void M_BindVariable(char *name, void *variable) {}
void M_SetConfigFilenames(char *main_config, char *extra_config) {}
char *M_GetSaveGameDir(char *iwadname) { return ""; }
void StatCopy(wbstartstruct_t *stats) {}
void StatDump(void) {}

// ---------------------------------------------------------------- Entrada
bool doomStart(const char *wadPath)
{
    static char *args[] = {"doom", "-iwad", NULL, "-skill", "2", "-warp", "1", "1", NULL};
    if (setjmp(escape)) return false;
    doomBigAlloc();
    args[2] = (char *) wadPath;
    myargc = 8;
    myargv = args;
    singletics = true;
    D_DoomMain();
    return true;
}

bool doomStep(int tics, int keys)
{
    static int lastKeys = 0;
    if (setjmp(escape)) return false;
    heldKeys = keys;
    if (doomWiping)
    {
        doomWipeTics = tics;
        clockTics += tics;
    }
    for (int i = 0; i < tics && !doomWiping; i++)
    {
        clockTics++;
        TryRunTics();
        S_UpdateSounds(players[consoleplayer].mo);
        if (gamestate != wipegamestate) break;  // Cambió de nivel o de pantalla: a dibujar la cortina
    }
    // Se acabó el episodio: con disparar empieza otra vez
    if (gamestate == GS_FINALE && finalestage != 0 && (keys & ~lastKeys & DOOM_FIRE)) G_DeferedInitNew(sk_easy, 1, 1);
    lastKeys = keys;
    D_Display();
    return true;
}
