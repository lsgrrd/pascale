// `just test-tactil`: los botones táctiles con lecturas inventadas, y lo que hace cada uno en cada
// pantalla. Se incluye desde sim.cpp.
#pragma once
#include <random>

int touchFails = 0;
void expect(bool ok, const std::string &what) {
  printf("%s  %s\n", ok ? "bien " : "FALLA", what.c_str());
  touchFails += !ok;
}

// Cuatro cables distintos, con ruido, y un dedo que también sube un poco a los vecinos
struct TouchRig {
  TouchPads pads;
  std::mt19937 dice{7};
  std::string heard;                       // "P1 C1": qué pasó y en qué botón
  float rest[TOUCH_COUNT] = {31000, 27500, 34200, 29100}, finger[TOUCH_COUNT] = {}, now[TOUCH_COUNT] = {}, noise = 0.08f;
  unsigned long ms = 4294960000UL;         // El reloj da la vuelta a media prueba
  void run(int time) {
    std::normal_distribution<float> shake(0, 1);
    for (; time > 0; time -= touchSampleMs) {
      ms = (uint32_t)(ms + touchSampleMs);
      uint32_t raw[TOUCH_COUNT];
      for (int i = 0; i < TOUCH_COUNT; i++) {
        now[i] += (finger[i] - now[i]) * 0.5f;  // El dedo tarda en apoyarse
        float up = now[i];
        for (int k = 0; k < TOUCH_COUNT; k++) if (k != i) up += now[k] * 0.35f;
        raw[i] = rest[i] * (1 + (up + shake(dice) * noise) / 100);
      }
      pads.update(raw, ms, [&](int key, int what) { heard += std::string(heard.empty() ? "" : " ") + "PRLC"[what] + std::to_string(key); });
    }
  }
  std::string touch(int key, float rise, int time) {
    heard.clear();
    finger[key] = rise;
    run(time);
    finger[key] = 0;
    run(300);
    return heard;
  }
};

int touchTest(const std::string &shots) {
  setvbuf(stdout, NULL, _IOLBF, 0);
  for (float rise : {1.6f, 3.0f, 12.0f}) {
    TouchRig r;
    r.run(1000);
    bool ok = true;
    for (int k = 0; k < TOUCH_COUNT; k++) {
      std::string n = std::to_string(k);
      for (int i = 0; i < 20; i++) ok = ok && r.touch(k, rise, 120) == "P" + n + " C" + n;
    }
    char text[80];
    snprintf(text, sizeof text, "80 toques que suben %.1f %%: cada uno cuenta una vez y sin vecinos", rise);
    expect(ok, text);
  }
  { TouchRig r; r.run(1000); expect(r.touch(1, 3, 900) == "P1 L1 R1 R1" || r.heard == "P1 R1 L1 R1", "sostener avisa una vez, repite y no cuenta como toque al soltar "); }
  { TouchRig r; r.run(3600000); expect(r.heard.empty(), "una hora sin tocarla: nada"); }
  {
    TouchRig r;
    r.run(1000);
    for (int i = 0; i < 3600; i++) { for (float &v : r.rest) v *= 1 + 0.15f / 3600; r.run(1000); }
    for (int i = 0; i < 600; i++) { for (float &v : r.rest) v *= 1 - 0.05f / 600; r.run(1000); }
    expect(r.heard.empty() && r.touch(3, 2, 120) == "P3 C3", "sube 15 % en una hora y baja 5 % en diez minutos: nada, y sigue sintiendo");
  }
  {
    TouchRig r;
    r.run(1000);
    for (float &v : r.rest) v *= 1.03f;  // Cargador conectado
    r.run(4000);
    bool quiet = r.heard.empty();
    expect(quiet && r.touch(0, 2, 120) == "P0 C0", "todas saltan 3 % a la vez: nada, y a los pocos segundos vuelve a sentir");
    for (float &v : r.rest) v /= 1.03f;
    r.heard.clear();
    r.run(2000);
    quiet = r.heard.empty();
    expect(quiet && r.touch(0, 2, 120) == "P0 C0", "y al desconectarlo también");
  }
  {
    TouchRig r;
    r.run(1000);
    r.heard.clear();
    r.rest[2] *= 1.04f;  // Una gota encima
    r.run(25000);
    bool freed = !r.pads.down[2];
    expect(freed && r.touch(2, 2, 120) == "P2 C2", "una gota sobre un botón se olvida a los 20 s");
    r.rest[2] /= 1.04f;
    r.heard.clear();
    r.run(2000);
    bool quiet = r.heard.empty();
    expect(quiet && r.touch(2, 2, 120) == "P2 C2", "y al secarla vuelve a sentir");
  }
  {
    TouchRig r;
    r.finger[3] = 4;
    r.run(1500);
    r.finger[3] = 0;
    r.run(2000);
    expect(r.heard.empty() && r.touch(3, 2, 120) == "P3 C3", "encendida con un dedo puesto: se corrige al quitarlo");
  }
  {
    TouchRig r;
    r.run(1000);
    r.finger[0] = r.finger[2] = 3;
    r.run(400);
    expect(r.pads.down[0] && r.pads.down[2] && !r.pads.down[1] && !r.pads.down[3], "- y + juntos, para abrir puertas en DOOM");
  }

  // Lo que hace cada botón
  training = false;
  touchKeys = true;
  auto tap = [](int key, int what = TOUCH_CLICK) { touchEvent(key, TOUCH_PRESS); touchEvent(key, what); };
  machine("lista");
  clearScale();
  advance(500);
  scene = 2;
  targetRatio = 2;
  tap(TOUCH_PLUS); bool up = targetRatio == 2.5f;
  tap(TOUCH_MINUS); tap(TOUCH_MINUS);
  expect(up && targetRatio == 1.5f, "principal: + y - cambian el ratio");
  coffeeBtnState = 1; tap(TOUCH_PLUS); coffeeBtnState = 0;
  expect(targetRatio == 1.5f, "durante el shot el ratio no cambia");
  targetRatio = 2;
  extra = 18.2f; advance(2000);
  tap(TOUCH_TARE, TOUCH_LONG);
  expect(fabsf(dose - 18.2f) < 0.3f && !tareRequested && !tare, "principal: sostener tara fija la dosis, sin tarar");
  tap(TOUCH_TARE); bool asked = tareRequested || tare;
  advance(2000);
  expect(asked && fabsf(weight) < 0.2f, "principal: tara");
  saver = true;
  tap(TOUCH_PLUS);
  touchEvent(TOUCH_PLUS, TOUCH_REPEAT);
  expect(!saver && targetRatio == 2, "el toque que despierta la pantalla no hace nada más");
  tap(TOUCH_MODE);
  expect(scene == sceneOrder[1], "modo: siguiente pantalla");
  tap(TOUCH_MODE, TOUCH_LONG);
  expect(scene == 2, "sostener modo: a la principal");
  scene = 4; historyView = 0;
  for (int i = 0; i < 4; i++) { setPump(true); advance(15000); setPump(false); advance(12000); clearScale(); advance(500); }
  scene = 4; historyView = 0; browseHistory(false);
  tap(TOUCH_MINUS); tap(TOUCH_MINUS); int older = historyView;
  tap(TOUCH_PLUS);
  expect(historyCount() > 2 && older == 2 && historyView == 1, "historial: - es más viejo, + más nuevo");
  scene = 5; int unit = energyUnit, was = tariff;
  tap(TOUCH_PLUS); bool other = energyUnit != unit;
  tap(TOUCH_MINUS);
  expect(other && tariff != was, "consumo: + cambia la unidad, - la tarifa");
  scene = 3; menuLevel = MENU_LIST; menuItem = MENU_RATIO;
  touchEvent(TOUCH_PLUS, TOUCH_PRESS); touchEvent(TOUCH_PLUS, TOUCH_REPEAT); bool ran = menuItem == 2;
  tap(TOUCH_MINUS); bool back = menuItem == 1;
  menuItem = MENU_RATIO; tap(TOUCH_TARE);
  expect(ran && back && targetRatio == 2.5f, "menú: + y - recorren, sostener repite y tara elige");
  menuItem = MENU_BACKFLUSH; backflushDoneAt = coffeeShotCounter - 9;
  tap(TOUCH_TARE); tap(TOUCH_PLUS); bool no = menuLevel == MENU_LIST && backflushDoneAt == coffeeShotCounter - 9;
  tap(TOUCH_TARE); tap(TOUCH_TARE);
  expect(no && backflushDoneAt == coffeeShotCounter, "limpieza: pregunta, + dice que no, tara dice que sí");
  menuItem = MENU_CALIBRATE; tap(TOUCH_TARE); bool began = calStep == CAL_EMPTY;
  clearScale(); tap(TOUCH_TARE); for (int i = 0; i < 60; i++) advance(50);
  int weighed = calWeight; bool choosing = calStep == CAL_WEIGHT;
  tap(TOUCH_PLUS); bool more = calWeight > weighed; tap(TOUCH_MINUS);
  expect(began && choosing && more && calWeight == weighed, "calibrar: + y - eligen la pesa");
  tap(TOUCH_MODE);
  expect(!calStep && scene == 3, "calibrar: modo sale");
  render();
  menuItem = MENU_GAMES; tap(TOUCH_TARE); tap(TOUCH_TARE);
  bool opened = gameOn >= 0;
  auto play = [](int ms) { for (; ms > 0 && gameOn >= 0; ms -= 20) { fakeMillis += 20; gameUpdate(); } };
  play(600);
  padHeld = 2; play(100); padHeld = 0; play(100);
  bool started = gameOn >= 0 && gameStage == GAME_PLAY;
  padHeld = 8; play(100); padHeld = 0;
  bool left = gameOn < 0;
  int at = scene;
  touchEvent(TOUCH_MODE, TOUCH_CLICK);  // Soltar el botón con el que salió
  expect(opened && started && left && scene == at, "juegos: tara abre, + empieza, modo sale y soltarlo no cambia de pantalla");
  // Las luces: "-", modo, "+", tara
  auto lit = [] { std::string s; for (int i = 0; i < TOUCH_COUNT; i++) s += touchUseful(i) ? '1' : '0'; return s; };
  scene = 2; menuLevel = MENU_LIST; saver = false; std::string rest = lit();
  coffeeBtnState = 1; std::string brewing = lit(); coffeeBtnState = 0;
  expect(rest == "1111" && brewing == "0101", "luces: todas en la principal, solo modo y tara durante el shot");
  saver = true; std::string asleep = lit(); saver = false; scene = 1; std::string graph = lit();
  expect(asleep == "0000" && graph == "0101", "luces: apagadas en reposo, sin - y + donde no hacen nada");
  scene = 3; calStep = CAL_EMPTY; std::string empty = lit(); calStep = CAL_WEIGHT; std::string weight = lit(); calStep = CAL_MEASURING; std::string busy = lit(); calStep = CAL_OFF;
  expect(empty == "0101" && weight == "1111" && busy == "0100", "luces: guían cada paso de calibrar");
  netOpen = true; netStep = NET_QR; std::string code = lit(); netStep = NET_DONE; std::string joined = lit(); netOpen = false;
  expect(code == "0100" && joined == "0101", "luces: en wifi solo modo, y tara al terminar");
  int rising = 0, down = 0, level = 40;
  while (level != 255 && rising < 99) level = touchFade(level, 255), rising++;
  while (level != 40 && down < 999) level = touchFade(level, 40), down++;
  expect(rising * touchSampleMs <= 50 && down * touchSampleMs >= 200 && down * touchSampleMs <= 800, "luz al tocar: sube en " + std::to_string(rising * touchSampleMs) + " ms y baja en " + std::to_string(down * touchSampleMs));
  printf(touchFails ? "\n%d fallas\n" : "\nTodo bien\n", touchFails);
  if (shots.empty()) return touchFails > 0;

  // Las pantallas que nombran los botones
  auto hold = [](int ms) { for (; ms > 0; ms -= 50) { advance(50); render(); } };
  scene = 2; stepRatio(1); tap(TOUCH_MINUS); shoot(shots, "principal_ratio"); toastUntil = 0;
  scene = 3; menuLevel = MENU_LIST; menuItem = MENU_FIGURES; hold(2400); shoot(shots, "menu");
  menuItem = MENU_BACKFLUSH; hold(1500); tap(TOUCH_TARE); hold(1000); shoot(shots, "limpieza"); tap(TOUCH_MINUS);
  menuItem = MENU_CALIBRATE; tap(TOUCH_TARE); hold(2000); shoot(shots, "calibrar_1"); tap(TOUCH_TARE); hold(2000); cupLoad = 200; hold(2500); shoot(shots, "calibrar_2"); tap(TOUCH_MODE);
  for (int g : {0, 6}) { gameOpen(g); play(500); save(shots, g ? "juego_fugas" : "juego_luna"); gameClose(); }
  doomSides(); save(shots, "doom");
  return touchFails > 0;
}
