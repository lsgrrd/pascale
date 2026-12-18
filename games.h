// Juegos de café: menú > juegos. Se incluye desde ui.h, antes que menu.h.
// La báscula es el control: mide cuánto la empujas, y BOOT, MENÚ y la tara son los botones. Cada
// juego tiene tres funciones (empezar, un paso de 1/60 s y dibujar) y su renglón en gameInfo.
// Si prendes la bomba el juego se quita y aparece el shot: el café va primero.
#pragma once

// Lo que se está presionando. grams: el peso ya filtrado; push: la última lectura, más rápida
struct GamePad { bool boot, menu, tare; float grams, push; bool leave; };  // Táctiles: -, +, tara y modo (leave)
GamePad readGamePad();
void padOpen();                       // Empieza un juego: aprende cómo se lee la tara sin tocarla
void padClose();                      // Termina: soltar los botones no debe hacer nada más
void playTones(const Tone *tones);

enum Game { GAME_LANDER, GAME_FLAPPY, GAME_EXACT, GAME_BARS, GAME_RUSH, GAME_TOWER, GAME_LEAKS, GAME_BLIND, GAME_COUNT };
static_assert(GAME_COUNT == gameCount, "Cambia gameCount en pascale.ino");
static const char *const gameNames[] = {"alunizaje", "flappy bean", "36 exactos", "9 bares", "hora pico",
                                        "torre de tazas", "canalización", "dosis a ciegas"};
static_assert(sizeof(gameNames) / sizeof(gameNames[0]) == GAME_COUNT, "Falta el nombre de un juego");

enum GameStage { GAME_READY, GAME_PLAY, GAME_OVER };
enum { HIT_BOOT = 1, HIT_MENU = 2, HIT_TARE = 4 };
const float gameStep = 1 / 60.0f;
const unsigned long gameExitMs = 1000;   // BOOT y MENÚ sostenidos
const unsigned long gameLockMs = 700;    // Al perder, para no reiniciar sin querer

const uint16_t gameCrema = UI_RGB(226, 160, 88);
const uint16_t gameCoffee = UI_RGB(112, 64, 34);
const uint16_t gameRoast = UI_RGB(168, 104, 58);

static int gameStage = GAME_READY, gameScore = 0;
static bool gameBest = false;            // Esta partida hizo récord
static float gameTime = 0;               // Segundos en esta etapa
static char gameNote[48] = "";           // Qué pasó, para la pantalla final
static GamePad gamePad = {};
static int gameHit = 0;                  // Botones que se acaban de presionar

// Horizon no tiene botones: el dedo en la pantalla hace de los tres. Lo llena touch_screen.h
static int gameFinger = 0;               // HIT_* de la zona que está tocando ahora
static bool gameFingerLeave = false;     // Deslizó de lado: salir

static GamePad gamePadNow() {
  GamePad pad = readGamePad();
  pad.boot |= (gameFinger & HIT_BOOT) != 0;
  pad.menu |= (gameFinger & HIT_MENU) != 0;
  pad.tare |= (gameFinger & HIT_TARE) != 0;
  pad.leave |= gameFingerLeave;
  gameFingerLeave = false;
  return pad;
}

// ============================================================================
// SONIDOS
// ============================================================================
const Tone gameFlapSound[] = {{1500, 2500, 45, 40, TONE_FLAT}, {}};
const Tone gamePointSound[] = {{B6, B6, 45, 50, TONE_BELL}, {E7, E7, 110, 60, TONE_BELL}, {}};
const Tone gamePerfectSound[] = {{E7, E7, 45, 55, TONE_BELL}, {GS7, GS7, 45, 55, TONE_BELL}, {B7, B7, 140, 60, TONE_BELL}, {}};
const Tone gameDropSound[] = {{2300, 1500, 50, 50, TONE_FLAT}, {}};
const Tone gameBadSound[] = {{1700, 1300, 120, 60, TONE_SHAKE}, {}};
const Tone gameCrashSound[] = {{1300, 5200, 160, 75, TONE_SNOW}, {1300, 3000, 420, 60, TONE_FADE}, {}};
const Tone gameMotorSound[] = {{1300, 1900, 90, 24, TONE_SNOW}, {}};
const Tone gameHissSound[] = {{3200, 5200, 90, 35, TONE_FADE}, {}};

// ============================================================================
// PIEZAS
// ============================================================================
static float gameRandom(float low, float high) {
  static uint32_t seed = 0;
  if (!seed) seed = millis() * 2654435761u | 1;
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return low + (high - low) * ((seed >> 8) / 16777216.0f);
}

// Gotas y migajas
struct GameCrumb { float x, y, vx, vy, life; uint16_t color; };
static GameCrumb gameCrumbs[56];

static void gameCrumb(float x, float y, float vx, float vy, float life, uint16_t color) {
  static int next = 0;
  gameCrumbs[next = (next + 1) % 56] = {x, y, vx, vy, life, color};
}

static void gameBurst(float x, float y, int count, float speed, uint16_t color) {
  for (int i = 0; i < count; i++) {
    float angle = gameRandom(0, TWO_PI), v = gameRandom(0.2f, 1) * speed;
    gameCrumb(x, y, uiCos(angle) * v, uiSin(angle) * v - speed * 0.4f, gameRandom(0.4f, 1), color);
  }
}

static void gameCrumbsStep(float dt) {
  for (GameCrumb &c : gameCrumbs) {
    if (c.life <= 0) continue;
    c.life -= dt;
    c.vy += 260 * dt;
    c.x += c.vx * dt;
    c.y += c.vy * dt;
  }
}

static void gameCrumbsDraw() {
  for (const GameCrumb &c : gameCrumbs) if (c.life > 0) uiSpot(c.x, c.y, 1.8f, c.color, min(1.0f, c.life * 2.5f) * 255);
}

static void gameLine(float x0, float y0, float x1, float y1, uint16_t color, int alpha = 255) {  // De 2 pixeles
  bool flat = fabsf(x1 - x0) > fabsf(y1 - y0);
  uiLine(x0, y0, x1, y1, color, alpha);
  uiLine(x0 + !flat, y0 + flat, x1 + !flat, y1 + flat, color, alpha);
}

// Grano de café, con su surco. r: la mitad del largo
static void gameBean(float cx, float cy, float r, float angle, uint16_t color, int alpha = 255) {
  float c = uiCos(angle), s = uiSin(angle);
  for (int y = floorf(cy - r - 1); y <= cy + r + 1; y++) {
    for (int x = floorf(cx - r - 1); x <= cx + r + 1; x++) {
      float dx = x - cx, dy = y - cy, u = (dx * c + dy * s) / r, v = (dy * c - dx * s) / (r * 0.7f);
      float inside = (1 - sqrtf(u * u + v * v)) * r * 0.8f + 0.5f;
      if (inside <= 0) continue;
      float groove = (fabsf(v - 0.22f * uiSin(u * 3)) - 0.07f) * r * 0.7f;  // Distancia al surco
      uiMix(x, y, color, constrain(min(inside, groove), 0.0f, 1.0f) * alpha);
    }
  }
}

// Figura de lados rectos: arriba mide w0 y abajo w1
static void gameTrapeze(float cx, float top, float w0, float high, float w1, uint16_t color, int alpha = 255) {
  for (int y = 0; y < high; y++) {
    float half = (w0 + (w1 - w0) * y / high) / 2;
    int from = ceilf(cx - half), to = floorf(cx + half);
    for (int x = from; x <= to; x++) uiMix(x, top + y, color, alpha);
  }
}

// Taza vista de lado. full: 0-1
static void gameCup(float cx, float top, float w, float h, float full, uint16_t color, bool handle = true) {
  float low = w * 0.62f;
  if (full > 0) {
    float from = h - 2 - (h - 5) * min(1.0f, full), wide = w - (w - low) * from / h - 5;
    gameTrapeze(cx, top + from, wide, h - 2 - from, low - 4, gameCoffee);
    gameTrapeze(cx, top + from, wide, 3, wide, gameCrema);
  }
  gameLine(cx - w / 2, top, cx - low / 2, top + h, color);
  gameLine(cx + w / 2, top, cx + low / 2, top + h, color);
  gameLine(cx - low / 2, top + h - 1, cx + low / 2, top + h - 1, color);
  if (!handle) return;
  float px = 0, py = 0;
  for (int i = 0; i <= 8; i++) {
    float t = -HALF_PI + PI * i / 8, x = cx + w * 0.42f + uiCos(t) * h * 0.36f, y = top + h * 0.42f + uiSin(t) * h * 0.28f;
    if (i) gameLine(px, py, x, y, color);
    px = x;
    py = y;
  }
}

// Columna que estorba: la base de un portafiltro. down: la boca mira hacia abajo
static void gameColumn(float x, float w, float from, float to, bool down) {
  if (to <= from) return;
  uiFill(x - w / 2 + 5, from, w - 10, to - from, uiTrack);
  for (float edge : {x - w / 2 + 5, x + w / 2 - 6}) uiFill(edge, from, 1, to - from, uiSteel);
  float lip = down ? to - 13 : from;
  uiFill(x - w / 2, lip, w, 13, uiSteel);
  uiFill(x - w / 2, down ? to - 3 : from, w, 3, uiText1);
}

static void gameBar(int x, int y, int w, float part, uint16_t color) {
  int full = constrain(part, 0.0f, 1.0f) * w;
  uiFill(x, y, full, 6, color);
  uiFill(x + full, y, w - full, 6, uiTrack);
}

static String gameTenths(int tenths) {
  return String(tenths / 10.0f, 1);
}

static void gameEnd(int score, const char *note);

// ============================================================================
// ALUNIZAJE: una cápsula que baja a la taza. Tu mano es el motor
// ============================================================================
const int moonStep = 16, moonPoints = WIDTH / moonStep + 2;
static struct {
  float x, y, vx, vy, angle, fuel, power, wait;
  float cupX, cupW;
  int level;
  float ground[moonPoints];
} moon;
const float moonCupTop = HEIGHT - 42, moonSafeFall = 26, moonSafeSide = 16, moonSafeAngle = 0.32f;

static void moonLevel() {
  moon.cupW = max(44.0f, 78 - moon.level * 6.0f);
  moon.cupX = gameRandom(90, WIDTH - 90);
  for (int i = 0; i < moonPoints; i++) {
    float away = fabsf(i * moonStep - moon.cupX) - moon.cupW / 2 - 14;
    float high = away < 0 ? 0 : min(1.0f, away / 70) * gameRandom(8, 62 + min(40, moon.level * 8)) * UI_AT(1.0f, 0.6f);
    moon.ground[i] = HEIGHT - 14 - high;
  }
  moon.x = moon.cupX < WIDTH / 2 ? gameRandom(WIDTH - 186, WIDTH - 56) : gameRandom(60, 190);
  moon.y = UI_AT(30, 24);
  moon.vx = (moon.x < WIDTH / 2 ? 1 : -1) * gameRandom(4, 14);
  moon.vy = 0;
  moon.angle = moon.power = moon.wait = 0;
}

static void moonBegin() {
  moon.level = 0;
  moon.fuel = 1;
  moonLevel();
}

static float moonGroundAt(float x) {
  float at = constrain(x / moonStep, 0.0f, moonPoints - 1.01f);
  int i = at;
  return moon.ground[i] + (moon.ground[i + 1] - moon.ground[i]) * (at - i);
}

static void moonPlay(float dt) {
  if (moon.wait > 0) {  // Aterrizó: un respiro antes de la siguiente taza
    if ((moon.wait -= dt) <= 0) {
      moon.level++;
      moon.fuel = min(1.0f, moon.fuel + 0.45f);
      moonLevel();
    }
    return;
  }
  float push = moon.fuel > 0 ? constrain((gamePad.push - 10) / 190, 0.0f, 1.0f) : 0;
  moon.power += (push - moon.power) * min(1.0f, dt * 12);
  moon.fuel = max(0.0f, moon.fuel - moon.power * dt * 0.13f);
  float turn = (gamePad.menu ? 1 : 0) - (gamePad.boot ? 1 : 0);
  moon.angle = constrain(moon.angle + turn * 1.7f * dt, -1.2f, 1.2f);
  if (!turn) moon.angle -= moon.angle * min(1.0f, dt * 0.9f);  // Se endereza sola, despacio
  moon.vx += uiSin(moon.angle) * moon.power * 56 * dt;
  moon.vy += (16 + min(10, moon.level * 2) - uiCos(moon.angle) * moon.power * 56) * dt;
  moon.x += moon.vx * dt;
  moon.y += moon.vy * dt;
  if (moon.x < 12 || moon.x > WIDTH - 12) {
    moon.x = constrain(moon.x, 12.0f, WIDTH - 12.0f);
    moon.vx *= -0.4f;
  }
  if (moon.y < 14) {
    moon.y = 14;
    moon.vy = max(0.0f, moon.vy);
  }
  static float motor = 0;
  if (moon.power > 0.08f) {
    if ((motor -= dt) < 0) {
      motor = 0.1f;
      playTones(gameMotorSound);
    }
    if (gameRandom(0, 1) < moon.power * 0.6f)
      gameCrumb(moon.x - uiSin(moon.angle) * 12, moon.y + uiCos(moon.angle) * 12, moon.vx - uiSin(moon.angle) * 90 + gameRandom(-14, 14),
                moon.vy + uiCos(moon.angle) * 90, 0.45f, uiText2);
  }

  float low = moon.y + 10;
  bool over = fabsf(moon.x - moon.cupX) < moon.cupW / 2 - 6;
  if (over && low >= moonCupTop + 5) {
    if (moon.vy < moonSafeFall && fabsf(moon.vx) < moonSafeSide && fabsf(moon.angle) < moonSafeAngle) {
      gameScore += 50 + lroundf(moon.fuel * 30) + lroundf((moonSafeFall - moon.vy) * 1.5f);
      moon.y = moonCupTop - 5;
      moon.vx = moon.vy = moon.angle = moon.power = 0;
      moon.wait = 1.4f;
      gameBurst(moon.x, moonCupTop + 4, 14, 60, gameCrema);
      playTones(gamePerfectSound);
    } else {
      gameBurst(moon.x, moonCupTop, 44, 170, gameCrema);
      gameEnd(gameScore, moon.vy >= moonSafeFall ? "caíste muy rápido: salpicaste todo" : "entraste de lado: se derramó");
    }
    return;
  }
  bool rim = !over && fabsf(moon.x - moon.cupX) < moon.cupW / 2 + 8 && low > moonCupTop;
  if (rim || low >= moonGroundAt(moon.x)) {
    gameBurst(moon.x, moon.y, 44, 150, uiHigh);
    gameEnd(gameScore, rim ? "le diste al borde de la taza" : "caíste fuera de la taza");
  }
}

static void moonCapsule(float x, float y, float angle, float power, float size = 1) {
  float c = uiCos(angle), s = uiSin(angle);
  auto line = [&](float x0, float y0, float x1, float y1, uint16_t color) {
    x0 *= size; y0 *= size; x1 *= size; y1 *= size;
    gameLine(x + x0 * c - y0 * s, y + x0 * s + y0 * c, x + x1 * c - y1 * s, y + x1 * s + y1 * c, color);
  };
  if (power > 0.04f) {
    float flame = 9 + power * 20 * gameRandom(0.7f, 1.1f);
    line(-4, 10, 0, flame, uiEven);
    line(4, 10, 0, flame, uiEven);
  }
  line(-11, -8, 11, -8, uiText1);
  line(-9, -8, -5, 8, gameCrema);
  line(9, -8, 5, 8, gameCrema);
  line(-5, 8, 5, 8, gameCrema);
  line(-7, -3, 7, -3, gameRoast);
}

static void moonDraw() {
  for (int i = 0; i < 34; i++) uiSpot(uiHash(i * 3 + 1) * WIDTH, uiHash(i * 3 + 2) * (HEIGHT - 70), 0.5f + uiHash(i * 3) * 0.7f, uiGhost, 200);
  for (int i = 1; i < moonPoints; i++) {
    float x0 = (i - 1) * moonStep, x1 = i * moonStep;
    gameLine(x0, moon.ground[i - 1], x1, moon.ground[i], uiSteel);
    for (int k = 1; k < 3; k++) uiLine(x0, moon.ground[i - 1] + k * 9, x1, moon.ground[i] + k * 9, uiTrack, 255);
  }
  gameCup(moon.cupX, moonCupTop, moon.cupW, 27, 1, uiText1);
  if (gameStage == GAME_PLAY) moonCapsule(moon.x, moon.y, moon.angle, moon.power);
  auto gauge = [](int y, const char *label, float value, float safe) {
    uiDrawText(uiRight, y, font14, String((int)value), value < safe ? uiEven : uiHigh, UI_RIGHT);
    uiDrawText(uiRight - 34, y, font14, label, uiText2, UI_RIGHT);
  };
  gauge(20, "caída", max(0.0f, moon.vy), moonSafeFall);
  gauge(38, "lado", fabsf(moon.vx), moonSafeSide);
  uiDrawText(WIDTH / 2 - 74, 20, font14, "agua", uiText2);
  gameBar(WIDTH / 2 - 34, 12, 100, moon.fuel, moon.fuel > 0.25f ? uiText1 : uiHigh);
}

// ============================================================================
// FLAPPY BEAN
// ============================================================================
const int flapCount = 4, flapSpace = 180, flapX = 120, flapWide = 46;
static struct {
  float y, vy, angle, calm;            // calm: el peso sin el golpe, para notar los golpecitos
  bool armed;
  struct { float x, gap; bool passed; } gate[flapCount];
} flap;

const int flapEdge = UI_AT(75, 56);  // Lo más cerca de la orilla que queda el centro de un hueco
static float flapGap() { return max(UI_AT(82.0f, 68.0f), UI_AT(112, 94) - gameScore * 1.2f); }

static void flapBegin() {
  flap.y = UI_AT(90, 70);
  flap.vy = -150;
  flap.angle = 0;
  flap.calm = gamePad.push;
  flap.armed = true;
  for (int i = 0; i < flapCount; i++) flap.gate[i] = {WIDTH - 116.0f + i * flapSpace, gameRandom(flapEdge, HEIGHT - flapEdge), false};
}

static void flapPlay(float dt) {
  bool tap = gameHit;
  if (gamePad.push < flap.calm) flap.calm = gamePad.push;
  else flap.calm += (gamePad.push - flap.calm) * min(1.0f, dt * 4);
  float jump = gamePad.push - flap.calm;
  if (flap.armed && jump > 20) {
    tap = true;
    flap.armed = false;
  } else if (jump < 8) {
    flap.armed = true;
  }
  if (tap) {
    flap.vy = UI_AT(-215, -195);
    playTones(gameFlapSound);
    for (int i = 0; i < 3; i++) gameCrumb(flapX - 8, flap.y + 6, gameRandom(-90, -30), gameRandom(10, 60), 0.35f, uiGhost);
  }
  flap.vy += 640 * dt;
  flap.y += flap.vy * dt;
  flap.angle += (constrain(flap.vy / 340, -0.5f, 1.1f) - flap.angle) * min(1.0f, dt * 12);
  if (flap.y < 10) {
    flap.y = 10;
    flap.vy = 0;
  }
  float speed = min(190.0f, 125 + gameScore * 2.0f);
  for (auto &g : flap.gate) {
    g.x -= speed * dt;
    if (g.x < -flapWide) g = {g.x + flapCount * flapSpace, gameRandom(flapEdge - 7, HEIGHT - flapEdge + 7), false};
    if (!g.passed && g.x < flapX) {
      g.passed = true;
      gameScore++;
      playTones(gamePointSound);
    }
    bool beside = fabsf(g.x - flapX) < flapWide / 2 + 8, through = fabsf(g.gap - flap.y) < flapGap() / 2 - 8;
    if (beside && !through) {
      gameBurst(flapX, flap.y, 36, 160, gameRoast);
      gameEnd(gameScore, "te moliste contra un portafiltro");
      return;
    }
  }
  if (flap.y > HEIGHT - 8) {
    gameBurst(flapX, flap.y, 36, 160, gameRoast);
    gameEnd(gameScore, "caíste al molino");
  }
}

static void flapBean(float x, float y, float angle, float beat, float size = 1) {
  float lift = uiSin(beat) * 9 * size;
  for (int i = 0; i < 4; i++) {  // Alas
    float far = (12 + i * 2) * size;
    uiLine(x - 2 * size, y - 3 * size, x - far, y - (6 - i * 3) * size - lift, uiText1, 255);
    uiLine(x + 2 * size, y - 5 * size, x - far * 0.4f, y - (13 - i * 2) * size - lift, uiText2, 200);
  }
  gameBean(x, y, 13 * size, angle, gameCrema);
}

static void flapDraw() {
  for (const auto &g : flap.gate) {
    if (g.x > WIDTH + flapWide) continue;
    gameColumn(g.x, flapWide, 0, g.gap - flapGap() / 2, true);
    gameColumn(g.x, flapWide, g.gap + flapGap() / 2, HEIGHT, false);
  }
  if (gameStage == GAME_PLAY) flapBean(flapX, flap.y, flap.angle, gameTime * (flap.vy < 0 ? 34 : 9));
}

// ============================================================================
// 36 EXACTOS Y DOSIS A CIEGAS: adivinar un peso sin ver el número
// ============================================================================
const float exactGrams = 36;
static int blindStep = 0;         // Dosis a ciegas: 0 = poner el recipiente, 1 = tarando, 2 = sirviendo
static float guessGrams = 0, guessAim = 1;

static void guessEnd(float aim) {
  guessGrams = gamePad.grams;
  guessAim = aim;
  float off = guessGrams - aim;
  int tenths = lroundf(fabsf(off) * 10);
  const char *how = !tenths ? "¡exacto!" : (tenths <= 5 ? "casi perfecto" : (off > 0 ? "te pasaste" : "te faltó"));
  gameEnd(tenths, how);
}

static void exactBegin() {}

static void exactPlay(float dt) {
  if (!gameHit) return;
  if (gamePad.grams > 3) guessEnd(exactGrams);
  else playTones(gameBadSound);
}

// Un aro que late parejo: no dice nada de cuánto llevas
static void guessRing(float cx, float cy, const String &aim) {
  float now = millis() / 1000.0f;
  for (int k = 0; k < 3; k++) {
    float part = fmodf(now * 0.5f + k / 3.0f, 1), r = UI_AT(58, 54) + UI_AT(36, 26) * part, px = 0, py = 0;
    for (int i = 0; i <= 40; i++) {
      float x = cx + uiCos(i * TWO_PI / 40) * r, y = cy + uiSin(i * TWO_PI / 40) * r;
      if (i) uiLine(px, py, x, y, uiEven, 220 * (1 - part));
      px = x;
      py = y;
    }
  }
  uiDrawText(cx, cy + 16, font44, aim, uiText1, UI_CENTER);
}

const int gameOverY = UI_AT(98, 64);  // El marcador al terminar
const int guessY = UI_AT(110, 90), guessTextY = UI_AT(112, 88);

static void guessResult() {  // Lo que pesó de verdad, que sube hasta detenerse
  float part = min(1.0f, gameTime / 1.1f);
  part = 1 - (1 - part) * (1 - part) * (1 - part);
  uiDrawText(WIDTH / 2, gameOverY, font44, String(guessGrams * part, 1) + "g", uiTone((guessGrams - guessAim) / (guessAim * 0.15f)), UI_CENTER);
}

static void exactDraw() {
  if (gameStage != GAME_PLAY) return;
  guessRing(WIDTH / 2, guessY, String((int)exactGrams));
  uiDrawText(uiLeft, guessTextY, font14, "empuja la báscula", uiText2);
  uiDrawText(uiLeft, guessTextY + 20, font14, "y sostén", uiText2);
  uiDrawText(uiRight, guessTextY, font14, "cuando creas que son", uiText2, UI_RIGHT);
  uiDrawText(uiRight, guessTextY + 20, font14, UI_AT("36 g, presiona tara", "36 g, toca la pantalla"), uiText2, UI_RIGHT);
}

static void blindBegin() {
  blindStep = 0;
}

static void blindPlay(float dt) {
  static float wait = 0;
  if (blindStep == 0 && (gameHit & UI_AT(HIT_TARE, HIT_BOOT | HIT_MENU | HIT_TARE))) {
    tareFunction();
    blindStep = 1;
    wait = 0;
  } else if (blindStep == 1) {
    if ((wait += dt) > 0.4f && !tare && !tareRequested) {
      blindStep = 2;
      playTones(gamePointSound);
    }
  } else if (blindStep == 2 && gameHit) {
    if (gamePad.grams > 1) guessEnd(dose);
    else playTones(gameBadSound);
  }
}

static void blindDraw() {
  if (gameStage != GAME_PLAY) return;
  guessRing(WIDTH / 2, guessY, String(dose, 1));
  const char *left[] = {"pon tu recipiente", "tarando", "sirve el café"}, *under[] = {UI_AT("y presiona tara", "y toca la pantalla"), "no lo toques", "sin ver el peso"};
  uiDrawText(uiLeft, guessTextY, font14, left[blindStep], uiText1);
  uiDrawText(uiLeft, guessTextY + 20, font14, under[blindStep], uiText2);
  if (blindStep < 2) return;
  uiDrawText(uiRight, guessTextY, font14, "cuando creas que", uiText2, UI_RIGHT);
  uiDrawText(uiRight, guessTextY + 20, font14, UI_AT("ya, presiona tara", "ya, toca la pantalla"), uiText2, UI_RIGHT);
}

// ============================================================================
// 9 BARES: seguir con la mano la presión de un shot
// ============================================================================
const float barsGrams = 20, barsLength = 30, barsMost = 11;  // Gramos por bar, segundos
const int barsX = 130, barsWide = 60;                        // Dónde está tu mano, pixeles por segundo
const int barsPoints = 12;
static struct {
  float at[barsPoints], bar[barsPoints];  // La curva, punto por punto
  float now, hand, sum, count;
  float mine[(int)barsLength * 10 + 2];
  int filled;
} bars;

static float barsAim(float t) {
  if (t <= bars.at[0]) return bars.bar[0];
  for (int i = 1; i < barsPoints; i++) {
    if (t > bars.at[i]) continue;
    float part = (t - bars.at[i - 1]) / (bars.at[i] - bars.at[i - 1]);
    return bars.bar[i - 1] + (bars.bar[i] - bars.bar[i - 1]) * part * part * (3 - 2 * part);
  }
  return bars.bar[barsPoints - 1];
}

static void barsBegin() {
  // Preinfusión, subida a 9 y luego cambios al azar hasta la bajada
  const float at[barsPoints] = {0, 1.5f, 5, 8, 11, 13.5f, 16, 18.5f, 21, 23.5f, 26, 30};
  memcpy(bars.at, at, sizeof(at));
  for (int i = 0; i < barsPoints; i++) bars.bar[i] = gameRandom(4.5f, 10);
  bars.bar[0] = 0;
  bars.bar[1] = bars.bar[2] = 3;
  bars.bar[3] = bars.bar[4] = 9;
  bars.bar[barsPoints - 1] = 2;
  bars.now = -2.5f;
  bars.hand = bars.sum = bars.count = 0;
  bars.filled = 0;
}

static float barsOff(float t, float hand) {  // La báscula responde con 0.2 s de retraso: no es tu culpa
  float off = 99;
  for (int i = 0; i <= 5; i++) {
    float miss = hand - barsAim(t - i * 0.06f);
    if (fabsf(miss) < fabsf(off)) off = miss;
  }
  return off;
}

static void barsPlay(float dt) {
  bars.now += dt;
  bars.hand += (max(0.0f, gamePad.push) / barsGrams - bars.hand) * min(1.0f, dt * 14);
  if (bars.now < 0) return;
  int at = bars.now * 10;
  while (bars.filled <= at && bars.filled < (int)(sizeof(bars.mine) / sizeof(float))) bars.mine[bars.filled++] = bars.hand;
  bars.sum += constrain(1.15f - fabsf(barsOff(bars.now, bars.hand)) / 2.2f, 0.0f, 1.0f) * dt;
  bars.count += dt;
  gameScore = lroundf(100 * bars.sum / bars.count);
  if (bars.now >= barsLength)
    gameEnd(gameScore, gameScore >= 90 ? "manos de barista" : (gameScore >= 70 ? "un buen shot" : "se te canalizó"));
}

static void barsDraw() {
  const int low = UI_AT(222, 174);
  auto yAt = [](float bar) { return UI_AT(214, 166) - min(bar, barsMost) * UI_AT(15.5f, 12.0f); };
  for (int bar = 3; bar <= 9; bar += 3) {
    uiFill(44, yAt(bar), WIDTH - 64, 1, uiTrack);
    uiDrawText(uiLeft, yAt(bar) + 5, font14, String(bar), uiText2);
  }
  auto timeAt = [](int x) { return bars.now + (x - barsX) / (float)barsWide; };
  auto aim = [&](float add) {
    return [=](int x) { float t = timeAt(x); return t < 0 || t > barsLength ? NAN : yAt(max(0.0f, barsAim(t) + add)); };
  };
  uiCurve(46, uiRight, 20, low, 1, uiGhost, aim(1));
  uiCurve(46, uiRight, 20, low, 1, uiGhost, aim(-1));
  uiCurve(46, uiRight, 20, low, 3, uiText1, aim(0));
  auto mineAt = [](int x) {
    float at = (bars.now + (x - barsX) / (float)barsWide) * 10;
    return at < 0 || at >= bars.filled - 1 ? NAN : bars.mine[(int)at] + (bars.mine[(int)at + 1] - bars.mine[(int)at]) * (at - (int)at);
  };
  uiToneCurve(46, barsX, 20, low, 4, [&](int x) { float m = mineAt(x); return isnan(m) ? NAN : yAt(m); },
              [&](int x) { float m = mineAt(x); return isnan(m) ? uiEven : uiTone(barsOff(timeAt(x), m) / 2.5f); });
  float off = bars.now < 0 ? 0 : barsOff(bars.now, bars.hand);
  uiSpot(barsX, yAt(bars.hand), 7, uiTone(off / 2.5f), 255);
  uiDrawText(WIDTH / 2, 20, font14, bars.now < 0 ? "empuja para seguir la curva" : (off > 1.2f ? "afloja" : (off < -1.2f ? "más fuerte" : "así")),
             bars.now < 0 ? uiText2 : uiTone(off / 2.5f), UI_CENTER);
  gameBar(uiRight - 100, 12, 100, max(0.0f, bars.now) / barsLength, uiText1);
}

// ============================================================================
// HORA PICO: deslizar cafés por la barra antes de que lleguen los clientes
// ============================================================================
const int rushLanes = 3, rushLeft = 34, rushRight = WIDTH - 62, rushGuests = 12, rushCups = 8;
static struct {
  struct { int lane; float x, speed; int look; bool on, served; } guest[rushGuests];
  struct { int lane; float x; bool on; } cup[rushCups];
  int lane, lives;
  float next, hold, shownY;
} rush;

static int rushY(int lane) { return UI_AT(92, 64) + lane * UI_AT(62, 50); }

static void rushBegin() {
  memset(&rush, 0, sizeof(rush));
  rush.lane = 1;
  rush.lives = 3;
  rush.next = 0.4f;
  rush.shownY = rushY(1);
}

static void rushMiss(const char *why) {
  playTones(gameCrashSound);
  if (--rush.lives <= 0) gameEnd(gameScore, why);
}

static void rushPlay(float dt) {
  if (gameHit & HIT_BOOT) rush.lane = (rush.lane + rushLanes - 1) % rushLanes;
  if (gameHit & HIT_MENU) rush.lane = (rush.lane + 1) % rushLanes;
  rush.shownY += (rushY(rush.lane) - rush.shownY) * min(1.0f, dt * 18);
  rush.hold -= dt;
  if ((gameHit & HIT_TARE) && rush.hold <= 0) {
    for (auto &c : rush.cup) {
      if (c.on) continue;
      c = {rush.lane, (float)rushRight - 12, true};
      rush.hold = 0.16f;
      playTones(gameDropSound);
      break;
    }
  }
  if ((rush.next -= dt) <= 0) {
    for (auto &g : rush.guest) {
      if (g.on) continue;
      g = {min(rushLanes - 1, (int)gameRandom(0, rushLanes)), (float)rushLeft, min(62.0f, 24 + gameScore * 0.7f) * gameRandom(0.8f, 1.25f), (int)gameRandom(0, 3), true, false};
      break;
    }
    rush.next = max(0.75f, 2.4f - gameScore * 0.05f) * gameRandom(0.7f, 1.2f);
  }
  for (auto &c : rush.cup) {
    if (!c.on) continue;
    c.x -= 250 * dt;
    for (auto &g : rush.guest) {
      if (!g.on || g.served || g.lane != c.lane || g.x < c.x - 14 || g.x > c.x + 14) continue;
      c.on = false;
      g.served = true;
      gameScore++;
      playTones(gamePointSound);
      break;
    }
    if (c.on && c.x < rushLeft - 10) {  // Nadie la agarró
      c.on = false;
      gameBurst(rushLeft, rushY(c.lane) - 10, 14, 120, gameCoffee);
      rushMiss("se cayeron las tazas");
      if (gameStage != GAME_PLAY) return;
    }
  }
  for (auto &g : rush.guest) {
    if (!g.on) continue;
    g.x += (g.served ? -190 : g.speed) * dt;
    if (g.x < rushLeft - 14) g.on = false;
    if (g.x < rushRight - 22) continue;
    for (auto &other : rush.guest) if (other.lane == g.lane) other.served = true;  // Se van todos los de esa barra
    rushMiss("los clientes se hartaron de esperar");
    if (gameStage != GAME_PLAY) return;
  }
}

static void rushGuest(float x, float y, int look, float anger, bool cup, float walk) {
  uint16_t skin = sprite.alphaBlend(constrain(anger, 0.0f, 1.0f) * 255, uiHigh, uiText1);
  float bob = fabsf(uiSin(walk)) * 2;
  gameTrapeze(x, y - 19 - bob, 11, 18 + bob, 17, look == 0 ? uiLow : (look == 1 ? uiNear : uiSteel));
  uiSpot(x, y - 26 - bob, 6, skin, 255);
  if (cup) gameCup(x + 13, y - 20 - bob, 10, 9, 0, uiText1, false);
}

static void rushDraw() {
  for (int i = 0; i < rushLanes; i++) {
    uiFill(rushLeft, rushY(i), rushRight - rushLeft, 2, i == rush.lane ? uiText1 : uiSteel);
    uiFill(rushLeft, rushY(i) + 2, rushRight - rushLeft, 5, uiTrack);
  }
  for (const auto &g : rush.guest)
    if (g.on) rushGuest(g.x, rushY(g.lane), g.look, (g.x - (rushRight - 204)) / 170, g.served, g.x * 0.25f);
  for (const auto &c : rush.cup) if (c.on) gameCup(c.x, rushY(c.lane) - 13, 16, 12, 1, uiText1);
  float y = rush.shownY;  // Barista, con delantal
  gameTrapeze(rushRight + 18, y - 24, 14, 24, 22, uiText1);
  gameTrapeze(rushRight + 18, y - 16, 10, 16, 15, gameRoast);
  uiSpot(rushRight + 18, y - 32, 7, gameCrema, 255);
  gameCup(rushRight + 2, y - 14, 15, 11, 1, uiText1, false);
  for (int i = 0; i < 3; i++) gameCup(uiRight - 52 + i * 24, 10, 14, 11, i < rush.lives, i < rush.lives ? uiText1 : uiGhost);
}

// ============================================================================
// TORRE DE TAZAS: soltar cada una encima de la anterior
// ============================================================================
const int towerKeep = 12, towerHigh = 20;
static struct {
  struct { float x, w; } cup[towerKeep];  // Las últimas; cup[n % towerKeep] es la n
  int count, streak;
  float x, w, swing, camera, flash;
} tower;

static void towerBegin() {
  memset(&tower, 0, sizeof(tower));
  tower.cup[0] = {WIDTH / 2, 130};
  tower.count = 1;
  tower.w = 130;
  tower.swing = gameRandom(0, 2);
}

static void towerPlay(float dt) {
  float speed = min(320.0f, 130 + tower.count * 7.0f), span = UI_AT(190, 240);
  tower.swing = fmodf(tower.swing + dt * speed / (2 * span), 2);
  tower.x = WIDTH / 2 + span * (tower.swing < 1 ? tower.swing * 2 - 1 : 3 - tower.swing * 2);
  tower.camera += (max(0, tower.count - UI_AT(5, 3)) * towerHigh - tower.camera) * min(1.0f, dt * 6);
  tower.flash = max(0.0f, tower.flash - dt * 2.5f);
  if (!gameHit) return;

  auto &under = tower.cup[(tower.count - 1) % towerKeep];
  float off = tower.x - under.x, y = HEIGHT - 12 - (tower.count + 1) * towerHigh + tower.camera;
  if (fabsf(off) < 5) {  // Perfecta: no pierde nada, y tres seguidas la ensanchan
    if (++tower.streak >= 3) tower.w = min(130.0f, tower.w + 8);
    tower.x = under.x;
    tower.flash = 1;
    playTones(gamePerfectSound);
  } else {
    tower.streak = 0;
    float keep = tower.w - fabsf(off);
    float edge = tower.x + (off > 0 ? 1 : -1) * tower.w / 2;  // Lo que sobresale se quiebra
    for (int i = 0; i < 16; i++) gameCrumb(edge - (off > 0 ? 1 : -1) * gameRandom(0, min(tower.w, fabsf(off))), y + gameRandom(0, towerHigh), gameRandom(-20, 20) + off * 0.5f, gameRandom(-40, 10), 1, uiText1);
    if (keep < 8) {
      playTones(gameCrashSound);
      gameEnd(gameScore, "se cayó la torre");
      return;
    }
    tower.x -= off / 2;
    tower.w = keep;
    playTones(gameDropSound);
  }
  tower.cup[tower.count++ % towerKeep] = {tower.x, tower.w};
  gameScore = tower.count - 1;
}

static void towerCup(float x, float y, float w, int which, float flash) {
  uint16_t tone = sprite.alphaBlend(flash * 255, TFT_WHITE, uiTone(uiSin(which * 0.45f)));
  gameTrapeze(x, y + 1, w, towerHigh - 2, max(4.0f, w * 0.84f), tone);
  gameTrapeze(x, y + 1, w, 3, w, uiText1);
  float px = x + w * 0.47f;
  gameLine(px, y + 6, px + 7, y + 7, tone);
  gameLine(px + 7, y + 7, px + 5, y + 14, tone);
  gameLine(px + 5, y + 14, px - 3, y + 15, tone);
}

static void towerDraw() {
  for (int i = max(0, tower.count - towerKeep); i < tower.count; i++) {
    float y = HEIGHT - 12 - (i + 1) * towerHigh + tower.camera;
    if (y < HEIGHT) towerCup(tower.cup[i % towerKeep].x, y, tower.cup[i % towerKeep].w, i, i == tower.count - 1 ? tower.flash : 0);
  }
  if (tower.camera < 12) uiFill(120, HEIGHT - 12 + tower.camera, WIDTH - 240, 2, uiSteel);
  if (gameStage == GAME_PLAY) towerCup(tower.x, HEIGHT - 12 - (tower.count + 1) * towerHigh + tower.camera - 12, tower.w, tower.count, 0);
}

// ============================================================================
// CANALIZACIÓN: tapar las fugas del café
// ============================================================================
static struct { float open[3], next, harm, shake; } leaks;  // open: segundos que lleva abierta, 0 = cerrada
// En Horizon las fugas van más separadas: se tapan tocándolas, y cada una cae en un tercio de la pantalla
const int leaksGap = UI_AT(110, 160), leaksTop = UI_AT(46, 22), leaksY = leaksTop + 46;
const int leaksX[3] = {WIDTH / 2 - leaksGap, WIDTH / 2, WIDTH / 2 + leaksGap};

static void leaksBegin() {
  memset(&leaks, 0, sizeof(leaks));
  leaks.next = 0.8f;
}

static void leaksPlay(float dt) {
  for (int i = 0; i < 3; i++) {
    if (!(gameHit & (i == 0 ? HIT_BOOT : (i == 1 ? HIT_TARE : HIT_MENU)))) continue;
    if (leaks.open[i] > 0) {
      leaks.open[i] = 0;
      gameScore++;
      gameBurst(leaksX[i], leaksY, 8, 70, uiText1);
      playTones(gamePointSound);
    } else {
      leaks.harm += 0.05f;
      leaks.shake = 1;
      playTones(gameBadSound);
    }
  }
  leaks.shake = max(0.0f, leaks.shake - dt * 4);
  if ((leaks.next -= dt) <= 0) {
    int at = min(2, (int)gameRandom(0, 3));
    for (int k = 0; k < 3 && leaks.open[at] > 0; k++) at = (at + 1) % 3;
    if (leaks.open[at] <= 0) {
      leaks.open[at] = 0.01f;
      playTones(gameHissSound);
    }
    leaks.next = max(0.36f, 1.3f - gameScore * 0.018f) * gameRandom(0.6f, 1.2f);
  }
  leaks.harm = max(0.0f, leaks.harm - dt * 0.008f);
  for (int i = 0; i < 3; i++) {
    if (leaks.open[i] <= 0) continue;
    leaks.open[i] += dt;
    leaks.harm += dt * (0.05f + 0.07f * leaks.open[i]);
    float side = (i - 1) * 60;
    gameCrumb(leaksX[i] + gameRandom(-3, 3), leaksY, side + gameRandom(-50, 50) * min(2.0f, leaks.open[i]), gameRandom(20, 90), 0.7f, uiHigh);
  }
  if (leaks.harm >= 1) gameEnd(gameScore, "se arruinó el shot");
}

static void leaksBasket(float cx, float top, float wide, float now, const float *open) {
  gameTrapeze(cx, top, wide, 40, wide * 0.93f, uiTrack);
  uiFill(cx - wide / 2 - 8, top, wide + 16, 5, uiText1);
  gameLine(cx - wide / 2, top, cx - wide * 0.465f, top + 40, uiSteel);
  gameLine(cx + wide / 2, top, cx + wide * 0.465f, top + 40, uiSteel);
  for (int i = 0; i < 25; i++) uiSpot(cx + (i - 12) * wide * 0.036f, top + 40, 1.6f, gameCrema, 255);
  // Los hilos de café que se juntan al centro
  for (int i = 0; i < 9; i++) {
    float x = (i - 4) * wide * 0.1f, px = cx + x, py = top + 42;
    for (int k = 1; k <= 10; k++) {
      float t = k / 10.0f, near = 1 - t * t * (3 - 2 * t), xx = cx + x * near + uiSin(now * 5 + i + t * 5) * 1.5f, yy = top + 42 + t * min(wide * 0.24f, UI_AT(1000.0f, 62.0f));
      uiLine(px, py, xx, yy, sprite.alphaBlend(t * 255, gameRoast, gameCrema), 255);
      px = xx;
      py = yy;
    }
  }
}

static void leaksDraw() {
  float now = millis() / 1000.0f, slip = leaks.shake * uiSin(now * 70) * 4;
  leaksBasket(WIDTH / 2 + slip, leaksTop, UI_AT(330, 480), now, leaks.open);
  gameLine(WIDTH / 2, UI_AT(166, 126), WIDTH / 2, UI_AT(190, 146), gameRoast);
  gameCup(WIDTH / 2, UI_AT(176, 140), 64, 34, fmodf(gameTime / 14, 1), uiText1);
  const char *names[] = {keyLeft(), "tara", keyRight()};
  for (int i = 0; i < 3; i++) {
    bool open = leaks.open[i] > 0;
    if (open) uiSpot(leaksX[i], leaksY - 6, 5 + min(9.0f, leaks.open[i] * 5), uiHigh, 255);
    uiDrawText(leaksX[i], leaksY - 20, font14, UI_AT(names[i], "toca"), open ? uiText1 : uiText2, UI_CENTER);
  }
  uiDrawText(uiRight - 108, 20, font14, "daño", uiText2, UI_RIGHT);
  gameBar(uiRight - 100, 12, 100, leaks.harm, uiTone(leaks.harm * 2 - 1));
}

// ============================================================================
// LISTA DE JUEGOS
// ============================================================================
struct GameInfo {
  void (*begin)();
  void (*play)(float dt);
  void (*draw)();
  const char *goal[2];                        // Qué hay que hacer
  const char *push, *boot, *tare, *menu;      // Qué hace cada control; "" = nada
  const char *unit;                           // Del marcador
  bool least;                                 // Gana el menor, en décimas de gramo
};

static const GameInfo gameInfo[] = {
  {moonBegin, moonPlay, moonDraw, {"baja la cápsula a la taza", "derecha y despacio"}, "motor", "izquierda", "", "derecha", "puntos", false},
  {flapBegin, flapPlay, flapDraw, {"pasa entre los portafiltros", "sin tocarlos"}, "golpecito: volar", "volar", "volar", "volar", "portafiltros", false},
  {exactBegin, exactPlay, exactDraw, {"presiona hasta 36.0 g", "sin ver el número"}, "pesar", "", "¡ya!", "", "g de error", true},
  {barsBegin, barsPlay, barsDraw, {"sigue la curva de presión", "30 segundos"}, "presión", "", "", "", "% en la curva", false},
  {rushBegin, rushPlay, rushDraw, {"un café para cada cliente", "antes de que lleguen"}, "", "subir", "servir", "bajar", "clientes", false},
  {towerBegin, towerPlay, towerDraw, {"apila las tazas", "lo que sobresale se quiebra"}, "", "soltar", "soltar", "soltar", "tazas", false},
  {leaksBegin, leaksPlay, leaksDraw, {UI_AT("tapa cada fuga con su botón", "tapa cada fuga tocándola"), "antes de arruinar el shot"}, "", "izquierda", "centro", "derecha", "fugas", false},
  {blindBegin, blindPlay, blindDraw, {"sirve tu dosis a ojo", "con café de verdad"}, "poner café", "", "¡ya!", "", "g de error", true},
};
static_assert(sizeof(gameInfo) / sizeof(gameInfo[0]) == GAME_COUNT, "Falta un juego en gameInfo");

static String gameScoreText(int game, int score) {
  if (score < 0) return "--";
  return gameInfo[game].least ? gameTenths(score) : String(score);
}

static void gameEnd(int score, const char *note) {
  gameScore = score;
  gameStage = GAME_OVER;
  gameTime = 0;
  strncpy(gameNote, note, sizeof(gameNote) - 1);
  int &best = gameRecords[gameOn];
  gameBest = gameInfo[gameOn].least ? best < 0 || score < best : score > max(0, best);
  if (gameBest) {
    best = score;
    prefs.putInt((String("game") + String(gameOn)).c_str(), best);
  }
  if (gameBest) playSound(SOUND_SHOT_PERFECT);
  else if (gameInfo[gameOn].least || gameOn == GAME_BARS) playSound(SOUND_SHOT_GOOD);
  else playTones(gameCrashSound);
}

// Cada juego en chiquito, para el menú. Cabe en un círculo de 85 pixeles de radio
static void gamePreview(int game, float cx, float cy) {
  float now = millis() / 1000.0f;
  switch (game) {
    case GAME_LANDER: {
      float fall = uiSin(now * 1.3f);
      gameCup(cx, cy + 46, 70, 28, 1, uiText1);
      moonCapsule(cx + uiSin(now * 0.9f) * 24, cy - 22 + fall * 18, uiCos(now * 0.9f) * 0.3f, 0.5f + 0.4f * uiCos(now * 1.3f), 1.7f);
      break;
    }
    case GAME_FLAPPY: {
      float x = cx + 80 - fmodf(now * 50, 160);
      if (x > cx - 62 && x < cx + 62) {
        gameColumn(x, 40, cy - 80, cy - 38, true);
        gameColumn(x, 40, cy + 38, cy + 80, false);
      }
      flapBean(cx - 8, cy + uiSin(now * 5) * 14, uiCos(now * 5) * 0.4f, now * 22, 1.5f);
      break;
    }
    case GAME_EXACT: guessRing(cx, cy, "36"); break;
    case GAME_BARS:
      uiToneCurve(cx - 80, cx + 80, 0, HEIGHT - 1, 4,
                  [=](int x) { float t = (x - cx) / 30 + now * 1.4f; return cy - 22 * uiSin(t) - 14 * uiSin(t * 0.43f); },
                  [=](int x) { return uiTone(uiSin((x - cx) / 50 + now)); });
      uiSpot(cx, cy - 22 * uiSin(now * 1.4f) - 14 * uiSin(now * 1.4f * 0.43f), 8, uiText1, 255);
      break;
    case GAME_RUSH:
      for (int i = 0; i < 3; i++) {
        float y = cy - 30 + i * 46, t = fmodf(now * 0.45f + i * 0.37f, 1);
        uiFill(cx - 80, y, 160, 3, uiSteel);
        if (t < 0.6f) gameCup(cx + 76 - t * 160, y - 15, 18, 14, 1, uiText1);
        rushGuest(cx - 70 + min(t, 0.6f) * 90 - max(0.0f, t - 0.6f) * 130, y, i, 0, t > 0.6f, now * 8);
      }
      break;
    case GAME_TOWER:
      for (int i = 0; i < 6; i++) towerCup(cx + uiSin(i * 2.1f) * 5 + uiSin(now * 1.5f) * i * 1.5f, cy + 52 - i * towerHigh, 84 - i * 7, i + (int)(now / 4), 0);
      towerCup(cx + uiSin(now * 2) * 40, cy - 80, 42, 6 + (int)(now / 4), 0);
      break;
    case GAME_LEAKS: {
      leaksBasket(cx, cy - 62, 140, now, NULL);
      int at = (int)(now * 1.2f) % 3;
      uiSpot(cx + (at - 1) * 44, cy - 24, 5 + fmodf(now * 1.2f, 1) * 5, uiHigh, 255);
      gameCup(cx, cy + 24, 54, 34, fmodf(now * 0.2f, 1), uiText1);
      break;
    }
    case GAME_BLIND:
      for (int i = 0; i < 5; i++) {
        float t = fmodf(now * 0.7f + i * 0.2f, 1);
        gameBean(cx + (uiHash(i + 9) - 0.5f) * 44, cy - 80 + t * t * 112, 9, now * 3 + i, gameRoast);
      }
      for (int i = 0; i < 6; i++) gameBean(cx - 22 + i % 3 * 22 - (i > 2 ? 0 : 3), cy + 58 - i / 3 * 14, 10, i * 1.3f, gameRoast);
      gameCup(cx, cy + 22, 88, 48, 0, uiText1);
      break;
  }
}

// ============================================================================
// PARTIDA
// ============================================================================
static void gameClose() {
  if (gameOn < 0) return;
  gameOn = -1;
  padClose();
  uiLayer();
  uiTuned = -1;  // La vista de abajo entra como cambio de canal
  wakeScreen();
}

// BOOT en menú > juegos
void gameOpen(int game) {
  if (coffeeBtnState || gameOn >= 0) return;
  gameOn = game;
  gameStage = GAME_READY;
  gameTime = 0;
  for (GameCrumb &c : gameCrumbs) c.life = 0;
  padOpen();
  gamePad = readGamePad();
  gameHit = 0;
  tareFunction();  // Tu mano empieza en cero
}

static void gameStart() {
  gameStage = GAME_PLAY;
  gameTime = gameScore = 0;
  for (GameCrumb &c : gameCrumbs) c.life = 0;
  gameInfo[gameOn].begin();
  gameHit = 0;
  playSound(SOUND_CONFIRM);
}

const int gameHintY = UI_AT(233, 176);
static int gameHint(int x, const char *button, const char *what) {
  return uiDrawText(uiDrawText(x, gameHintY, font14, button, uiText2) + 8, gameHintY, font14, what, uiText1) + 26;
}

// Horizon: lo que hace tocar la pantalla en cada juego
static const char *const gameTouch[] = {"a los lados: girar", "volar", "¡ya!", "", "una barra: servir ahí", "soltar", "la fuga: taparla", "¡ya!"};
static_assert(sizeof(gameTouch) / sizeof(gameTouch[0]) == GAME_COUNT, "Falta lo que hace el toque en un juego");

static void gameReadyDraw() {
  const GameInfo &g = gameInfo[gameOn];
  const int titleY = UI_AT(34, 26), noteY = UI_AT(208, 146);
  gamePreview(gameOn, UI_AT(430, 520), UI_AT(108, 90));
  uiDrawText(uiLeft, titleY, font18, gameNames[gameOn], uiText1);
  uiDrawText(uiLeft, titleY + UI_AT(26, 22), font14, g.goal[0], uiText2);
  uiDrawText(uiLeft, titleY + UI_AT(44, 40), font14, g.goal[1], uiText2);
  int y = UI_AT(112, 96);
  auto row = [&](const char *button, const char *what) {
    if (!*what) return;
    uiRow(uiLeft, 300, y, button, what, font14);
    y += UI_AT(22, 20);
  };
  row("báscula", g.push);
#ifdef PASCALE_HORIZON
  row(keyOk(), gameTouch[gameOn]);
#else
  row(keyLeft(), g.boot);
  row("tara", g.tare);
  row(keyRight(), g.menu);
#endif
  if (*g.push && !scaleConnected) uiDrawText(uiLeft, noteY, font14, "conecta la báscula para jugar", uiHigh);
  else if (gameRecords[gameOn] >= 0) uiDrawText(uiLeft, noteY, font14, String("récord ") + gameScoreText(gameOn, gameRecords[gameOn]) + " " + g.unit, uiEven);
  gameHint(gameHint(uiLeft, UI_AT("tara", keyOk()), "empezar"), keyMenu(), "salir");
}

static void gameOverDraw() {
  const GameInfo &g = gameInfo[gameOn];
  uiDim(0, max(0.22f, 1 - gameTime * 2.2f));
  gameCrumbsDraw();
  if (gameTime < 0.45f) return;
  if (g.least) guessResult();
  else uiDrawText(WIDTH / 2, gameOverY, font44, gameScoreText(gameOn, gameScore), uiText1, UI_CENTER);
  bool told = !g.least || gameTime > 1.1f;  // Primero se ve subir el peso
  if (told) {
    uiDrawText(WIDTH / 2, gameOverY + UI_AT(28, 26), font18, g.least ? gameScoreText(gameOn, gameScore) + " " + g.unit : String(g.unit), uiText1, UI_CENTER);
    uiDrawText(WIDTH / 2, gameOverY + UI_AT(56, 50), font14, gameNote, uiText2, UI_CENTER);
    String best = String("récord ") + gameScoreText(gameOn, gameRecords[gameOn]);
    uiDrawText(WIDTH / 2, gameOverY + UI_AT(84, 72), font14, gameBest ? String("¡nuevo récord!") : best, gameBest ? uiEven : uiText2, UI_CENTER);
  }
  gameHint(gameHint(uiLeft, UI_AT("tara", keyOk()), "otra vez"), keyMenu(), "salir");
}

static void gameDraw() {
  uiFrame = (uint16_t *)sprite.getPointer();
  uiLayer();
  sprite.fillSprite(TFT_BLACK);
  if (gameStage == GAME_READY) {
    gameReadyDraw();
    return;
  }
  gameInfo[gameOn].draw();
  if (gameStage == GAME_OVER) {
    gameOverDraw();
    return;
  }
  gameCrumbsDraw();
  if (!gameInfo[gameOn].least) uiDrawText(uiLeft, 26, font18, String(gameScore) + (gameOn == GAME_BARS ? "%" : ""), uiText1);
}

// En lugar de la vista normal. true = hay algo nuevo que mandar a la pantalla
bool gameUpdate() {
  static unsigned long last = 0, bothSince = 0;
  static float debt = 0;
  GamePad before = gamePad;
  gamePad = gamePadNow();
  gameHit |= (gamePad.boot && !before.boot ? HIT_BOOT : 0) | (gamePad.menu && !before.menu ? HIT_MENU : 0) | (gamePad.tare && !before.tare ? HIT_TARE : 0);
  if (gameHit || gamePad.boot || gamePad.menu) wakeScreen();

  bool both = gamePad.boot && gamePad.menu, leave = gamePad.leave && !before.leave;
  if (!both) bothSince = 0;
  else if (!bothSince) bothSince = millis();
  if (gameStage != GAME_PLAY && gameTime * 1000 > (gameStage == GAME_OVER ? gameLockMs : 250)) {
    if (gameHit & HIT_MENU && UI_AT(!touchKeys, false)) leave = true;
    else if (gameHit && (scaleConnected || !*gameInfo[gameOn].push)) gameStart();
  }
  if (coffeeBtnState) scene = 2;  // A ver el shot
  if (leave || coffeeBtnState || saver || (bothSince && millis() - bothSince > gameExitMs)) {
    bothSince = 0;
    if (leave) playSound(SOUND_MENU);
    gameClose();
    return false;
  }

  debt = min(debt + (millis() - last) / 1000.0f, 0.12f);  // Si se atrasa, va más lento en vez de brincar
  last = millis();
  if (debt < gameStep) return false;
  for (; debt >= gameStep; debt -= gameStep) {
    gameTime += gameStep;
    gameCrumbsStep(gameStep);
    if (gameStage == GAME_PLAY) gameInfo[gameOn].play(gameStep);
    gameHit = 0;
  }
  gameDraw();
  return true;
}
