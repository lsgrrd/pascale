// Menú de ajustes (vista 3). Se incluye desde ui.h.
// A la izquierda, las opciones en un tambor que gira. Un cable une la elegida con su vista en
// vivo: cada cambio manda un pulso por el cable que golpea la malla, y lo que se ve es lo mismo
// que luego hace la báscula (el pozo del peso, las figuras, el sonido).
#pragma once
#include "qr.h"

const int menuX = UI_AT(410, 510);       // Centro de la vista en vivo
const int menuInfoX = UI_AT(190, 220);   // Textos entre la lista y la vista
const int menuDrumY = UI_AT(114, 82);
const int menuDrumR = UI_AT(90, 64);     // Radio del tambor de opciones
const float menuDrumAngle = 0.4f;        // Giro entre una opción y la siguiente, en radianes
const int menuHintY = UI_AT(233, 176);   // Renglón que dice qué hace cada botón o gesto
const unsigned long menuPulseMs = 220;  // Lo que tarda el pulso en recorrer el cable

static const char *const menuNames[] = {"ratio", "dosis", "figuras", "sonido", "reposo", "tarifa", "backflush",
                                        "descalcificar", "calibrar", "wifi", "mqtt", "zenith", "juegos", "sistema"};
static_assert(sizeof(menuNames) / sizeof(menuNames[0]) == MENU_COUNT, "Falta el nombre de una opción");
static const char *const artNames[] = {"esfera", "semillas", "toro", "ondas", "cristal", "sol", "pozo",
                                       "túnel", "nudo", "galaxia", "hélice", "hipercubo", "atractor", "montaña"};
static_assert(sizeof(artNames) / sizeof(artNames[0]) == ART_COUNT && ART_COUNT == figureCount, "Falta el nombre de una figura");

// Lista que gira hasta la opción elegida. mask >= 0 le pone casillas. Devuelve dónde termina el
// texto de la elegida, para conectar el cable
static int uiDrum(const char *const *names, int count, int selected, int mask, float dt) {
  static float at = 0, slide = 0;
  static int lastCount = 0;
  if (count != lastCount) {  // Otra lista: entra de lado
    lastCount = count;
    at = selected;
    slide = 1;
  }
  slide -= slide * min(1.0f, dt * 10);
  float away = selected - at;
  away -= count * roundf(away / count);  // Por el camino corto
  at += away * min(1.0f, dt * 12);

  int end = uiLeft, middle = lroundf(at);
  for (int i = middle - 4; i <= middle + 4; i++) {
    float off = i - at;
    if (fabsf(off) > 3.4f) continue;
    int k = ((i % count) + count) % count;
    bool chosen = k == selected;
    float angle = off * menuDrumAngle, front = uiCos(angle);
    int x = uiLeft + (1 - front) * 14 - slide * 60, y = menuDrumY + menuDrumR * uiSin(angle);
    uint16_t ink = sprite.alphaBlend(255 * front * front * (1 - slide), chosen ? uiText1 : uiText2, TFT_BLACK);
    if (mask >= 0) {
      bool on = mask >> k & 1;
      sprite.drawRect(x, y - 5, 11, 11, ink);
      if (on) sprite.fillRect(x + 3, y - 2, 5, 5, ink);
      x += 18;
    }
    int right = uiDrawText(x, y + 6, chosen ? font18 : font14, names[k], ink);
    if (chosen) end = right;
  }
  return end;
}

// Cable de patch que cuelga y se mece al cambiar de opción. pulse: 0-1, por dónde va el golpe
static void uiMenuCable(float x0, float x1, float pulse, float dt, bool nudge) {
  static float sag = 16, speed = 0;
  if (nudge) speed += 170;
  speed += ((16 - sag) * 130 - speed * 7) * dt;
  sag = constrain(sag + speed * dt, -20.0f, 50.0f);
  auto yAt = [&](float t) { return menuDrumY + 2 * t + sag * 4 * t * (1 - t); };
  const int parts = 48;
  int flow = millis() / 90;
  for (int i = 0; i < parts; i++) {
    float t = i / (float)parts, next = (i + 1) / (float)parts;
    uiLine(x0 + (x1 - x0) * t, yAt(t), x0 + (x1 - x0) * next, yAt(next), (i + parts * 8 - flow % (parts * 8)) / 3 % 2 ? uiEven : uiGhost, 230);
  }
  sprite.fillRect(x0 - 3, yAt(0) - 2, 5, 5, uiText1);
  sprite.fillRect(x1 - 2, yAt(1) - 2, 5, 5, uiText1);
  if (pulse >= 0 && pulse < 1) uiSpot(x0 + (x1 - x0) * pulse, yAt(pulse), 4.5f, uiText1, 255);
}

// Una figura que se arma sola. Al apagarla estalla y queda en gris
static void uiMenuFigure(int kind, bool on, float light, float dt) {
  static UiArt a;
  static int shown = -1;
  if (kind != shown) {
    shown = kind;
    a.grow = 0;
    a.over = on ? 0 : 0.9f;
  }
  a.grow += (1.01f - a.grow) * min(1.0f, dt * 2.4f);
  a.grow = a.part = min(1.0f, a.grow);
  a.over += ((on ? 0 : 0.9f) - a.over) * min(1.0f, dt * 5);
  if (a.over < 0.02f) a.over = 0;
  a.kind = kind;
  uiFreeArt(a, dt);
  uiDrawFigure(a);
  if (a.over > 0.45f) {
    for (int i = 0; i < WIDTH * HEIGHT; i++) {
      if (uiFrame[i]) uiPut(uiFrame[i], uiGray((uint16_t)(uiFrame[i] >> 8 | uiFrame[i] << 8)) / 2);
    }
  } else {
    uiDim(0, light);
  }
  uiShift(menuX - artX);
}

// Cada semilla es un shot (o varios) desde la última limpieza. Al hacerla se van por el desagüe
static void uiMenuSeeds(int which, float count, int total, float dt) {
  static float shown[2], spin = 0;
  float &now = shown[which];
  now += (count - now) * min(1.0f, dt * 2.5f);
  spin += dt * (0.12f + min(6.0f, fabsf(now - count) * 0.3f));
  for (int i = 0; i < total; i++) {
    float part = sqrtf((i + 0.5f) / total), phi = i * 2.399963f + spin;
    float x = menuX + 92 * artScale * part * uiCos(phi), y = artY + 92 * artScale * part * uiSin(phi), full = constrain(now - i, 0.0f, 1.0f);
    uiSpot(x, y, 1.1f, uiGhost, 200);
    if (full > 0) uiSpot(x, y, 1 + (total > 60 ? 2.6f : 3.6f) * full, uiTone(2 * i / (float)total - 1), 255 * full);
  }
}

static void uiMenuSystem() {
  const int x = UI_AT(204, 236);
  int y = UI_AT(36, 20);
  auto row = [&](const char *label, const String &value, int on = -1) {  // on: casilla llena o vacía
    if (on >= 0) uiToggle(uiRight - 12, y - 11, 12, on);
    uiRow(x, uiRight - (on >= 0 ? 20 : 0), y, label, value, font14);
    y += UI_AT(28, 22);
  };
  // Con el flujo del último shot, cuánto antes avisa según lo aprendido
  float flow, grams;
  shotTrend(lastShot.weights, lastShot.samples, 3, flow, grams);
  row("wifi", wifiConnected ? String(wifiName) : String("sin conexión"), wifiConnected);
  row("ip", wifiConnected ? myIP.toString() : String("--"));
  row("mqtt", mqttConnected ? String(broker.host) : String("sin conexión"), mqttConnected);
  row("báscula", scaleConnected ? "conectada" : "sin conexión", scaleConnected);
  row("shots", String(coffeeShotCounter));
  row("avisa antes", lastShot.samples ? String(flow * (dripSeconds + reactionSeconds), 1) + " g" : String("--"));
  row("reinicio", uiLower(resetReason));
}

// Código QR de la red de la báscula. Los cuadros claros crecen del centro a la orilla; shown: 0-1
static void uiQrPanel(int left, int top, float shown) {
  static QrCode qr;
  static char made[portalKeySize + 1] = "";
  if (strcmp(made, portalKey)) {
    strcpy(made, portalKey);
    qr.make((String("WIFI:T:WPA;S:") + portalName + ";P:" + portalKey + ";;").c_str());
  }
  const int quiet = 4, cells = QrCode::size + quiet * 2, side = UI_AT(6, 4);  // quiet: la orilla clara que pide la cámara
  for (int y = 0; y < cells; y++) {
    for (int x = 0; x < cells; x++) {
      int qx = x - quiet, qy = y - quiet;
      if (qx >= 0 && qy >= 0 && qx < QrCode::size && qy < QrCode::size && qr.dark(qx, qy)) continue;
      float away = hypotf(x - cells / 2, y - cells / 2) / (cells * 0.71f);
      int size = lroundf(side * constrain(shown * 2 - away, 0.0f, 1.0f));
      if (size) sprite.fillRect(left + x * side + (side - size) / 2, top + y * side + (side - size) / 2, size, size, TFT_WHITE);
    }
  }
}

// Cambiar de red o de servidor MQTT: el celular entra a la red de la báscula con el código y ahí se
// escribe todo
static void uiNetScene() {
  static unsigned long last = 0;
  static float shown = 0;
  static int lastStep = -1;
  float dt = min(0.1f, (millis() - last) / 1000.0f), now = millis() / 1000.0f;
  if (millis() - last > 400) shown = 0;
  last = millis();
  const int x = uiLeft, panel = UI_AT(222, 148), panelX = UI_AT(uiRight - panel, 440), middle = panelX + panel / 2;
  int step = netStep;
  bool done = step == NET_DONE, failed = step == NET_FAILED, trying = step == NET_TRYING, code = step == NET_QR;
  shown = constrain(shown + (code ? dt : -dt) / 0.7f, 0.0f, 1.0f);

  if (step != lastStep && (done || failed)) uiWellKick = failed ? -700 : 500;
  lastStep = step;
  if (shown < 1) {  // La malla late mientras busca y se hunde con la señal al conectar
    float strength = constrain((wifiStrength + 92) / 45.0f, 0.0f, 1.0f);
    float part = done ? (netGoal == GOAL_MQTT ? 1 : 0.15f + 0.85f * strength) : (trying ? 0.4f + 0.3f * uiSin(now * 5) : (failed ? -0.25f : 0.12f));
    uiWell(part, 1, step == NET_OPENING || code ? WELL_OFF : WELL_PLAIN, failed ? 1 : (done ? 0 : -0.6f));
    uiShift(middle - wellX);
    uiDim(0, 1 - shown * 2);
  }
  if (shown > 0) uiQrPanel(panelX, (HEIGHT - panel) / 2, shown);

  const bool mqtt = netGoal == GOAL_MQTT;
  const char *steps[] = {"código", mqtt ? "datos" : "red", "listo"};
  int at = done ? 2 : (step <= NET_QR ? 0 : 1);
  const int headY = UI_AT(24, 18), titleY = UI_AT(76, 50), noteY = UI_AT(138, 100), rowStep = UI_AT(24, 22);
  uiDrawText(x, headY, font14, mqtt ? "mqtt" : "wifi", uiText2);
  for (int i = 2, right = panelX - 20; i >= 0; i--) {  // De derecha a izquierda
    right -= uiTextWidth(font14, steps[i]);
    uiDrawText(right, headY, font14, steps[i], at == i ? uiText1 : uiText2);
    uiToggle(right -= 16, headY - 11, 12, at >= i);
    right -= 10;
  }

  const int end = panelX - 20;
  String name = uiFit(font18, netTrying, end - x);
  auto title = [&](const String &first, const String &second) {
    uiDrawText(x, titleY, font18, first, uiText1);
    uiDrawText(x, titleY + 24, font18, second, uiText1);
  };
  if (code) {
    title("escanea el código", "con tu celular");
    uiDrawText(x, noteY, font14, "o entra a esta red", uiText2);
    uiRow(x, end, noteY + rowStep, "red", portalName);
    uiRow(x, end, noteY + rowStep * 2, "clave", portalKey);
  } else if (step == NET_PHONE) {
    title(mqtt ? "escribe los datos" : "elige tu red", "en el celular");
    uiDrawText(x, noteY, font14, "si no se abre sola, entra a", uiText2);
    uiDrawText(x, noteY + rowStep, font18, portalIp, uiText1);
  } else if (trying) {
    title("conectando con", name);
  } else if (failed) {
    if (netError == NET_NO_WIFI) title("sin wifi", "conéctala primero");
    else title(netError == NET_BAD_KEY ? (mqtt ? "usuario o clave mal" : "clave incorrecta") : (netError == NET_NOT_FOUND ? "no encuentro" : "no pude entrar a"), name);
    uiDrawText(x, noteY, font14, "corrígelo en el celular", uiText2);
  } else if (done) {
    title("conectada a", name);
    uiRow(x, end, noteY, mqtt ? "puerto" : "ip", mqtt ? String(broker.port) : myIP.toString(), font14);
    uiRow(x, end, noteY + UI_AT(22, 20), mqtt ? "usuario" : "señal", mqtt ? String(*broker.user ? broker.user : "sin usuario") : String(wifiStrength) + " dBm", font14);
    uiRow(x, end, menuHintY - UI_AT(24, 20), UI_AT(touchKeys ? "tara" : "boot o tara", keyOk()), "terminar", font14);
  } else {
    title("abriendo la red", "de la báscula");
  }
  uiRow(x, end, menuHintY - UI_AT(5, 2), keyMenu(), "salir", font14);
}

static void uiMenuScene() {
  static unsigned long last = 0, landed = 0;
  static int lastSpot = -1;
  static SoundVoice echo;  // Repite en silencio lo que suena, para dibujarlo
  static uint32_t heard = 0;
  float dt = min(0.1f, (millis() - last) / 1000.0f);
  last = millis();

  bool picking = menuLevel == MENU_PICK_FIGURES, asking = menuLevel == MENU_CONFIRM, choosing = menuLevel == MENU_PICK_GAME;
  float pulse = menuPressedAt ? (millis() - menuPressedAt) / (float)menuPulseMs : -1;
  if (menuPressedAt != landed && pulse >= 1) {
    landed = menuPressedAt;
    uiWellKick = 420;
  }
  if (soundHeardCount != heard) {
    heard = soundHeardCount;
    echo.start(soundHeard, millis());
  }
  float hz, loud;
  echo.read(millis(), hz, loud);

  // La vista en vivo. Primero, porque se dibuja en su lugar de siempre y luego se recorre
  String value, note, detail;
  const char *press = "cambiar";
  bool cable = true, small = false;
  auto well = [&](float part, float tone) {
    uiWell(part, 1, WELL_PLAIN, tone);
    uiShift(menuX - wellX);
  };
  auto cleaning = [&](bool descale, int doneAt, int every, int perSeed) {
    int count = coffeeShotCounter - doneAt, left = max(0, every - count);
    uiMenuSeeds(descale, min(count, every) / (float)perSeed, every / perSeed, dt);
    press = asking ? "sí, ya quedó" : "ya lo hice";
    small = asking;
    value = asking ? String("¿seguro?") : String(left);
    note = asking ? "empieza a" : (left ? (left == 1 ? "shot para" : "shots para") : "toca");
    detail = asking ? "contar de cero" : (left ? "el siguiente" : "hacerlo ya");
  };
  switch (menuItem) {
    case MENU_RATIO: {
      float part = targetRatio / ratios[ratioCount - 1];
      well(part, 0);
      uiNumber(menuX + 24, wellY + wellGoal * part + 4, String(targetWeight(), 1), font18);
      value = "1:" + String(targetRatio, 1);
      note = String(dose, 1) + " g de café";
      detail = String(targetWeight(), 1) + " g en taza";
      break;
    }
    case MENU_DOSE:  // El café que pongas en la báscula busca el aro de la dosis
      uiWell(scaleConnected ? weight : 0, dose, scaleConnected ? WELL_WEIGHT : WELL_OFF, 0);
      uiShift(menuX - wellX);
      uiNumber(menuX + 28, wellY + wellGoal + 6, String(dose, 1), font18);
      value = String(fabsf(weight) < 0.05f ? 0 : weight, 1);
      note = "en la báscula";
      detail = weight >= minDose && weight <= maxDose ? "¿es tu dosis?" : "pon el café";
      press = "fijar dosis";
      break;
    case MENU_FIGURES: {
      int active = 0;
      for (int i = 0; i < figureCount; i++) active += figures >> i & 1;
      int kind = picking ? menuFigure : figureAt(millis() / 2600);
      bool on = figures >> kind & 1;
      uiMenuFigure(kind, on, 1, dt);
      small = picking;
      value = picking ? (on ? "activa" : "apagada") : String(active);
      note = picking ? String(active) + " de " + String(figureCount) : "de " + String(figureCount);
      detail = "activas";
      press = picking ? (on ? "apagar" : "activar") : "elegir";
      break;
    }
    case MENU_SOUND:  // La malla es la bocina: se mueve con lo que está sonando
      uiWell(loud * 1.1f, 1, soundMode == SOUND_MODE_OFF ? WELL_OFF : WELL_PLAIN, (hz - E7) / 1600);
      uiShift(menuX - wellX);
      small = true;
      value = uiLower(soundModeNames[soundMode]);
      note = soundMode == SOUND_MODE_MAX ? "hasta las gotas" : (soundMode == SOUND_MODE_OFF ? "nada suena" : "solo avisos");
      break;
    case MENU_SAVER:
      uiMenuFigure(figureAt(millis() / 5200), true, saverMinutes ? 0.45f : 1, dt);
      small = !saverMinutes;
      value = saverMinutes ? String(saverMinutes) : String("nunca");
      note = saverMinutes ? (saverMinutes == 1 ? "minuto" : "minutos") : "";
      detail = saverMinutes ? "sin usarla" : "";
      break;
    case MENU_TARIFF: {
      float most = 0;
      for (const Tariff &t : tariffs) most = max(most, t.pesosPerKwh);
      well(tariffs[tariff].pesosPerKwh / most, tariff * 2.0f / (tariffCount - 1) - 1);
      value = uiPesos(1, 2);
      note = "por kWh";
      detail = uiLower(tariffs[tariff].name);
      break;
    }
    case MENU_BACKFLUSH:
      cleaning(false, backflushDoneAt, backflushEvery, 1);
      break;
    case MENU_DESCALE:
      cleaning(true, descaleDoneAt, descaleEvery, 5);
      break;
    case MENU_CALIBRATE:
      uiWell(scaleConnected ? weight : 0, calWeight, scaleConnected ? WELL_WEIGHT : WELL_OFF, 0);
      uiShift(menuX - wellX);
      uiNumber(menuX + 28, wellY + wellGoal + 6, String(calWeight), font18);
      value = String(fabsf(weight) < 0.05f ? 0 : weight, 1);
      note = "con una pesa";
      detail = "conocida";
      press = "empezar";
      break;
    case MENU_WIFI: {  // La señal hunde la malla, que late como una antena
      static unsigned long beat = 0;
      if (wifiConnected && millis() - beat > 1300) {
        beat = millis();
        uiWellKick += 160;
      }
      float strength = constrain((wifiStrength + 92) / 45.0f, 0.0f, 1.0f);
      if (wifiConnected) well(0.15f + 0.85f * strength, strength - 1);
      else {
        uiWell(0, 1, WELL_OFF, 0);
        uiShift(menuX - wellX);
      }
      small = true;
      value = uiFit(font18, wifiConnected ? wifiName : "sin conexión", uiRight - menuInfoX);
      note = !wifiConnected ? "buscando" : (strength > 0.6f ? "señal fuerte" : (strength > 0.3f ? "señal media" : "señal débil"));
      detail = wifiConnected ? String(wifiStrength) + " dBm" : uiFit(font14, wifiName, menuX - 103 - menuInfoX);
      press = "cambiar red";
      break;
    }
    case MENU_MQTT: {  // Cada mensaje que sale recorre el cable y golpea la malla
      unsigned long since = millis() - mqttSentAt;
      static unsigned long kicked = 0;
      if (mqttConnected && mqttSentAt && since < menuPulseMs) pulse = since / (float)menuPulseMs;
      else if (mqttConnected && mqttSentAt != kicked) {
        kicked = mqttSentAt;
        uiWellKick = 420;
      }
      uiWell(mqttConnected ? 0.45f : 0, 1, mqttConnected ? WELL_PLAIN : WELL_OFF, -0.35f);
      uiShift(menuX - wellX);
      small = true;
      value = mqttConnected ? "home assistant" : "sin conexión";
      note = uiFit(font14, broker.host, menuX - 103 - menuInfoX);
      detail = uiFit(font14, *broker.user ? broker.user : "sin usuario", menuX - 103 - menuInfoX);
      press = "cambiar";
      break;
    }
    case MENU_ZENITH: {  // Cada respuesta de la mini pantalla golpea la malla
      static unsigned long beat = 0;
      bool pairing = zenithPairing(), there = zenithConnected();
      if ((there || pairing) && millis() - beat > (pairing ? 500 : 1000)) {
        beat = millis();
        uiWellKick += pairing ? 240 : 160;
      }
      uiWell(there ? 0.8f : (pairing ? 0.25f : 0), 1, there || pairing ? WELL_PLAIN : WELL_OFF, there ? 0 : -0.6f);
      uiShift(menuX - wellX);
      small = true;
      value = pairing ? "enlazando" : (there ? "conectada" : "sin zenith");
      note = pairing ? "enciéndela" : (there ? "ya recibe" : "la pantalla");
      detail = pairing ? "quedan " + String((int)((zenithPairMs - (millis() - zenithPairAt)) / 1000)) + " s" : String(there ? "cada shot" : "para ver lejos");
      press = pairing ? "cancelar" : (there ? "enlazar otra" : "enlazar");
      break;
    }
    case MENU_GAMES: {
      gamePreview(choosing ? menuGame : millis() / 2600 % gameCount, menuX, menuDrumY);
      small = choosing;
      value = choosing ? gameScoreText(menuGame, gameRecords[menuGame]) : String(gameCount);
      note = choosing ? (gameRecords[menuGame] < 0 ? "sin récord" : gameInfo[menuGame].unit) : "para jugar";
      detail = choosing ? (gameRecords[menuGame] < 0 ? "todavía" : "tu récord") : "con la báscula";
      press = choosing ? "jugar" : "elegir";
      break;
    }
    default:
      uiMenuSystem();
      cable = false;
      press = "";
  }

  int spot = picking ? 100 + menuFigure : (choosing ? 200 + menuGame : menuItem);
  int end = choosing ? uiDrum(gameNames, gameCount, menuGame, -1, dt) : picking ? uiDrum(artNames, figureCount, menuFigure, figures, dt) : uiDrum(menuNames, MENU_COUNT, menuItem, -1, dt);
  if (cable) {
    uiMenuCable(end + 8, menuX - 103, pulse, dt, spot != lastSpot);
    uiDrawText(menuInfoX - (small ? 0 : 3), UI_AT(84, 58), small ? font18 : font44, value, uiText1);
    uiDrawText(menuInfoX, UI_AT(166, 126), font14, note, uiText2);
    uiDrawText(menuInfoX, UI_AT(184, 144), font14, detail, uiText2);
  }
  lastSpot = spot;

  auto hint = [](int x, const char *button, const char *what) {
    if (*what) uiDrawText(uiDrawText(x, menuHintY, font14, button, uiText2) + 8, menuHintY, font14, what, uiText1);
  };
  hint(uiLeft, keyNext(), asking ? "no" : UI_AT(touchKeys ? "recorrer" : "siguiente", "recorrer"));
  hint(menuInfoX, keyOk(), press);
  hint(menuX, keyMenu(), picking || asking || choosing ? "regresar" : "salir");
}
