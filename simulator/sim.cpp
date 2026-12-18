// Simulador de la báscula: corre ui.h y la lógica de pascale.ino en la PC.
//   sim [carpeta] [broker]  servidor en http://localhost:8420; con broker lee la báscula real (solo lectura)
//   sim --png DIR           guarda cada vista como .ppm para revisarlas
//   sim --zenith DIR        prueba la mini pantalla y guarda lo que muestra
#include "Arduino.h"
#undef random
#include <TFT_eSPI.h>
#include <vector>
#include <map>
#include <fstream>
#include <sstream>
#include <chrono>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <signal.h>
#include ENV_FILE
#include "touch_keys.h"
#include "pascale_link.h"
#include "cups.h"
#include "live.h"

unsigned long fakeMillis = 1;
SerialT Serial;
SPIClass SPI;
#define PIN_LED 38
#define EEPROM_ADDRESS 0
#define EEPROM_CHECKSUM_ADDRESS 4
struct IPAddress { String toString() { return "192.168.1.50"; } };
struct Preferences { void putFloat(const char *, float) {} void putInt(const char *, int) {} void putBool(const char *, bool) {} };
struct { template <class T> void put(int, T) {} void commit() {} } EEPROM;
#include "sound.h"
SoundVoice voice;
uint32_t soundClock = 0;  // En ms reales: los sonidos no se aceleran con la velocidad
extern bool training;
extern int soundMode;
void playSound(uint8_t sound, uint16_t pitch) {
  SoundCue cue = {sound, pitch, 100};
  if (training || !soundFits(soundMode, cue)) return;
  voice.start(cue, soundClock);
  soundHeard = cue;
  soundHeardCount++;
}
struct ShotData;
bool appendHistory(const float *, const float *, int, float, float, uint32_t, float);
int readHistory(int, float *, float *, float &, float &, uint32_t &, float &);

#include "sketch.inc"
#include "ui.h"
std::string doomWadFile = "simulator/doom1.wad";
#define doomWadPath doomWadFile.c_str()
#include "doom_game.h"
#include "touch_screen.h"
#include "wifi_page.h"

// ---------------------------------------------------------------- DOOM y juegos
// El mismo motor, sin tarea aparte. Los botones llegan de la página; el pedal, de las teclas o
// de lo que pese la báscula simulada
int padHeld = 0, padTapped = 0;  // 1 boot, 2 menú, 4 tara, 8 modo (táctil: sale)
float padGrams = 0;
unsigned long padTapAt = 0;

GamePad readGamePad() {
  if (millis() - padTapAt > 160) padTapped = 0;
  int on = padHeld | padTapped;
  float grams = max(padGrams, scaleConnected ? (float)weight : 0);
  return {(on & 1) != 0, (on & 2) != 0, (on & 4) != 0, grams, grams, (on & 8) != 0};
}
bool doomHasWad() { return std::ifstream(doomWadFile).good(); }
bool doomPrepare(const char *&) { return true; }
bool doomReceive(float &) { return doomHasWad(); }
void doomKick() { doomWork(); }
bool doomBusy() { return false; }
void doomRelease() {}
void padOpen() { padHeld = padTapped = 0; padGrams = 0; }
void padClose() {
  padOpen();
  for (bool &ignore : touchIgnore) ignore = true;
}
void playTones(const Tone *tones) {
  SoundCue cue = {SOUND_CONFIRM, 1000, 100, tones};
  if (!training && soundMode != SOUND_MODE_OFF) voice.start(cue, soundClock);
}
extern "C" void doomYield() {}

// ---------------------------------------------------------------- WiFi de mentira
// La misma página que abre el celular, en /portal/. Aquí nada se conecta ni se guarda
struct FakeNetwork { const char *name; int strength; bool locked; };
const FakeNetwork fakeNetworks[] = {{"Casa", -51, true}, {"Casa_Ext", -68, true}, {"Cafetería \"La 5\"", -74, true}, {"Invitados", -79, false}, {"Vecino", -88, true}};
std::string fakeKey;

const FakeNetwork *fakeNetwork(const char *name) {
  for (const FakeNetwork &n : fakeNetworks) if (!strcmp(n.name, name)) return &n;
  return NULL;
}

void stepNet() {
  if (!netOpen) return;
  unsigned long since = millis() - netStepAt;
  if (netStep == NET_OPENING && since > 700) {
    strcpy(portalKey, "k7m2p9xw");
    netGo(NET_QR);
  } else if (netStep == NET_TRYING && since > 3500) {
    if (netGoal == GOAL_MQTT) {
      bool there = !strstr(netTrying, "lejos");
      if (there && strcmp(brokerTry.key, "incorrecta")) {
        broker = brokerTry;
        mqttConnected = true;
        netGo(NET_DONE);
      } else {
        netError = there ? NET_BAD_KEY : NET_NOT_FOUND;
        netGo(NET_FAILED);
      }
      return;
    }
    const FakeNetwork *n = fakeNetwork(netTrying);
    if (!n || fakeKey == "incorrecta") {
      netError = n ? NET_BAD_KEY : NET_NOT_FOUND;
      netGo(NET_FAILED);
    } else {
      strcpy(wifiName, n->name);
      wifiStrength = n->strength;
      wifiConnected = true;
      netGo(NET_DONE);
    }
  }
}

bool tryFakeBroker(const char *host, const char *port, const char *user, const char *key) {
  if (!netOpen || netStep == NET_TRYING || !readBroker(host, port, user, key)) return false;
  netGoal = GOAL_MQTT;
  netError = wifiConnected ? NET_NO_ERROR : NET_NO_WIFI;
  netGo(wifiConnected ? NET_TRYING : NET_FAILED);
  return true;
}

// La báscula publica cada 5 s, y cada 250 ms durante un shot
void stepMqtt() {
  if (!wifiConnected) mqttConnected = false;
  if (mqttConnected && millis() - mqttSentAt >= (coffeeBtnState ? 250 : 5000)) mqttSentAt = millis();
}

std::string urlDecode(const std::string &in) {
  std::string out;
  for (size_t i = 0; i < in.size(); i++) {
    if (in[i] == '+') out += ' ';
    else if (in[i] == '%' && i + 2 < in.size()) { out += (char)strtol(in.substr(i + 1, 2).c_str(), NULL, 16); i += 2; }
    else out += in[i];
  }
  return out;
}

bool tryFakeNetwork(const std::string &name, const std::string &key) {
  if (!netOpen || name.empty() || name.size() > 32 || (!key.empty() && (key.size() < 8 || key.size() > 64)) || netStep == NET_TRYING || netStep == NET_DONE) return false;
  strcpy(netTrying, name.c_str());
  fakeKey = key;
  netGoal = GOAL_WIFI;
  netError = NET_NO_ERROR;
  netGo(NET_TRYING);
  return true;
}

// ---------------------------------------------------------------- Historial en memoria
struct Saved { std::vector<float> w, t; float dose, ratio; uint32_t at; float finalWeight; };
std::vector<Saved> saved;

uint32_t replayStartedAt = 0;  // Fecha real del shot que se está repitiendo

bool appendHistory(const float *w, const float *t, int n, float d, float r, uint32_t at, float finalWeight) {
  if (replayStartedAt) lastShot.startedAt = at = replayStartedAt;
  saved.push_back({{w, w + n}, {t, t + n}, d, r, at, finalWeight});
  historySeq = saved.size();
  return true;
}

int readHistory(int back, float *w, float *t, float &d, float &r, uint32_t &at, float &finalWeight) {
  if (back >= (int)saved.size()) return 0;
  const Saved &s = saved[saved.size() - 1 - back];
  std::copy(s.w.begin(), s.w.end(), w);
  std::copy(s.t.begin(), s.t.end(), t);
  d = s.dose; r = s.ratio; at = s.at; finalWeight = s.finalWeight;
  return s.w.size();
}

// ---------------------------------------------------------------- Máquina simulada
// Una Gaggia sin PID: el termostato prende, se pasa, y la caldera se enfría sola hasta que vuelve a prender.
// Segundos desde que se enciende y grados, promedio de los calentamientos de reales.txt
const float brewSet = 93.4;
const float heatUp[][2] = {{0, 24}, {5, 24.6}, {70, 87.4}, {94, 83.6}, {111, 93.3}, {153, 88.4}, {172, 97.9}, {240, 91.2}, {256, 100.6}, {370, 91.9}, {388, 101.3}, {540, 91.8}};
float thermostat(float t) {
  const int n = sizeof(heatUp) / sizeof(*heatUp);
  float from = heatUp[n - 1][1], to = 101.2, k;
  if (t < heatUp[n - 1][0]) {
    int i = 0;
    while (t >= heatUp[i + 1][0]) i++;
    from = heatUp[i][1]; to = heatUp[i + 1][1];
    k = max(0.0f, t - heatUp[i][0]) / (heatUp[i + 1][0] - heatUp[i][0]);
  } else {
    const float on = 17, cycle = 187;  // Prendida 17 s de cada 187
    t = fmodf(t - heatUp[n - 1][0], cycle);
    if (t < on) k = t / on;
    else { std::swap(from, to); k = (t - on) / (cycle - on); }
  }
  return to > from ? from + (to - from) * k * (1.25f - 0.25f * k) : to + (from - to) * (expf(-2 * k) - expf(-2)) / (1 - expf(-2));  // Cae rápido y luego despacio
}
const float steadyAt = 1929;       // Ya caliente, a media bajada: unos 95 grados
float heaterAt = steadyAt;         // Segundos desde que se encendió
float boiler = thermostat(steadyAt), setpoint = brewSet, cupLoad = 0, coffee = 0, dripLeft = 0, extra = 0, tareOffset = 0;
float realFactor = scaleSetup;  // Cuentas por gramo de la celda; distinto de scaleFactor = descalibrada
unsigned long measureAt = 0;
float shotLength = 30, pace = 1;  // Segundos para llegar a 36 g; pace: 1 = ideal, menos = rápido
bool autoStop = false;
unsigned long brewStart = 0, tareAt = 0, lastSecond = 0;

float noise(float a) { return a * ((rand() % 2001) / 1000.0f - 1); }

float poured(float t, float length) { return 36 * uiPaceWeight(t / length); }

void setPump(bool on) {
  if (on == (bool)coffeeBtnState) return;
  coffeeBtnState = on;
  timer = 0;
  brewStart = fakeMillis;
  if (!on) dripLeft = coffee > 1 ? 36 / shotLength * 2.6f : 0;
  if (on) { coffee = dripLeft = 0; shotLength = (31 + noise(0.8f)) * pace; }
}

// ---------------------------------------------------------------- Datos reales (reales.txt y MQTT)
struct RealShot { int number; uint32_t at; float dur, finalWeight; std::vector<std::pair<float, float>> weights; std::vector<float> temps; };
struct RealHeat { uint32_t at; std::vector<float> temps; };
std::vector<RealShot> realShots;
std::vector<RealHeat> realHeats;
std::vector<EnergyDay> realDays;
const int tempsBefore = 2400;  // Segundos de temperatura antes de cada shot

enum Source { SIMULATED, LIVE, REPLAY_SHOT, REPLAY_HEAT };
Source source = SIMULATED;
int replayIndex = 0;
bool training = false;  // Aprendiendo de los shots reales al arrancar
float replayAt = 0;   // Segundos desde que empezó el shot o el encendido
Live live;
struct { bool any; float tmp, w, t, ls, b, s, rssi, d, r; bool tmpOk; } liveState;
std::vector<float> liveTemps;  // Un registro por segundo desde que abrió el simulador
std::vector<bool> liveBrew;
time_t liveSecond = 0;

// Home Assistant recibe la temperatura cada 5 s y la báscula la mide cada segundo: une los escalones
void smooth(std::vector<float> &t) {
  for (size_t last = 0, i = 1; i < t.size(); i++) {
    if (t[i] == t[last]) continue;
    size_t from = max(last, i > 5 ? i - 5 : 0);
    float a = t[last], b = t[i];
    for (size_t k = from + 1; k < i; k++) t[k] = a + (b - a) * (k - from) / (i - from);
    last = i;
  }
}

void loadReal(const std::string &path) {
  std::ifstream f(path);
  std::string line, kind;
  while (std::getline(f, line)) {
    std::istringstream head(line);
    head >> kind;
    if (kind == "shot") {
      RealShot s;
      int weights, temps;
      head >> s.number >> s.at >> s.dur >> weights >> temps;
      s.weights.resize(weights);
      s.temps.resize(temps);
      for (auto &p : s.weights) f >> p.first >> p.second;
      for (auto &t : s.temps) f >> t;
      smooth(s.temps);
      realShots.push_back(s);
    } else if (kind == "encendido") {
      RealHeat h;
      int temps;
      head >> h.at >> temps;
      h.temps.resize(temps);
      for (auto &t : h.temps) f >> t;
      smooth(h.temps);
      realHeats.push_back(h);
    }
    if (kind == "dia") {  // fecha, grados subidos, segundos caliente, shots
      EnergyDay day = {};
      float climbed;
      head >> day.date >> climbed >> day.hotSeconds >> day.shots;
      day.kwh = climbed * boilerKjPerDegree / 3600;
      realDays.insert(realDays.begin(), day);
    }
    kind.clear();
  }
}

float weightAt(const RealShot &s, float t) {
  if (t <= s.weights.front().first) return s.weights.front().second;
  for (size_t i = 1; i < s.weights.size(); i++) {
    auto a = s.weights[i - 1], b = s.weights[i];
    if (t > b.first) continue;
    if (fabs(b.second - a.second) > 20) return a.second;  // Quitaron la taza: no inventar una rampa
    return a.second + (b.second - a.second) * (t - a.first) / max(0.01f, b.first - a.first);
  }
  return s.weights.back().second;
}

float tempAt(const std::vector<float> &temps, float t) {
  return temps[constrain((int)t, 0, (int)temps.size() - 1)];
}

// Historial con los shots reales anteriores a count
void loadNewest() {
  lastShot.samples = readHistory(0, lastShot.weights, lastShot.temps, lastShot.dose, lastShot.ratio, lastShot.startedAt, lastShot.finalWeight);
  previousShot.samples = readHistory(1, previousShot.weights, previousShot.temps, previousShot.dose, previousShot.ratio, previousShot.startedAt, previousShot.finalWeight);
}

void realHistory(int count) {
  static float w[maxShotSamples], t[maxShotSamples];
  saved.clear();
  historySeq = 0;
  replayStartedAt = 0;
  lastShot.samples = previousShot.samples = 0;
  for (int k = 0; k < count; k++) {
    const RealShot &s = realShots[k];
    int n = min(maxShotSamples, (int)(s.dur * 10));
    for (int i = 0; i < n; i++) { w[i] = weightAt(s, i / 10.0f); t[i] = tempAt(s.temps, tempsBefore + i / 10.0f); }
    appendHistory(w, t, n, 18, 2, s.at, s.finalWeight);
  }
  loadNewest();
}

void step();
void clearScale();

// El mantenimiento no se publica por MQTT: sin avisos en vez de inventarlos
void setCounter(int shots) { coffeeShotCounter = backflushDoneAt = descaleDoneAt = shots; }

// Cierra un shot a medias, sin aprender de él
void closeShot() {
  float drip = dripSeconds, react = reactionSeconds;
  setPump(false);
  recordShot();
  fakeMillis += settleMs + 1000;
  recordShot();
  dripSeconds = drip; reactionSeconds = react;
}

// Solo los días anteriores a hoy: lo de hoy se cuenta desde que abre el simulador
void realEnergy() {
  memset(energy, 0, sizeof(energy));
  energy[0].date = localDate(0);
  int n = 1;
  for (const EnergyDay &day : realDays) if (n < energyDays && day.date < energy[0].date) energy[n++] = day;
  idleSeconds = 0;
}

void resetReal(Source s) {
  closeShot();
  realEnergy();
  source = s;
  clearScale();
  tempSensorOk = scaleConnected = wifiConnected = true;
  dose = 18; targetRatio = 2;
  timer = 0; weight = 0;
  currentShot.samples = 0; currentShotSaved = false;
  boilerOff = false;
  startupTime = 100000;  // La báscula ya llevaba horas encendida
  heatingSince = 0;
  historyView = 0; scene = 2;
}

void startLive() {
  setPump(false);
  resetReal(LIVE);
  realHistory(realShots.size());
  int n = liveTemps.size();
  for (int i = 0; i < maxRecords; i++) {
    int k = n - maxRecords + i;
    records[i] = k >= 0 ? liveTemps[k] : 0;
    brewRecords[i] = k >= 0 && liveBrew[k];
  }
  recordIndex = 0;
  if (liveState.any && liveState.tmp < coldTemp) boilerOff = true;
}

void startReplayShot(int k) {
  if (k < 0 || k >= (int)realShots.size()) return;
  setPump(false);
  resetReal(REPLAY_SHOT);
  realHistory(k);
  replayIndex = k;
  replayAt = -3;
  replayStartedAt = realShots[k].at;
  for (int i = 0; i < maxRecords; i++) {
    records[i] = tempAt(realShots[k].temps, tempsBefore - 3 - maxRecords + i);
    brewRecords[i] = false;
  }
  recordIndex = 0;
  setCounter(realShots[k].number - 1);
}

void startReplayHeat(int k) {
  if (k < 0 || k >= (int)realHeats.size()) return;
  setPump(false);
  resetReal(REPLAY_HEAT);
  realHistory(realShots.size());
  replayIndex = k;
  replayAt = 0;
  for (int i = 0; i < maxRecords; i++) { records[i] = realHeats[k].temps[0]; brewRecords[i] = false; }
  recordIndex = 0;
  boilerOff = true;
  if (realShots.size()) setCounter(realShots.back().number);
}

void pollLive() {
  live.poll_([](const std::string &json) {
    liveState.tmpOk = jsonNumber(json, "tmp", liveState.tmp);
    for (auto f : std::initializer_list<std::pair<const char *, float *>>{{"w", &liveState.w}, {"t", &liveState.t}, {"ls", &liveState.ls},
         {"b", &liveState.b}, {"s", &liveState.s}, {"rssi", &liveState.rssi}, {"d", &liveState.d}, {"r", &liveState.r}})
      jsonNumber(json, f.first, *f.second);
    bool first = !liveState.any;
    liveState.any = true;
    if (first && source == LIVE) startLive();
  });
  if (liveState.any && time(nullptr) != liveSecond) {
    liveSecond = time(nullptr);
    liveTemps.push_back(liveState.tmp);
    liveBrew.push_back(liveState.b > 0);
    if (liveTemps.size() > 4000) { liveTemps.erase(liveTemps.begin(), liveTemps.begin() + 2000); liveBrew.erase(liveBrew.begin(), liveBrew.begin() + 2000); }
  }
}

bool liveFresh() { return live.lastMessage && time(nullptr) - live.lastMessage < 20; }

// Pone en las variables del sketch lo que midió la báscula de verdad. true si sigue habiendo datos
bool stepReal() {
  tare = tareRequested = false;  // Aquí no se manda nada a la báscula
  if (source == LIVE) {
    if (!liveState.any) return false;
    temp = liveState.tmp;
    tempSensorOk = liveState.tmpOk;
    scaleConnected = wifiConnected = mqttConnected = liveFresh();
    wifiStrength = liveState.rssi;
    weight = liveState.w;
    setPump(liveState.b > 0);
    timer = liveState.t;
    lastShotTime = liveState.ls;
    dose = liveState.d; targetRatio = liveState.r;
    setCounter(liveState.s);
    counterIncremented = true;  // La cuenta la lleva la báscula
    return true;
  }
  replayAt += 0.05f;
  if (source == REPLAY_HEAT) {
    weight = 0;
    temp = tempAt(realHeats[replayIndex].temps, replayAt);
    return replayAt < realHeats[replayIndex].temps.size();
  }
  const RealShot &s = realShots[replayIndex];
  temp = tempAt(s.temps, tempsBefore + replayAt);
  weight = weightAt(s, replayAt);
  setPump(replayAt >= 0 && replayAt < s.dur);
  if (coffeeBtnState) lastShotTime = timer = (int)replayAt;
  return tempsBefore + replayAt < s.temps.size();
}

// Un paso de 50 ms: lo que en la báscula hacen las tareas de peso, tiempo y temperatura
void step() {
  fakeMillis += 50;
  if (source != SIMULATED) {
    bool more = stepReal();
    float drip = dripSeconds, react = reactionSeconds;
    recordShot();
    if (source == REPLAY_SHOT) {
      reactionSeconds = react;  // En esos shots reaccionaste al aviso viejo
      if (!training) dripSeconds = drip;
    }
    if (fakeMillis - lastSecond >= 1000) {
      lastSecond = fakeMillis;
      if (more) { recordTemperature(); startupTime++; trackHeating(); trackEnergy(); }
    }
    return;
  }
  float seconds = (fakeMillis - brewStart) / 1000.0f;
  if (coffeeBtnState) {
    timer = seconds;
    lastShotTime = timer;
    coffee = poured(seconds, shotLength);
    if (autoStop && stopAlert && fakeMillis - stopAlertAt >= 450) { setPump(false); autoStop = false; }
  } else {
    coffee += dripLeft * 0.07f;
    dripLeft *= 0.93f;
  }
  heaterAt += 0.05f;
  if (setpoint == brewSet) boiler = thermostat(heaterAt);
  else boiler += (setpoint - boiler) * 0.0004f;
  temp = boiler + 0.15f * sinf(fakeMillis / 9000.0f) - (coffeeBtnState ? min(0.8f, seconds * 0.05f) : 0);
  if (tareRequested) {
    if (!tareAt) { tareAt = fakeMillis; tare = true; }
    weight = 0;
    if (fakeMillis - tareAt > 700) {
      tareOffset = cupLoad + coffee + extra;
      tareAt = 0;
      tare = tareRequested = false;
    }
  } else {
    weight = scaleConnected ? (cupLoad + coffee + extra - tareOffset) * realFactor / scaleFactor + noise(0.03f) : 0;
  }
  if (calStep != CAL_MEASURING) measureAt = 0;
  else if (!measureAt) measureAt = fakeMillis;
  else if (fakeMillis - measureAt > 2000) finishCalibration(realFactor * (cupLoad + extra - tareOffset) / calWeight, 0.1f);
  recordShot();
  if (fakeMillis - lastSecond >= 1000) {
    lastSecond = fakeMillis;
    recordTemperature();
    startupTime++;
    trackHeating();
    if (!boilerOff && startupTime - heatingSince == preheatSeconds) playSound(SOUND_PREHEAT_DONE);
    trackEnergy();
  }
}

unsigned long bootAt = 0;  // 0 = ya encendió

void render() {
  if (bootAt) {
    if (uiBoot(fakeMillis - bootAt)) return;
    bootAt = 0;
    uiTuned = -1;  // La primera vista entra como cambio de canal
    return;
  }
  resetCounterFlag();
  const ShotData &compare = currentShotSaved ? previousShot : lastShot;
  checkAndIncrementCoffeeShotCounter();
  updateCupDetection();
  trackActivity();
  updateCalibration();
  updateNetSetup();
  stepNet();
  stepMqtt();
  if (doomState != DOOM_OFF) {
    doomUpdate();
    return;
  }
  if (gameOn >= 0) {
    gameUpdate();
    return;
  }
  uiRender(compare);
  shotSounds(coffeeBtnState, uiArt.part * targetWeight(), targetWeight(), uiArt.ahead, uiArt.eclipse,
             stopAlert ? millis() - stopAlertAt + 1 : 0, millis());
}

#include "zenith_sim.h"

void advance(int ms) {
  for (; ms > 0; ms -= 50) { step(); resetCounterFlag(); checkAndIncrementCoffeeShotCounter(); updateCupDetection(); stepZenith(); }
}

void clearScale() { cupLoad = coffee = dripLeft = extra = tareOffset = 0; tare = tareRequested = false; tareAt = 0; }

void fillTemps(float (*at)(int)) {
  for (int i = 0; i < maxRecords; i++) { records[i] = at(i); brewRecords[i] = false; }
  recordIndex = 0;
}

void machine(const std::string &name) {
  closeShot();
  clearScale();
  currentShot.samples = 0;
  boilerOff = false;
  heatingSince = 0;
  if (name == "fria") {
    fillTemps([](int) { return 24.0f; });
    heaterAt = 0; boiler = 24; setpoint = brewSet; startupTime = 5000; boilerOff = true;
  } else if (name == "vapor") {
    fillTemps([](int i) { return i < 420 ? thermostat(steadyAt - 420 + i) : 93.4f + 38 * (1 - expf(-(i - 420) / 55.0f)); });
    boiler = 131.4; setpoint = 131.4; startupTime = 2000;
  } else {
    fillTemps([](int i) { return thermostat(steadyAt - maxRecords + i) - (i > 250 && i < 281 ? min(0.8f, (i - 250) * 0.05f) : 0); });
    for (int i = 250; i < 279; i++) brewRecords[i] = true;
    heaterAt = steadyAt; boiler = thermostat(heaterAt); setpoint = brewSet; startupTime = 2000;
  }
}

void seed() {
  source = SIMULATED;
  replayStartedAt = 0;
  saved.clear();
  currentShot.samples = 0;
  currentShotSaved = false;
  dose = 18; targetRatio = 2;
  tempSensorOk = true;
  scaleFactor = realFactor = scaleSetup;
  wakeScreen();
  srand(7);
  static float w[maxShotSamples], t[maxShotSamples];
  uint32_t at = time(nullptr) - 9 * 86400;
  for (int k = 0; k < 12; k++) {
    float length = 31 + noise(6), target = 33 + noise(2.5f);
    int n = 0;
    while (n < maxShotSamples && (n < 100 || w[n - 1] < target)) {
      w[n] = poured(n / 10.0f, length) + noise(0.04f);
      t[n] = 93.4f - min(0.8f, n * 0.005f) + noise(0.05f);
      n++;
    }
    appendHistory(w, t, n, 18, 2, at, w[n - 1] + 36 / length * 2);
    at += 60000 + rand() % 15000;
  }
  loadNewest();
  coffeeShotCounter = 128;
  idleSeconds = 0;
  for (int i = 0; i < energyDays; i++) {
    float hours = i == 3 || i == 9 ? 0 : 2 + (i * 37 % 11);
    energy[i] = {localDate(i), hours * 0.063f, (uint32_t)(hours * 3600), (uint16_t)(hours > 0 ? 1 + i % 3 : 0), (uint16_t)(hours > 0 ? (1 + i % 3) * 180 : 0)};
  }
  backflushDoneAt = 100;
  descaleDoneAt = 0;
  scaleConnected = wifiConnected = mqttConnected = true;
  wifiStrength = -52;
  resetReason = "Encendido";
  machine("lista");
}

// ---------------------------------------------------------------- Acciones
void action(const std::string &a, const std::string &v) {
  float n = atof(v.c_str());
  if (a == "tactil") { touchKeys = n > 0; return; }
  if (a == "doom") { scene = 3; menuItem = MENU_SYSTEM; menuLevel = MENU_LIST; calStep = CAL_OFF; netOpen = false; wakeScreen(); doomTap(doomTaps); return; }
  if (a == "juego") { scene = 3; menuItem = MENU_GAMES; menuLevel = MENU_PICK_GAME; calStep = CAL_OFF; netOpen = false; wakeScreen(); doomClose(); gameClose(); gameOpen(menuGame = constrain((int)n, 0, gameCount - 1)); return; }
  if (doomState != DOOM_OFF || gameOn >= 0) {
    int tap = a == "boot" ? 1 : (a == "menu" ? 2 : (a == "tara" ? 4 : 0));
    const int touched[TOUCH_COUNT] = {1, 8, 2, 4};
    if (a == "toque") tap = touched[(int)n & 3];
    if (a == "toquelargo") return;
    if (a == "botones") { padHeld = (int)n & 7; return; }
    if (a == "pedal") { padGrams = n; return; }
    if (tap) { padTapped = tap; padTapAt = millis(); return; }
    if (a == "vista" || a == "principal" || a == "arranque" || a == "reposo") { doomClose(); gameClose(); }
    else if (a == "dosis" || a == "mantenimiento" || a == "silencio") return;
  }
#ifdef PASCALE_HORIZON
  if (a == "dedo") {  // v: "x_y_1" mientras toca la pantalla y "x_y_0" al soltar
    int x = 0, y = 0, down = 0;
    if (sscanf(v.c_str(), "%d_%d_%d", &x, &y, &down) != 3) return;
    screenTouch(down, x, y);
    return;
  }
#endif
  if (a == "envivo") { startLive(); return; }
  if (a == "shotreal") { startReplayShot(n); return; }
  if (a == "encendidoreal") { startReplayHeat(n); return; }
  for (const char *k : {"palanca", "shot", "maquina", "taza", "peso", "temp", "bascula", "wifi", "sensor", "contador", "descalibrar"})
    if (a == k && source != SIMULATED) { closeShot(); seed(); break; }  // Vuelve a la máquina simulada
  if (a == "boot" && scene == 3 && menuItem == MENU_CALIBRATE && source != SIMULATED) { closeShot(); seed(); }  // Calibrar necesita pesas de mentira
  if (a == "palanca") { autoStop = false; setPump(!coffeeBtnState); }
  else if (a == "shot") { setPump(false); clearScale(); setPump(true); autoStop = true; }
  else if (a == "menu") menuClick();
  else if (a == "principal") menuLongPress();
  else if (a == "vista") { wakeScreen(); calStep = CAL_OFF; netOpen = false; scene = (int)n; historyView = 0; historyClickAt = 0; historyAnimAt = millis(); playSound(SOUND_CHANNEL, channelPitch()); }
  else if (a == "sonido") playSound((int)n);
  else if (a == "tara") tareClick();
  else if (a == "boot") bootClick();
  else if (a == "toque" || a == "toquelargo") {  // n: TouchKey
    touchEvent((int)n & 3, TOUCH_PRESS);
    touchEvent((int)n & 3, a == "toque" ? TOUCH_CLICK : TOUCH_LONG);
  }
  else if (a == "dosis") bootDoubleClick();
  else if (a == "mantenimiento") bootLongPress();
  else if (a == "silencio") nextSoundMode();
  else if (a == "reposo") { saver = true; calStep = CAL_OFF; netOpen = false; }
  else if (a == "descalibrar") realFactor = scaleFactor * 1.03f;
  else if (a == "maquina") { machine(v); if (v == "vapor") playSound(SOUND_STEAM_READY); }
  else if (a == "taza") { clearScale(); if (n > 0) cupLoad = n; }
  else if (a == "peso") extra = n;
  else if (a == "temp") { boiler = setpoint = n; }
  else if (a == "bascula") { scaleConnected = n > 0; playSound(n > 0 ? SOUND_SCALE_CONNECTED : SOUND_SCALE_DISCONNECTED); }
  else if (a == "wifi") wifiConnected = mqttConnected = n > 0;
  else if (a == "sensor") tempSensorOk = n > 0;
  else if (a == "contador") { coffeeShotCounter = (int)n; }
  else if (a == "arranque") { scene = 2; bootAt = fakeMillis; playSound(SOUND_BOOT); }
  else if (a == "figura") uiArtForced = (int)n;
  else if (a == "ritmo") pace = n;
  else if (a == "avanzar") advance(n * 1000);
  else if (a == "zenith") {  // La mini pantalla: como nueva, desconectada, o con la báscula apagada
    if (v == "nueva") zenithStart(false);
    else if (v == "conectar") { zenOn = !zenOn; if (zenOn) zenithReplug(); }
    else if (v == "nadir") nadirOn = !nadirOn;
  }
}

// ---------------------------------------------------------------- Servidor
std::string here;

void reply(int fd, const char *type, const std::string &body, const char *status = "200 OK") {
  std::ostringstream h;
  h << "HTTP/1.1 " << status << "\r\nContent-Type: " << type << "\r\nContent-Length: " << body.size()
    << "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
  std::string out = h.str() + body;
  for (size_t sent = 0; sent < out.size();) {
    ssize_t k = send(fd, out.data() + sent, out.size() - sent, MSG_NOSIGNAL);
    if (k <= 0) break;
    sent += k;
  }
}

void serve(int port) {
  int s = socket(AF_INET, SOCK_STREAM, 0), one = 1;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // Solo desde esta PC
  if (bind(s, (sockaddr *)&addr, sizeof addr) || listen(s, 16)) { perror("puerto ocupado"); exit(1); }
  printf("Simulador en http://localhost:%d (Ctrl+C para salir)\n", port);
  fflush(stdout);
  auto last = std::chrono::steady_clock::now();
  double pending = 0;
  while (true) {
    pollfd waiting{s, POLLIN, 0};
    poll(&waiting, 1, 200);
    pollLive();
    if (!(waiting.revents & POLLIN)) continue;
    int fd = accept(s, NULL, NULL);
    if (fd < 0) continue;
    timeval tv{1, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    char buf[4096];
    ssize_t n = recv(fd, buf, sizeof buf - 1, 0);
    if (n <= 0) { close(fd); continue; }
    buf[n] = 0;
    std::string req(buf), path = req.substr(0, req.find("\r\n"));
    path = path.substr(min(path.size(), path.find(' ') + 1));
    path = path.substr(0, path.find(' '));
    std::map<std::string, std::string> q;
    size_t mark = path.find('?');
    if (mark != std::string::npos) {
      std::istringstream in(path.substr(mark + 1));
      std::string kv;
      while (std::getline(in, kv, '&')) q[kv.substr(0, kv.find('='))] = kv.find('=') == std::string::npos ? "" : kv.substr(kv.find('=') + 1);
      path = path.substr(0, mark);
    }
    if (path == "/frame") {
      auto now = std::chrono::steady_clock::now();
      double speed = source == LIVE ? 1 : constrain(atof(q["v"].c_str()), 0.0, 20.0);
      double real = min(0.5, std::chrono::duration<double>(now - last).count()) * 1000;
      pending += real * speed;
      last = now;
      while (pending >= 50) { advance(50); pending -= 50; }
      browseHistory(false);
#ifdef PASCALE_HORIZON
      screenTouchTick();
#endif
      fakeMillis += (int)pending;  // Entre paso y paso, para que las animaciones no brinquen
      render();
      fakeMillis -= (int)pending;
      std::string px(WIDTH * HEIGHT * 2, 0);
      uint16_t *out = (uint16_t *)&px[0];
      int light = screenBrightness() * 256 / 0xD0;
      for (int i = 0; i < WIDTH * HEIGHT; i++) {
        int c = sprite.readPixel(i % WIDTH, i / WIDTH);
        out[i] = ((c >> 11) * light >> 8) << 11 | ((c >> 5 & 63) * light >> 8) << 5 | ((c & 31) * light >> 8);
      }
      // Después de la imagen, lo que sonó desde el cuadro anterior: Hz y volumen (0-10000) cada 4 ms
      static double silent = 0;
      for (silent += real; silent >= 4; silent -= 4, soundClock += 4) {
        float hz, loud;
        voice.read(soundClock, hz, loud);
        uint16_t step[] = {(uint16_t)hz, (uint16_t)(loud * 10000)};
        px.append((char *)step, sizeof step);
      }
      reply(fd, "application/octet-stream", px);
    } else if (path == "/zenith") {
      int light = drawZenith();
      std::string px(sizeof zenPixels, 0);
      uint16_t *out = (uint16_t *)&px[0];
      for (int i = 0; i < zenith::side * zenith::side; i++) {
        int c = zenPixels[i];
        out[i] = ((c >> 11) * light / 255) << 11 | ((c >> 5 & 63) * light / 255) << 5 | ((c & 31) * light / 255);
      }
      reply(fd, "application/octet-stream", px);
    } else if (path == "/do" && req.rfind("POST ", 0) == 0) {
      action(q["a"], q["v"]);
      reply(fd, "text/plain", "ok");
    } else if (path == "/state") {
      std::ostringstream j;
      j << "{\"vista\":" << scene << ",\"bomba\":" << (coffeeBtnState ? "true" : "false") << ",\"temp\":" << boiler
        << ",\"bascula\":" << (scaleConnected ? "true" : "false") << ",\"wifi\":" << (wifiConnected ? "true" : "false")
        << ",\"redes\":" << (netOpen ? netStep : -1) << ",\"doom\":" << doomState << ",\"juego\":" << gameOn << ",\"etapa\":" << gameStage << ",\"puntos\":" << gameScore << ",\"sonido\":" << soundMode << ",\"sensor\":" << (tempSensorOk ? "true" : "false") << ",\"fuente\":" << source << ",\"real\":" << replayIndex
        << ",\"broker\":" << (live.host.empty() ? "false" : "true")
        << ",\"rechazado\":" << (live.refused ? "true" : "false") << ",\"hace\":" << (live.lastMessage ? (int)(time(nullptr) - live.lastMessage) : -1) << "}";
      reply(fd, "application/json", j.str());
    } else if (path == "/reales") {
      std::ostringstream j;
      j << "{\"shots\":[";
      for (size_t i = 0; i < realShots.size(); i++)
        j << (i ? "," : "") << "{\"n\":" << realShots[i].number << ",\"at\":" << realShots[i].at << ",\"dur\":" << realShots[i].dur << "}";
      j << "],\"encendidos\":[";
      for (size_t i = 0; i < realHeats.size(); i++) j << (i ? "," : "") << "{\"at\":" << realHeats[i].at + 60 << "}";
      j << "]}";
      reply(fd, "application/json", j.str());
    } else if (path == "/portal/") {
      if (netOpen && netStep == NET_QR) netGo(NET_PHONE);
      reply(fd, "text/html; charset=utf-8", wifiPage);
    } else if (path == "/portal/redes") {
      String list = "{\"redes\":[";
      for (const FakeNetwork &n : fakeNetworks) list = list + (&n == fakeNetworks ? "" : ",") + wifiNetworkJson(n.name, n.strength, n.locked);
      reply(fd, "application/json", (list + "]}").c_str());
    } else if (path == "/portal/estado") {
      reply(fd, "application/json", wifiStatusJson().c_str());
    } else if (path == "/portal/servidor") {
      reply(fd, "application/json", brokerJson().c_str());
    } else if (path == "/portal/buscar") {
      reply(fd, "application/json", "{\"ip\":\"192.168.1.20\"}");
    } else if (path.rfind("/portal/", 0) == 0 && req.rfind("POST ", 0) == 0) {
      size_t head = req.find("\r\n\r\n"), sized = req.find("ontent-Length: ");
      size_t length = sized == std::string::npos ? 0 : min(2000, atoi(req.c_str() + sized + 15));
      while (head != std::string::npos && req.size() < head + 4 + length && (n = recv(fd, buf, sizeof buf, 0)) > 0) req.append(buf, n);
      std::map<std::string, std::string> form;
      std::istringstream in(head == std::string::npos ? "" : req.substr(head + 4));
      for (std::string kv; std::getline(in, kv, '&');) if (kv.find('=') != std::string::npos) form[kv.substr(0, kv.find('='))] = urlDecode(kv.substr(kv.find('=') + 1));
      bool ok = true;
      if (path == "/portal/conectar") ok = tryFakeNetwork(form["red"], form["clave"]);
      else if (path == "/portal/mqtt") ok = tryFakeBroker(form["host"].c_str(), form["puerto"].c_str(), form["usuario"].c_str(), form["clave"].c_str());
      else if (path == "/portal/para" && netOpen && netStep != NET_TRYING) {
        netGoal = form["que"] == "mqtt" ? GOAL_MQTT : GOAL_WIFI;
        netGo(NET_PHONE);
      }
      reply(fd, "text/plain", ok ? "ok" : "", ok ? "200 OK" : "400 Bad Request");
    } else if (path == "/") {
      std::ifstream f(here + "/index.html");
      std::stringstream body;
      body << f.rdbuf();
      std::string page = body.str();
      const std::string size = "width=\"536\" height=\"240\"";  // El canvas, al tamaño de este modelo
      size_t at = page.find(size);
      if (at != std::string::npos) page.replace(at, size.size(), "width=\"" + std::to_string(WIDTH) + "\" height=\"" + std::to_string(HEIGHT) + "\"");
      reply(fd, "text/html; charset=utf-8", page);
    } else {
      reply(fd, "text/plain", "No existe", "404 Not Found");
    }
    close(fd);
  }
}

// ---------------------------------------------------------------- Capturas
void save(const std::string &dir, const char *name) {
  std::ofstream f(dir + "/" + name + ".ppm", std::ios::binary);
  f << "P6\n" << WIDTH << " " << HEIGHT << "\n255\n";
  for (int y = 0; y < HEIGHT; y++) for (int x = 0; x < WIDTH; x++) {
    uint16_t c = sprite.readPixel(x, y);
    f.put((c >> 11) * 255 / 31).put(((c >> 5) & 63) * 255 / 63).put((c & 31) * 255 / 31);
  }
}

void shoot(const std::string &dir, const char *name) {
  if (!saver) wakeScreen();
  uiTuned = uiView();  // Sin el cambio de canal
  uiTunedAt = fakeMillis - 10000;
  render();
  save(dir, name);
}

// Abre Consumo y espera a que los picos dejen de rebotar
void settleEnergy() {
  scene = 5;
  for (int i = 0; i < 60; i++) { fakeMillis += 50; render(); }
}

// Pasa los shots reales por la lógica del sketch: peso final de cada uno y goteo aprendido
void learnFromReal(bool report) {
  float untrained = dripSeconds;
  training = true;
  if (report) printf("shot   avisa a  cortaste a  final   goteo aprendido  con el aviso nuevo\n");
  for (size_t k = 0; k < realShots.size(); k++) {
    RealShot &s = realShots[k];
    startReplayShot(k);
    float before = dripSeconds, alertAt = -1, alertWeight = 0;
    for (int i = 0; i < (s.dur + 12) * 20; i++) {
      step();
      if (stopAlert && alertAt < 0) { alertAt = replayAt; alertWeight = weight; }
    }
    s.finalWeight = lastShot.finalWeight;
    // Si hubieras cortado con este aviso: peso en ese momento más el goteo real de ese shot
    float flow, off, stopFlow, stopWeight;
    shotTrend(lastShot.weights, lastShot.samples, 3, flow, off);
    int cut = min(lastShot.samples, (int)((alertAt + reactionSeconds) * 10));
    shotTrend(lastShot.weights, cut, 0, stopFlow, stopWeight);
    float predicted = stopWeight + (s.finalWeight - off) * stopFlow / flow;
    if (report) printf("%d   %5.1f g    %5.1f g   %5.1f g   %.2f -> %.2f s     %5.1f g\n", s.number, alertWeight, off, s.finalWeight, before, dripSeconds, predicted);
  }
  training = false;
  if (realShots.empty()) dripSeconds = untrained;
}

void albumReal(const std::string &d) {
  char name[40];
  for (size_t k = 0; k < realShots.size(); k++) {
    startReplayShot(k);
    auto snap = [&](const char *what) { snprintf(name, sizeof name, "real_%d_%s", realShots[k].number, what); shoot(d, name); };
    advance(1000); snap("a_antes");
    advance(17000); snap("b_shot");
    advance((realShots[k].dur - 15 + 3) * 1000); snap("c_fin");
    advance(20000); snap("d_lista");
  }
  if (realShots.empty()) return;
  scene = 4; historyAnimAt = 0; shoot(d, "real_historial");
  settleEnergy(); shoot(d, "real_consumo"); toggleEnergyUnit(); shoot(d, "real_consumo_kwh"); toggleEnergyUnit(); shoot(d, "real_consumo_cafe"); nextTariff(); shoot(d, "real_consumo_basico"); nextTariff(); shoot(d, "real_consumo_medio"); nextTariff();
  scene = 1; shoot(d, "real_temperatura"); scene = 2;
  for (size_t k = 0; k < realHeats.size(); k++) {
    startReplayHeat(k);
    auto snap = [&](const char *what) { snprintf(name, sizeof name, "enc_%d_%s", (int)k, what); shoot(d, name); };
    advance(20000); snap("a"); advance(160000); snap("b"); advance(240000); snap("c"); advance(400000); snap("d");
  }
}

// Cada figura a mitad del shot y al final, en ritmo, rápido y lento
// Cada juego: su pantalla de antes, la partida a los 2 s y cómo acaba si nadie juega
void albumGames(const std::string &d) {
  for (int g = 0; g < gameCount; g++) {
    auto run = [&](int frames, const char *what) {
      for (int i = 0; i < frames; i++) { fakeMillis += 17; render(); }
      save(d, ("40_juego_" + std::to_string(g) + what).c_str());
    };
    action("juego", std::to_string(g));
    run(25, "_a");
    padTapped = 4;  // Tara: empezar
    padTapAt = millis();
    padGrams = 60;
    run(120, "_b");
    padGrams = 0;
    run(900, "_c");
    gameClose();
  }
}

void albumArt(const std::string &d) {
  const char *const *names = artNames;
  struct { const char *name; float pace; } paces[] = {{"bien", 1}, {"rapido", 0.62}, {"lento", 1.5}};
  uiTuned = scene; uiTunedAt = 0;
  auto run = [&](int ms) { for (; ms > 0; ms -= 50) { advance(50); render(); } };
  for (int k = 0; k < ART_COUNT; k++) {
    uiArtForced = k;
    for (auto &p : paces) {
      auto snap = [&](const char *what) { save(d, (std::string("fig_") + names[k] + "_" + p.name + "_" + what).c_str()); };
      machine("lista");
      pace = p.pace;
      action("shot", "");
      run(shotLength * 450); snap("1");
      run(shotLength * 350); snap("2");
      while (coffeeBtnState) run(50);
      run(5000); snap("3");
    }
  }
  pace = 1;
  for (int k : {ART_TORUS, ART_WELL, ART_TUNNEL, ART_KNOT, ART_GALAXY, ART_HELIX, ART_TESSERACT, ART_ATTRACTOR, ART_MOUNTAIN}) {
    uiArtForced = k;
    machine("lista"); run(50); setPump(true); shotLength = 31;
    for (int s = 28; s <= 34; s += 2) { run(s == 28 ? 28000 : 2000); save(d, ("pasado_" + std::string(names[k]) + "_" + std::to_string(s)).c_str()); }
    setPump(false); run(5000); save(d, ("pasado_" + std::string(names[k]) + "_fin").c_str());
  }
  // El aviso para cortar, cuadro por cuadro
  uiArtForced = ART_SPHERE;
  machine("lista"); run(50); setPump(true); shotLength = 31;
  for (int i = 0, k = 0; k < 12; i += 50) {
    run(50);
    if (uiArt.eclipse > 0.05f && i % 500 == 0) save(d, ("eclipse_" + std::string(1, 'a' + k++)).c_str());
  }
  setPump(false);
  // Costo de cada figura completa
  for (int k = 0; k < ART_COUNT; k++) {
    uiArtForced = k;
    uiArt.kind = k; uiArt.grow = uiArt.part = 1;
    auto from = std::chrono::steady_clock::now();
    for (int i = 0; i < 500; i++) uiDrawArt(uiArt);
    printf("%-9s %.2f ms por cuadro en la PC\n", names[k], std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() * 2);
  }
  uiArtForced = -1;
  seed();
}

void album(const std::string &d) {
  for (int ms : {80, 260, 360, 440, 560, 760, 1000, 1600}) {
    uiBoot(ms);
    save(d, ("00_arranque_" + std::to_string(10000 + ms).substr(1)).c_str());
  }
  advance(1000); shoot(d, "01_reposo");
  for (int ms = 0; ms <= 520; ms += 40) {
    if (!ms) scene = 4, historyAnimAt = 0;
    render();
    save(d, ("00_canal_" + std::to_string(1000 + ms).substr(1)).c_str());
    fakeMillis += 40;
  }
  scene = 2;
  auto film = [&](const char *name, int frames) {  // Un cuadro cada 100 ms
    for (int i = 0; i < frames; i++) {
      render(); save(d, (std::string(name) + std::to_string(100 + i).substr(1)).c_str());
      advance(50); render(); advance(50);
    }
  };
  uiTuned = scene; uiTunedAt = 0;
  advance(1000); render();
  setPump(true); shotLength = 31; film("34_entra_", 10);
  while (!stopAlert) { advance(50); render(); }
  setPump(false); advance(50); render(); advance(50);
  while (showingShotGraph()) { advance(50); render(); }
  for (int i = 0; i < 4; i++) { advance(50); render(); }
  film("34_sale_", 10);
  clearScale(); cupLoad = 291; advance(50); film("34_taza_", 6);
  machine("lista"); tareFunction(); advance(1000);
  advance(1000); shoot(d, "01_reposo");
  for (float change : {3.0f, 0.5f, 0.0f, -0.5f, -3.0f}) {  // Los colores de la tendencia
    int at = (recordIndex - 10 + maxRecords) % maxRecords;
    float old = records[at];
    records[at] = temp - change;
    shoot(d, ("37_tendencia_" + std::to_string((int)(change * 10) + 30)).c_str());
    records[at] = old;
  }
  setPump(true); shotLength = 31;
  advance(22000); shoot(d, "02_extraccion"); scene = 1; shoot(d, "03_temp_extraccion"); scene = 2;
  while (!stopAlert) advance(50);
  shoot(d, "04_corta");
  advance(8000); shoot(d, "05_pasado");
  setPump(false); advance(3000); shoot(d, "06_terminado");
  advance(20000); clearScale(); advance(200);
  scene = 4; historyView = 0; historyAnimAt = 0; shoot(d, "07_historial");
  showHistoryShot(4); historyAnimAt = 0; shoot(d, "08_historial_viejo");
  settleEnergy(); shoot(d, "24_consumo"); toggleEnergyUnit(); toggleEnergyUnit(); shoot(d, "24_consumo_cafe"); toggleEnergyUnit();
  idleSeconds = 9000; scene = 2; shoot(d, "25_sin_usarse"); idleSeconds = 0;
  scene = 1; shoot(d, "09_temperatura"); scene = 3;
  auto hold = [&](int ms) { for (; ms > 0; ms -= 50) { advance(50); render(); } };
  for (int i = 0; i < MENU_COUNT; i++) {
    menuItem = i; hold(2400); shoot(d, ("30_menu_" + std::string(menuNames[i])).c_str());
  }
  menuItem = MENU_FIGURES; bootClick(); tareClick(); hold(1500); bootClick(); hold(200); shoot(d, "31_figura_a");
  hold(1500); shoot(d, "31_figura_b"); tareClick(); hold(1500); shoot(d, "31_figura_c"); menuClick(); hold(150); shoot(d, "31_figura_d"); figures = (1 << figureCount) - 1;
  menuItem = MENU_BACKFLUSH; hold(1500); bootClick(); hold(1000); shoot(d, "32_limpieza_a"); bootClick(); hold(150); shoot(d, "32_limpieza_b");
  hold(300); shoot(d, "32_limpieza_c"); hold(2500); shoot(d, "32_limpieza_d"); backflushDoneAt = 100;
  menuItem = MENU_SOUND; hold(1500); for (int i = 0; i < 3; i++) { bootClick(); hold(100); shoot(d, ("33_sonido_" + std::to_string(i)).c_str()); hold(1200); }
  {  // Cambiar de red
    char real[33];
    strcpy(real, wifiName);
    menuItem = MENU_WIFI; wifiConnected = false; hold(1500); shoot(d, "35_wifi_sin_red"); wifiConnected = true;
    strcpy(wifiName, "Casa"); hold(1500); shoot(d, "35_wifi_menu"); bootClick(); hold(400); shoot(d, "35_wifi_0abre");
    hold(650); shoot(d, "35_wifi_1a"); hold(1500); shoot(d, "35_wifi_1codigo");
    netGo(NET_PHONE); hold(250); shoot(d, "35_wifi_2a"); hold(1500); shoot(d, "35_wifi_2red");
    tryFakeNetwork("Casa", "incorrecta"); hold(2000); shoot(d, "35_wifi_3prueba"); hold(2500); shoot(d, "35_wifi_4clave");
    tryFakeNetwork("Una red con nombre larguísimo", "12345678"); hold(5000); shoot(d, "35_wifi_4lejos");
    tryFakeNetwork("Cafetería \"La 5\"", "12345678"); hold(6000); shoot(d, "35_wifi_5lista");
    bootClick(); hold(300); if (netOpen) printf("ERROR: wifi no se cerró\n");
    strcpy(wifiName, real);

    Broker old = broker;
    broker = {"192.168.1.20", 1883, "bascula", "clave de prueba"};
    menuItem = MENU_MQTT; mqttConnected = false; hold(1500); shoot(d, "36_mqtt_sin"); mqttConnected = true;
    while (millis() - mqttSentAt > 120) hold(50);
    shoot(d, "36_mqtt_menu_pulso"); hold(350); shoot(d, "36_mqtt_menu");
    bootClick(); hold(2600); shoot(d, "36_mqtt_1codigo"); netGo(NET_PHONE); hold(1500); shoot(d, "36_mqtt_2datos");
    bool ok = tryFakeBroker("192.168.1.20", "1883", "otro", "incorrecta"); hold(4500); shoot(d, "36_mqtt_4clave");
    ok = ok && tryFakeBroker("lejos.local", "1883", "", ""); hold(4500); shoot(d, "36_mqtt_4lejos");
    wifiConnected = false; ok = ok && tryFakeBroker("192.168.1.20", "1883", "", ""); hold(1500); shoot(d, "36_mqtt_4wifi"); wifiConnected = true;
    // Lo que no se acepta, y cuándo se conserva la clave guardada
    ok = ok && !tryFakeBroker("http://x", "1883", "", "") && !tryFakeBroker("", "1883", "", "") && !tryFakeBroker("a", "0", "", "") &&
         !tryFakeBroker("a", "70000", "", "") && !tryFakeBroker(std::string(64, 'a').c_str(), "1883", "", "") &&
         !tryFakeBroker("a", "1883", std::string(65, 'a').c_str(), "x") && !tryFakeBroker("a", "1883", "u", std::string(97, 'a').c_str());
    ok = ok && readBroker("10.0.0.9", "1883", "bascula", "") && !*brokerTry.key;       // Otro servidor: no se le manda
    ok = ok && readBroker("192.168.1.20", "1883", "otro", "") && !*brokerTry.key;
    ok = ok && readBroker("192.168.1.20", "1883", "", "x") && !*brokerTry.key;
    ok = ok && tryFakeBroker("192.168.1.20", "1884", "bascula", "") && !strcmp(brokerTry.key, "clave de prueba");
    hold(6000); shoot(d, "36_mqtt_5lista");
    ok = ok && broker.port == 1884 && !strstr(brokerJson().c_str(), "prueba");
    printf(ok ? "mqtt: reglas de guardado bien\n" : "ERROR: reglas de mqtt\n");
    tareClick(); hold(300); if (netOpen) printf("ERROR: mqtt no se cerró\n");
    broker = old;
  }
  menuItem = MENU_RATIO; scene = 2; hold(100);
  cupLoad = 54.1; advance(1900); shoot(d, "11_taza"); clearScale(); advance(100);
  cupLoad = 291; advance(1200); shoot(d, "12_taza_color"); clearScale(); advance(100);
  machine("fria"); advance(3000); shoot(d, "13a_encendida"); advance(135000); shoot(d, "13_precalentando"); scene = 1; shoot(d, "14_temp_fria"); scene = 2; advance(440000); shoot(d, "14b_casi_lista");
  machine("vapor"); advance(1000); shoot(d, "15_vapor"); scene = 1; shoot(d, "16_temp_vapor"); scene = 2;
  machine("lista"); advance(1000); backflushDoneAt = 70; tareFunction(); advance(100); shoot(d, "17_tara_backflush"); advance(1000);
  scaleConnected = false; wifiConnected = false; advance(100); shoot(d, "18_sin_bascula"); scene = 3; shoot(d, "19_ajustes_avisos");
  scaleConnected = wifiConnected = true; scene = 2;
  auto settle = [&](int ms) { for (; ms > 0; ms -= 50) { advance(50); render(); } };
  backflushDoneAt = 100; extra = 0; settle(3000);
  extra = 36; for (int i = 0; i < 6; i++) { settle(i < 3 ? 50 : 100); shoot(d, ("27_onda_" + std::to_string(i)).c_str()); }
  tareOffset = 40; extra = 0; settle(3000); shoot(d, "27_sin_taza"); tareOffset = 0;
  scaleConnected = false; settle(3000); shoot(d, "27_sin_bascula"); scaleConnected = true;
  cupLoad = 291; settle(1700); shoot(d, "27_taza"); cupLoad = 0; tareOffset = 0;
  boiler = setpoint = 131; settle(3000); shoot(d, "27_vapor"); setpoint = brewSet;
  for (int g : {0, 12, 25, 36, 43}) { extra = g; settle(3000); shoot(d, ("26_arco_" + std::to_string(g)).c_str()); }
  extra = 0; realFactor = scaleSetup * 1.03f; scene = 3; menuItem = MENU_CALIBRATE; settle(500); bootClick(); settle(3000); shoot(d, "28_calibrar_1");
  bootClick(); settle(300); shoot(d, "28_calibrar_2"); settle(1500); shoot(d, "28_calibrar_3");
  cupLoad = 200; settle(3000); shoot(d, "28_calibrar_4"); tareClick(); settle(300); shoot(d, "28_calibrar_5");
  calWeight = 200; bootClick(); settle(800); shoot(d, "28_calibrar_6"); settle(3000); shoot(d, "28_calibrar_7");
  bootClick(); cupLoad = 0; settle(1000); scaleFactor = realFactor = scaleSetup;
  fakeMillis += saverFigureMs - fakeMillis % saverFigureMs; scene = 2;
  for (int i = 0; i < ART_COUNT; i++) {
    action("reposo", ""); settle(30000); shoot(d, ("29_reposo_" + std::to_string(i)).c_str()); settle(15000);
  }
  wakeScreen();
  scene = 2; extra = 18.2; advance(100); setDoseFromScale(); shoot(d, "20_aviso");
  tempSensorOk = false; advance(3000); scene = 1; shoot(d, "21_sin_sensor"); tempSensorOk = true;
  saved.clear(); historySeq = 0; lastShot.samples = 0; clearScale(); historyView = 0; scene = 4; shoot(d, "22_sin_shots"); scene = 2; advance(100); shoot(d, "23_principal_sin_shots");
}

// ---------------------------------------------------------------- Sonidos a WAV
// Lo mismo que hace el navegador: la onda cuadrada del buzzer con su resonancia en 2.7 kHz
struct Wav {
  std::vector<int16_t> out;
  double phase = 0, a = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0, low = 0;
  void step(float hz, float loud) {  // 4 ms
    const double rate = 44100, w = 2 * PI * 2700 / rate, alpha = sin(w) / 5, gain = pow(10, 10 / 40.0);
    for (int i = 0; i < 176; i++) {
      a += ((hz > 0 ? loud : 0) - a) * 0.023;
      double sum = 0;
      for (int k = 0; k < 8; k++) {
        phase += hz / rate / 8;
        sum += fmod(phase, 1) < 0.5 ? 0.125 : -0.125;
      }
      double x = sum * a, a0 = 1 + alpha / gain;
      double y = ((1 + alpha * gain) * x - 2 * cos(w) * x1 + (1 - alpha * gain) * x2 + 2 * cos(w) * y1 - (1 - alpha / gain) * y2) / a0;
      x2 = x1; x1 = x; y2 = y1; y1 = y;
      low += (y - low) * 0.12;
      out.push_back(constrain((y - low) * 9000, -32767.0, 32767.0));
    }
  }
  void save(const std::string &path) {
    std::ofstream f(path, std::ios::binary);
    auto put = [&](uint32_t v, int bytes) { f.write((char *)&v, bytes); };
    uint32_t size = out.size() * 2;
    f << "RIFF"; put(36 + size, 4); f << "WAVEfmt "; put(16, 4); put(1, 2); put(1, 2); put(44100, 4); put(88200, 4); put(2, 2); put(16, 2);
    f << "data"; put(size, 4);
    f.write((char *)out.data(), size);
  }
};

void saveSounds(const std::string &d) {
  const char *names[] = {"encender", "tara", "tara_automatica", "boton", "canal", "volver", "caldera_lista", "vapor_listo", "corta", "se_te_pasa",
    "shot_perfecto", "shot_bien", "shot_pasado", "shot_corto", "bascula_conectada", "bascula_perdida", "guardado", "recordatorio", "gota",
    "gota_rapida", "gota_lenta", "ya_casi"};
  static_assert(sizeof(names) / sizeof(names[0]) == SOUND_COUNT, "Falta el nombre de un sonido");
  auto run = [](Wav &wav) { float hz, loud; voice.read(soundClock, hz, loud); wav.step(hz, loud); soundClock += 4; };
  for (int i = 0; i < SOUND_COUNT; i++) {
    Wav wav;
    playSound(i);
    while (voice.playing()) run(wav);
    for (int k = 0; k < 40; k++) run(wav);
    char number[4];
    snprintf(number, sizeof number, "%02d", i);
    wav.save(d + "/" + number + "_" + names[i] + ".wav");
  }
  struct { const char *name; float pace; bool stop; } shots[] = {{"ideal", 1, true}, {"rapido", 0.62, true}, {"lento", 1.5, true}, {"sin_cortar", 1, false}};
  for (auto &shot : shots) {
    Wav wav;
    pace = shot.pace;
    voice = {};
    machine("lista");
    action("shot", "");
    autoStop = shot.stop;
    for (int ms = 0, after = 0; after < 9000; ms += 50) {
      advance(50);
      render();
      if (!shot.stop && ms > 36000) setPump(false);
      if (!coffeeBtnState) after += 50;
      for (int k = 0; k < (ms / 50 % 2 ? 12 : 13); k++) run(wav);
    }
    wav.save(d + "/shot_" + shot.name + ".wav");
  }
  pace = 1;
}

#include "touch_test.h"

int main(int argc, char **argv) {
  setenv("TZ", timeZone, 1);
  tzset();
  sprite.createSprite(WIDTH, HEIGHT);
  sprite.setSwapBytes(true);
  seed();
  if (argc > 2 && !strcmp(argv[1], "--png")) {
    albumArt(argv[2]);
    album(argv[2]);
    loadReal("simulator/reales.txt");
    learnFromReal(false);
    albumReal(argv[2]);
    albumGames(argv[2]);
    return 0;
  }
  if (argc > 2 && !strcmp(argv[1], "--qr")) {
    QrCode qr;
    if (!qr.make(argv[2])) return 1;
    for (int y = 0; y < qr.size; y++) { for (int x = 0; x < qr.size; x++) putchar('0' + qr.dark(x, y)); putchar('\n'); }
    return 0;
  }
  if (argc > 2 && !strcmp(argv[1], "--sonidos")) { saveSounds(argv[2]); return 0; }
  if (argc > 2 && !strcmp(argv[1], "--zenith")) return zenithTest(argv[2]);
  if (argc > 1 && !strcmp(argv[1], "--tactil")) return touchTest(argc > 2 ? argv[2] : "");
  here = argc > 1 ? argv[1] : "simulator";
  doomWadFile = here + "/doom1.wad";
  loadReal(here + "/reales.txt");
  bool report = argc > 2 && !strcmp(argv[2], "--aviso");
  learnFromReal(report);
  if (report) return 0;
  if (argc <= 2) { closeShot(); seed(); }
  if (argc > 2) { live.host = argv[2];
    if (getenv("MQTT_USER")) live.user = getenv("MQTT_USER");
    if (getenv("MQTT_PASSWORD")) live.key = getenv("MQTT_PASSWORD");
    startLive(); }
  zenithStart(true);
  serve(getenv("SIM_PORT") ? atoi(getenv("SIM_PORT")) : 8420);  // Para tener abiertos dos modelos a la vez
}
