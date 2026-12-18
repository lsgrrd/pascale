// Sonidos de la báscula para un buzzer magnético (MLT-8530): una sola voz que resuena cerca de
// 2.7 kHz. Cada pocos milisegundos cambian el tono y el ancho del pulso, que hace de volumen.
// La nota de la meta es Mi7, donde el buzzer suena más lleno: el café va subiendo hacia ella
// gota a gota y lo que sale bien termina ahí o más arriba.
#pragma once

enum Sound {
  SOUND_BOOT,
  SOUND_TARE,
  SOUND_AUTO_TARE,
  SOUND_MENU,
  SOUND_CHANNEL,
  SOUND_MENU_LONG,
  SOUND_PREHEAT_DONE,
  SOUND_STEAM_READY,
  SOUND_STOP,
  SOUND_LATE,
  SOUND_SHOT_PERFECT,
  SOUND_SHOT_GOOD,
  SOUND_SHOT_OVER,
  SOUND_SHOT_UNDER,
  SOUND_SCALE_CONNECTED,
  SOUND_SCALE_DISCONNECTED,
  SOUND_CONFIRM,
  SOUND_REMINDER,
  // Durante el shot. Son los únicos que no interrumpen a otro
  SOUND_DRIP,
  SOUND_DRIP_FAST,
  SOUND_DRIP_SLOW,
  SOUND_NEAR,
  SOUND_COUNT
};

enum ToneShape : uint8_t {
  TONE_FLAT,
  TONE_BELL,    // Se apaga como campana
  TONE_SWELL,   // Crece
  TONE_SNOW,    // Nieve de televisor: tonos al azar entre from y to
  TONE_FADE,    // Nieve que se va
  TONE_SHAKE    // Tiembla
};

struct Tone { uint16_t from, to, ms; uint8_t loud; ToneShape shape; };  // from 0 = silencio, ms 0 = fin

// Pentatónica de Mi. Mi7 = la meta
const uint16_t E6 = 1319, G6 = 1568, A6 = 1760, B6 = 1976, D7 = 2349, E7 = 2637, G7 = 3136, GS7 = 3322,
               B7 = 3951, E8 = 5274;
const uint16_t soundScale[] = {E6, G6, A6, B6, D7, E7};
const int soundScaleSize = sizeof(soundScale) / sizeof(soundScale[0]);

// Dura lo mismo que uiBoot(): el punto, la línea que se abre, la nieve y la imagen que se acomoda
const Tone soundBoot[] = {
  {4200, 2000, 12, 70, TONE_FLAT}, {E6, 1500, 148, 35, TONE_SWELL}, {1500, 5200, 180, 60, TONE_SWELL},
  {1500, 5600, 300, 50, TONE_SNOW}, {1800, 4200, 340, 42, TONE_FADE},
  {B6, B6, 90, 60, TONE_BELL}, {E7, E7, 90, 70, TONE_BELL}, {B7, B7, 420, 75, TONE_BELL}, {}};
// Cae hasta el cero
const Tone soundTare[] = {{G7, E6, 100, 55, TONE_FLAT}, {0, 0, 30}, {E7, E7, 90, 65, TONE_BELL}, {}};
const Tone soundAutoTare[] = {{E6, E7, 170, 50, TONE_SWELL}, {0, 0, 40}, {E7, E7, 90, 65, TONE_BELL}, {B7, B7, 220, 70, TONE_BELL}, {}};
const Tone soundMenu[] = {{E7, E7, 14, 45, TONE_FLAT}, {B7, B7, 30, 45, TONE_BELL}, {}};
// Cambio de canal: nieve y la nota de esa vista
const Tone soundChannel[] = {{1300, 5600, 110, 42, TONE_SNOW}, {2000, 3600, 70, 30, TONE_FADE}, {E7, E7, 150, 60, TONE_BELL}, {}};
const Tone soundMenuLong[] = {{1300, 5600, 80, 42, TONE_FADE}, {B6, B6, 60, 50, TONE_BELL}, {E7, E7, 160, 60, TONE_BELL}, {}};
// Trepa hasta el aro y el aro late tres veces
const Tone soundPreheatDone[] = {
  {E6, 2500, 750, 65, TONE_SWELL}, {E7, E7, 260, 100, TONE_BELL}, {E7, E7, 260, 100, TONE_BELL},
  {E7, E7, 120, 90, TONE_BELL}, {B7, B7, 500, 95, TONE_BELL}, {}};
// Burbujas cada vez más juntas y el vapor que escapa
const Tone soundSteamReady[] = {
  {1300, 2100, 45, 70, TONE_FLAT}, {0, 0, 70}, {1600, 2500, 40, 75, TONE_FLAT}, {0, 0, 50}, {1400, 2300, 40, 75, TONE_FLAT},
  {0, 0, 35}, {1900, 2900, 35, 80, TONE_FLAT}, {0, 0, 22}, {1700, 2800, 32, 80, TONE_FLAT}, {0, 0, 14}, {2200, 3400, 30, 85, TONE_FLAT},
  {2400, 5200, 380, 60, TONE_FADE}, {E7, E7, 120, 95, TONE_BELL}, {G7, G7, 450, 100, TONE_BELL}, {}};
// Los pulsos de SOUND_NEAR se vuelven una sola nota: corta
const Tone soundStop[] = {{E7, E7, 380, 100, TONE_FLAT}, {E7, E7, 260, 90, TONE_BELL}, {}};
// Se va de la nota: se te está pasando. pitch la sube cada vez
const Tone soundLate[] = {{E7, 2900, 150, 90, TONE_SHAKE}, {2900, 2300, 170, 90, TONE_SHAKE}, {}};
// El acorde completo y un brillo que se aleja
const Tone soundShotPerfect[] = {
  {B6, B6, 85, 70, TONE_BELL}, {E7, E7, 85, 80, TONE_BELL}, {GS7, GS7, 85, 80, TONE_BELL}, {B7, B7, 85, 80, TONE_BELL}, {E8, E8, 300, 85, TONE_BELL},
  {GS7, GS7, 60, 45, TONE_BELL}, {B7, B7, 60, 45, TONE_BELL}, {E8, E8, 160, 45, TONE_BELL},
  {GS7, GS7, 60, 25, TONE_BELL}, {B7, B7, 60, 25, TONE_BELL}, {E8, E8, 260, 25, TONE_BELL}, {}};
const Tone soundShotGood[] = {{B6, B6, 100, 65, TONE_BELL}, {E7, E7, 320, 75, TONE_BELL}, {}};
const Tone soundShotOver[] = {{E7, D7, 130, 65, TONE_FLAT}, {D7, E6, 420, 70, TONE_SHAKE}, {}};  // Se derrama
const Tone soundShotUnder[] = {{B6, B6, 110, 65, TONE_BELL}, {A6, D7, 260, 65, TONE_SWELL}, {}};  // Una pregunta: no llega a Mi
const Tone soundScaleOn[] = {{E6, E7, 110, 55, TONE_SWELL}, {B7, B7, 140, 60, TONE_BELL}, {}};
const Tone soundScaleOff[] = {{E7, E6, 200, 65, TONE_FLAT}, {1300, 4600, 200, 45, TONE_FADE}, {}};  // Se perdió la señal
const Tone soundConfirm[] = {{B6, B6, 65, 60, TONE_BELL}, {E7, E7, 65, 65, TONE_BELL}, {B7, B7, 180, 70, TONE_BELL}, {}};
const Tone soundReminder[] = {
  {G7, G7, 110, 80, TONE_BELL}, {E7, E7, 240, 80, TONE_BELL}, {0, 0, 180}, {G7, G7, 110, 70, TONE_BELL}, {E7, E7, 320, 70, TONE_BELL}, {}};
// Las gotas suenan en Mi7 por pitch: la nota de la escala según cuánto falta para la meta
const Tone soundDrip[] = {{2000, 2900, 26, 42, TONE_FLAT}, {}};
const Tone soundDripFast[] = {{2000, 2900, 20, 42, TONE_FLAT}, {0, 0, 28}, {2500, 3700, 20, 42, TONE_FLAT}, {}};  // Se atropellan
const Tone soundDripSlow[] = {{2900, 1700, 75, 42, TONE_FLAT}, {}};                                                // Se escurre
const Tone soundNear[] = {{E7, E7, 34, 62, TONE_FLAT}, {}};

// En el orden de enum Sound
const Tone *const sounds[] = {
  soundBoot, soundTare, soundAutoTare, soundMenu, soundChannel, soundMenuLong, soundPreheatDone, soundSteamReady,
  soundStop, soundLate, soundShotPerfect, soundShotGood, soundShotOver, soundShotUnder, soundScaleOn, soundScaleOff,
  soundConfirm, soundReminder, soundDrip, soundDripFast, soundDripSlow, soundNear
};
static_assert(sizeof(sounds) / sizeof(sounds[0]) == SOUND_COUNT, "Falta un sonido en sounds[]");

// pitch: 1000 = como está escrito; loud: %; tones: otra lista en lugar de la de sound
struct SoundCue { uint8_t sound; uint16_t pitch; uint8_t loud; const Tone *tones; };

enum SoundMode { SOUND_MODE_OFF, SOUND_MODE_MODERATE, SOUND_MODE_MAX, SOUND_MODE_COUNT };
const char *const soundModeNames[] = {"Sin sonido", "Moderado", "Max FX"};

// Adapta el sonido al modo; false = no suena. Moderado: solo lo que hay que saber, más quedito
// salvo los avisos, y un clic en vez de la nieve
bool soundFits(uint8_t mode, SoundCue &cue) {
  if (mode != SOUND_MODE_MODERATE) return mode == SOUND_MODE_MAX;
  switch (cue.sound) {
    case SOUND_BOOT: case SOUND_DRIP: case SOUND_DRIP_FAST: case SOUND_DRIP_SLOW: case SOUND_NEAR:
      return false;
    case SOUND_STOP: case SOUND_LATE: case SOUND_PREHEAT_DONE: case SOUND_STEAM_READY: case SOUND_REMINDER:
      return true;
    case SOUND_CHANNEL: case SOUND_MENU_LONG:
      cue.sound = SOUND_MENU;
      cue.pitch = 1000;
  }
  cue.loud = 70;
  return true;
}

// Lo último que sonó, para que la pantalla lo pueda dibujar
SoundCue soundHeard = {};
volatile uint32_t soundHeardCount = 0;

// Se puede llamar desde cualquier tarea. Recibe uint8_t (un Sound) porque Arduino pone sus
// prototipos antes que el enum
void playSound(uint8_t sound, uint16_t pitch = 1000);

// La voz: qué tono y volumen tocan en cada momento. Los milisegundos los pone quien la usa
struct SoundVoice {
  const Tone *tone = NULL;
  uint32_t startedAt = 0;  // De este tono
  float pitch = 1, gain = 1;
  uint32_t noise = 2463534242u;

  bool playing() const { return tone != NULL; }

  void start(const SoundCue &cue, uint32_t now) {
    if (cue.sound >= SOUND_COUNT || (cue.sound >= SOUND_DRIP && playing())) return;
    tone = cue.tones ? cue.tones : sounds[cue.sound];
    pitch = cue.pitch / 1000.0f;
    gain = cue.loud / 100.0f;
    startedAt = now;
  }

  // hz 0 = silencio. loud: amplitud de 0 a 1
  void read(uint32_t now, float &hz, float &loud) {
    hz = loud = 0;
    while (tone && now - startedAt >= tone->ms) {
      startedAt += tone->ms;
      if (!(++tone)->ms) tone = NULL;
    }
    if (!tone || !tone->from) return;
    uint32_t at = now - startedAt;
    float part = at / (float)tone->ms, volume = gain * tone->loud / 100.0f;
    hz = tone->from + ((float)tone->to - tone->from) * part;
    if (tone->shape == TONE_BELL) volume *= 1 - part;
    else if (tone->shape == TONE_SWELL) volume *= 0.3f + 0.7f * part;
    else if (tone->shape == TONE_SHAKE) hz *= at / 18 % 2 ? 1.035f : 0.965f;
    else if (tone->shape == TONE_SNOW || tone->shape == TONE_FADE) {
      noise ^= noise << 13;
      noise ^= noise >> 17;
      noise ^= noise << 5;
      hz = tone->from + noise % (tone->to - tone->from);
      volume *= (tone->shape == TONE_FADE ? 1 - part : 1) * (0.5f + (noise >> 24) / 510.0f);
    }
    hz *= pitch;
    loud = volume * volume;  // El oído no es lineal
  }
};

// El shot, de oído. Cada gramo es una gota que sube por la escala; si vas rápido se atropellan y
// si vas lento se escurren. near: 0-1, cuánto falta para cortar (los pulsos se juntan).
// stopFor: ms desde el aviso, 0 = todavía no
void shotSounds(bool brewing, float grams, float target, float ahead, float near, unsigned long stopFor, unsigned long now) {
  static int drops = 0, late = 0;
  static unsigned long pulseAt = 0;
  if (!brewing) {
    drops = late = 0;
    return;
  }
  if (stopFor > 0) {  // Ya sonó el aviso; si no cortas, insiste cada vez más agudo
    if (stopFor > 1200 + late * 900UL) playSound(SOUND_LATE, min(1300, 1000 + 45 * late++));
    return;
  }
  late = 0;
  if (near > 0.04f) {
    if (now - pulseAt < 430 - 330 * min(1.0f, near)) return;
    pulseAt = now;
    playSound(SOUND_NEAR);
    return;
  }
  if ((int)grams <= drops) return;
  drops = grams;
  int note = constrain((int)(grams / target * soundScaleSize), 0, soundScaleSize - 1);
  playSound(ahead > 0.35f ? SOUND_DRIP_FAST : (ahead < -0.35f ? SOUND_DRIP_SLOW : SOUND_DRIP), soundScale[note] * 1000UL / E7);
}

// Cómo salió el shot. extra: gramos de más; late: segundos de más
uint8_t shotResultSound(float extra, float late, float tolerance) {
  if (extra > 4) return SOUND_SHOT_OVER;
  if (extra <= -1) return SOUND_SHOT_UNDER;
  return fabsf(late) <= tolerance ? SOUND_SHOT_PERFECT : SOUND_SHOT_GOOD;
}
