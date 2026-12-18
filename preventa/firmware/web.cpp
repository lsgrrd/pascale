// La báscula en el navegador: el mismo simulador de simulator/sim.cpp, sin servidor y sin DOOM.
// La página llama a las funciones exportadas; ver public/js/sim.js
#define main simMain
static inline void tzset() {}
#include "../../simulator/sim.cpp"
#undef main

// El motor de DOOM no va en la página
uint8_t *doomScreen = nullptr;
uint16_t doomPalette[256];
char doomError[80] = "";
extern "C" bool doomStart(const char *) { return false; }
extern "C" bool doomStep(int, int) { return false; }

#define WEB(name) extern "C" __attribute__((export_name(name)))

static uint8_t pixels[WIDTH * HEIGHT * 4];
static uint16_t heard[2 * 256];  // Hz y volumen (0-10000) cada 4 ms
static int soundSteps = 0;
static bool bot = false;          // Juega sola
static float heats[600];          // La temperatura de cada segundo desde que se encendió la cafetera, las últimas 600
static int heatCount = 0;
static char text[256];            // Por aquí llegan los textos y sale el estado
static uint8_t zenithRgba[zenith::side * zenith::side * 4];

WEB("init") void webInit() {
  setenv("TZ", "UTC0", 1);  // sim.js ya da la hora local
  sprite.createSprite(WIDTH, HEIGHT);
  sprite.setSwapBytes(true);
  strcpy(wifiName, "cafe");
  strcpy(broker.host, "192.168.1.20");
  touchKeys = true;
  seed();
  zenithStart(true);
}

WEB("textAt") char *webText() { return text; }
WEB("width") int webWidth() { return WIDTH; }
WEB("height") int webHeight() { return HEIGHT; }
WEB("pixelsAt") uint8_t *webPixels() { return pixels; }
WEB("soundsAt") uint16_t *webSounds() { return heard; }
WEB("heatsAt") float *webHeats() { return heats; }
WEB("heatCount") int webHeatCount() { return heatCount; }
WEB("soundCount") int webSoundCount() { return soundSteps; }

// text trae la acción, un cero y su valor
WEB("act") void webAct() {
  std::string a = text, v = text + a.size() + 1;
  if (a == "solo") { bot = v == "1"; return; }
  if (a == "maquina") heatCount = 0;
  action(a, v);
}

// Juega sola, para los videos: presiona los botones y empuja la plataforma como lo haría alguien
static void botPlay() {
  static unsigned long wait = 0;
  if (gameOn < 0 || gameStage != GAME_PLAY) return;
  auto tap = [](int bits, int rest) {
    if (millis() < wait) return;
    padTapped = bits;
    padTapAt = millis();
    wait = millis() + rest;
  };
  if (gameOn == GAME_FLAPPY) {
    const auto *next = &flap.gate[0];
    for (auto &g : flap.gate) if (g.x > flapX - 34 && (next->x <= flapX - 34 || g.x < next->x)) next = &g;
    if (flap.y > next->gap + 12 && flap.vy > -40) tap(4, 190);
  } else if (gameOn == GAME_BARS) {
    padGrams = max(0.0f, barsAim(bars.now + 0.1f) + 0.5f * sinf(bars.now * 2.1f)) * barsGrams;
  } else if (gameOn == GAME_TOWER) {
    if (fabsf(tower.x - tower.cup[(tower.count - 1) % towerKeep].x) < 5) tap(4, 400);
  } else if (gameOn == GAME_RUSH) {
    int lane = -1;
    float far = -1;
    for (auto &g : rush.guest) {
      bool coming = false;
      for (auto &c : rush.cup) coming |= c.on && c.lane == g.lane;
      if (g.x > 0 && !g.served && !coming && g.x > far) { far = g.x; lane = g.lane; }
    }
    if (lane >= 0) tap(lane < rush.lane ? 1 : (lane > rush.lane ? 2 : 4), 200);
  }
}

// Avanza ms reales a la velocidad dada y dibuja
WEB("frame") void webFrame(double ms, double speed) {
  static double pending = 0, silent = 0;
  ms = constrain(ms, 0.0, 500.0);
  pending += ms * speed;
  while (pending >= 50) {
    unsigned long second = lastSecond;
    advance(50);
    pending -= 50;
    if (lastSecond != second) heats[heatCount++ % 600] = temp;
  }
  browseHistory(false);
  if (bot) botPlay();
  fakeMillis += (int)pending;
  render();
  fakeMillis -= (int)pending;
  const uint16_t *from = (uint16_t *)sprite.getPointer();
  int light = screenBrightness() * 256 / 0xD0;
  for (int i = 0; i < WIDTH * HEIGHT; i++) {
    uint16_t c = from[i] >> 8 | from[i] << 8;
    uint8_t *p = pixels + i * 4;
    p[0] = min(255, (c >> 11) * 255 / 31 * light >> 8);
    p[1] = min(255, (c >> 5 & 63) * 255 / 63 * light >> 8);
    p[2] = min(255, (c & 31) * 255 / 31 * light >> 8);
    p[3] = 255;
  }
  soundSteps = 0;
  for (silent += ms; silent >= 4 && soundSteps < 256; silent -= 4, soundClock += 4) {
    float hz, loud;
    voice.read(soundClock, hz, loud);
    heard[soundSteps * 2] = hz;
    heard[soundSteps++ * 2 + 1] = loud * 10000;
  }
}

// La Zenith con lo que le acaba de mandar la báscula: 240 x 240, RGBA
WEB("zenith") uint8_t *webZenith() {
  int light = drawZenith();
  for (int i = 0; i < zenith::side * zenith::side; i++) {
    uint16_t c = zenPixels[i];
    uint8_t *p = zenithRgba + i * 4;
    p[0] = (c >> 11) * light / 31;
    p[1] = (c >> 5 & 63) * light / 63;
    p[2] = (c & 31) * light / 31;
    p[3] = 255;
  }
  return zenithRgba;
}

WEB("state") void webState() {
  snprintf(text, sizeof text,
           "{\"scene\":%d,\"brewing\":%s,\"weight\":%.2f,\"target\":%.1f,\"timer\":%d,\"temp\":%.1f,\"alert\":%s,\"game\":%d,\"stage\":%d,\"score\":%d,\"saver\":%s,\"booting\":%s,\"sound\":%d,\"took\":%.1f}",
           scene, coffeeBtnState ? "true" : "false", (float)weight, targetWeight(), (int)timer, (float)temp, stopAlert ? "true" : "false",
           gameOn, gameStage, gameScore, saver ? "true" : "false", bootAt ? "true" : "false", soundMode, lastShot.samples > 1 ? uiShotSeconds(lastShot) : 0.0f);
}
