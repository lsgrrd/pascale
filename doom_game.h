// DOOM escondido: menú > sistema y cinco toques rápidos a BOOT. Se incluye después de ui.h, desde
// pascale.ino y desde el simulador.
// La báscula es el pedal: empujarla camina y con más fuerza corre. BOOT y MENÚ giran, la tara
// dispara, los dos juntos abren puertas y sostenerlos sale. Si prendes la bomba el juego se quita
// solo y se queda en pausa: el café va primero.
// El motor está en src/doom/. Aquí se dibuja y se leen los controles; quien incluye este archivo
// pone las funciones de abajo, porque en la báscula el motor corre en su propia tarea.
#pragma once
#include "src/doom/port.h"

// DOOM_OFF y doomState están en pascale.ino
const int doomTaps = 5;
const unsigned long doomTapMs = 2500;      // Entre un toque y el siguiente
const float doomWalkGrams = 40, doomRunGrams = 200, doomPedalMax = 300;
const unsigned long doomExitMs = 1500;     // Los dos botones sostenidos
const int doomLeft = (WIDTH - DOOM_W) / 2;  // 320x200 se ve a 320x240, como en los monitores de entonces

bool doomPrepare(const char *&missing);  // false = no se puede abrir, missing dice por qué
bool doomHasWad();
bool doomReceive(float &part);           // Espera el archivo por WiFi. true = ya llegó; part: 0-1, -1 = nada aún
void doomKick();                         // Pide un paso de doomWork()
bool doomBusy();
void doomRelease();                      // Se cerró: soltar lo que se pueda

static volatile bool doomReady = false, doomBroken = false;
static int doomTicsDue = 0, doomKeys = 0;

// Un paso del motor. Lo único que corre fuera de loop()
static void doomWork() {
  if (doomBroken) return;
  if (!doomReady) {
    if (doomStart(doomWadPath)) doomReady = true;
    else doomBroken = true;
  } else if (!doomStep(doomTicsDue, doomKeys)) {
    doomBroken = true;
  }
}

// Las notas del altavoz de PC, de 7 ms cada una, convertidas a los tonos de sound.h. El motor
// puede pedir otro sonido mientras suena este: se turnan dos listas
extern "C" void doomSound(const uint8_t *notes, int count, int loud) {
  const int most = 160;
  static Tone *lists = (Tone *)calloc(2 * (most + 1), sizeof(Tone));
  static int turn = 0;
  if (!lists) return;
  Tone *out = lists + (turn ^= 1) * (most + 1);
  int used = 0, from = 0;
  for (int i = 0; i < count && used < most;) {
    int next = i + 1;
    while (next < count && notes[next] == notes[i]) next++;
    int until = next * 1000 / 140;
    // Cada nota sube un cuarto de tono desde 175 Hz. Una octava arriba, donde el buzzer sí se oye
    uint16_t hz = notes[i] ? 350 * powf(2, (notes[i] - 1) / 24.0f) : 0;
    out[used++] = {hz, hz, (uint16_t)(until - from), (uint8_t)min(100, loud), TONE_FLAT};
    from = until;
    i = next;
  }
  out[used] = {};
  playTones(out);
}

static void doomClose() {
  if (doomState == DOOM_OFF) return;
  doomState = DOOM_OFF;
  doomRelease();
  padClose();
  uiTuned = -1;  // La vista de abajo entra como cambio de canal
  wakeScreen();
}

static void doomSides() {  // Lo que hace cada botón
  uiLayer();
  sprite.fillSprite(TFT_BLACK);
  const int right = doomLeft + DOOM_W + 12;
  auto hint = [](int x, int y, const char *button, const char *what) {
    uiDrawText(x, y, font14, button, uiText2);
    uiDrawText(x, y + 17, font14, what, uiText1);
  };
#ifdef PASCALE_HORIZON  // Tocar a cada lado gira; en la imagen, arriba abre y abajo dispara
  hint(8, 22, "toca aquí", "izquierda");
  hint(8, 68, "imagen, arriba", "abrir");
  hint(8, 114, "imagen, abajo", "disparar");
  hint(8, 160, keyMenu(), "salir");
  hint(right, 22, "toca aquí", "derecha");
  uiDrawText(right, 68, font14, "empuja", uiText2);
#else
  hint(8, 24, keyLeft(), "izquierda");
  hint(8, 84, "tara", "disparar");
  hint(8, 144, touchKeys ? "- y +" : "boot+menú", "abrir");
  hint(8, 204, touchKeys ? "modo" : "sostener", "salir");
  hint(right, 24, keyRight(), "derecha");
  uiDrawText(right, 84, font14, "empuja", uiText2);
#endif
}

static void doomPedal(float grams) {
  const int x = WIDTH - 20, top = UI_AT(96, 84), bottom = UI_AT(224, 170), right = doomLeft + DOOM_W + 12;
  float part = constrain(grams / doomPedalMax, 0.0f, 1.0f);
  uiMeter(x, top, bottom, part, grams >= doomRunGrams ? uiHigh : uiEven);
  auto mark = [&](float at, const char *what) {
    int y = bottom - at / doomPedalMax * (bottom - top);
    uiFill(right, y - 13, x - right - 2, 18, TFT_BLACK);
    uiDrawText(right, y, font14, what, grams >= at ? uiText1 : uiText2);
  };
  mark(doomRunGrams, "correr");
  mark(doomWalkGrams, "caminar");
}

static void doomCopy() {
  uint16_t *screen = (uint16_t *)sprite.getPointer();
  for (int y = 0; y < HEIGHT; y++) {
    uint16_t *out = screen + y * WIDTH + doomLeft;
    int from = y * DOOM_H / HEIGHT;
    if (y && from == (y - 1) * DOOM_H / HEIGHT) {
      memcpy(out, out - WIDTH, DOOM_W * 2);
      continue;
    }
    const uint8_t *in = doomScreen + from * DOOM_W;
    for (int x = 0; x < DOOM_W; x++) out[x] = doomPalette[in[x]];
  }
}

static void doomMessage(const char *title, const char *first, const char *second, float part) {
  uiLayer();
  sprite.fillSprite(TFT_BLACK);
  const int y = UI_AT(92, 64);
  uiDrawText(WIDTH / 2, y, font18, title, uiText1, UI_CENTER);
  uiDrawText(WIDTH / 2, y + 30, font14, first, uiText2, UI_CENTER);
  uiDrawText(WIDTH / 2, y + 52, font14, second, uiText2, UI_CENTER);
  if (part >= 0) {
    uiFill(doomLeft, y + 78, DOOM_W, 6, uiTrack);
    uiFill(doomLeft, y + 78, DOOM_W * min(1.0f, part), 6, uiHigh);
  }
}

static void doomOpen() {
  const char *missing = "";
  if (coffeeBtnState || doomState != DOOM_OFF) return;
  if (doomBroken) {
    showToast("DOOM falló. Reinicia la báscula");
    return;
  }
  if (!doomPrepare(missing)) {
    showToast(missing);
    return;
  }
  padOpen();
  doomState = doomHasWad() ? DOOM_LOADING : DOOM_WAITING;
  tareFunction();  // El pedal empieza en cero
}

// Cada toque a BOOT en menú > sistema
void doomTap(int taps) {
  static int count = 0;
  static unsigned long last = 0;
  if (millis() - last > doomTapMs) count = 0;
  last = millis();
  count += taps;
  if (count < doomTaps) return;
  count = 0;
  doomOpen();
}

// En lugar de la vista normal. true = hay algo nuevo que mandar a la pantalla
bool doomUpdate() {
  static unsigned long last = 0, bothSince = 0, drawnAt = 0;
  static float debt = 0;     // Tiempo de juego que falta simular
  static bool sides = false, waited = false;
  if (coffeeBtnState) scene = 2;  // A ver el shot
  GamePad pad = gamePadNow();
  bool both = pad.boot && pad.menu;
  if (!both) bothSince = 0;
  else if (!bothSince) bothSince = millis();
  if (pad.boot || pad.menu || pad.tare) wakeScreen();
  if (coffeeBtnState || saver || doomBroken || pad.leave || (bothSince && millis() - bothSince > doomExitMs)) {
    if (doomBroken) {
      Serial.println(doomError);
      showToast("DOOM falló. Reinicia la báscula");
    }
    bothSince = 0;
    waited = false;
    doomClose();
    return false;
  }

  if (doomState == DOOM_WAITING) {
    float part = -1;
    if (doomReceive(part)) doomState = DOOM_LOADING;
    if (millis() - drawnAt < 150) return false;
    drawnAt = millis();
    if (part >= 0) doomMessage("recibiendo doom1.wad", "", "", part);
    else if (wifiConnected) doomMessage("falta doom1.wad", "en tu computadora, en la carpeta del proyecto:", "just doom", -1);
    else doomMessage("falta doom1.wad", "conecta la báscula al wifi", "para recibirlo", -1);
    return true;
  }
  if (!doomReady) {
    doomState = DOOM_LOADING;
    if (!doomBusy() && waited) doomKick();
    waited = true;  // Primero el aviso, luego a cargar
    if (millis() - drawnAt < 60) return false;
    drawnAt = millis();
    float at = millis() % 1200 / 1200.0f;
    doomMessage("knee-deep in the crema", "cargando", "", at);
    return true;
  }
  if (doomBusy()) return false;

  if (doomState != DOOM_PLAYING) {
    doomState = DOOM_PLAYING;
    sides = false;
    last = millis();
    debt = 1000.0f / DOOM_TICS;
  }
  // Si se atrasa mucho, el juego va más lento en vez de brincar
  debt = min(debt + (millis() - last), 4000.0f / DOOM_TICS);
  last = millis();
  int tics = debt * DOOM_TICS / 1000;
  if (!tics) return false;
  debt -= tics * 1000.0f / DOOM_TICS;

  if (!sides) doomSides();
  sides = true;
  doomPedal(pad.grams);
  if (doomScreen) doomCopy();
  doomTicsDue = tics;
  doomKeys = (both ? DOOM_USE : (pad.boot ? DOOM_LEFT : 0) | (pad.menu ? DOOM_RIGHT : 0)) | (pad.tare ? DOOM_FIRE : 0) |
             (pad.grams >= doomWalkGrams ? DOOM_WALK : 0) | (pad.grams >= doomRunGrams ? DOOM_RUN : 0);
  doomKick();  // El motor dibuja el siguiente mientras este sale a la pantalla
  return true;
}
