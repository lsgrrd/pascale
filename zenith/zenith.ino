// paSCALE Zenith: muestra en un cubo de 1.54" lo que pesa la paSCALE Nadir, por radio (ESP-NOW).
// No entra al WiFi de la casa ni guarda claves: solo escucha a la Nadir con la que se enlazó.
//   face.h      lo que se ve          receiver.h  a quién escucha y en qué canal
//   board.h     pines de cada cubo    pascale_link.h  el mensaje (lo copia `just zenith` de la raíz)
// Para cargarle otro programa sin abrirla: conéctala y desconéctala tres veces seguidas.
#include <EEPROM.h>
#include <SPI.h>
#ifdef ESP8266
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <espnow.h>
#else
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <esp_now.h>
#include <esp_wifi.h>
#endif
#include "board.h"
#include "face.h"

const char updateNet[] = "pascale-zenith";
const int stripRows = 20;               // 9.6 KB; la imagen entera no cabe en un ESP8266
const unsigned long frameMs = 50;
const unsigned long bootsClearMs = 5000;
const int bootsToUpdate = 3;
const unsigned long updateLimitMs = 10 * 60000UL;
#ifdef ESP8266
const float programBytes = 340000;     // Más o menos lo que pesa este programa, para la barra de avance
#else
const float programBytes = 1020000;
#endif

zenith::Receiver receiver;
zenith::Face face;
uint16_t strip[zenith::side * stripRows];
uint8_t everyone[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
uint8_t tunedChannel = 0;
bool updating = false, rebooting = false;
char updateKey[9] = "";
float updateDone = 0;

// ============================================================================
// PANTALLA (ST7789)
// ============================================================================
void select(bool on) {
  if (pinSelect >= 0) digitalWrite(pinSelect, on ? LOW : HIGH);
}

void command(uint8_t c, const uint8_t *data = nullptr, int size = 0) {
  SPI.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE3));
  select(true);
  digitalWrite(pinDc, LOW);
  SPI.write(c);
  digitalWrite(pinDc, HIGH);
  for (int i = 0; i < size; i++) SPI.write(data[i]);
  select(false);
  SPI.endTransaction();
}

void light(uint8_t level) {  // Prende con LOW
  static int now = -1;
  if (level == now) return;
  now = level;
  analogWrite(pinLight, 255 - level);
}

void screenBegin() {
  if (pinPower >= 0) {
    pinMode(pinPower, OUTPUT);
    digitalWrite(pinPower, LOW);
  }
  pinMode(pinLight, OUTPUT);
  digitalWrite(pinLight, HIGH);  // A oscuras hasta el primer cuadro
#ifdef ESP8266
  analogWriteRange(255);
  SPI.begin();
#else
  SPI.begin(pinClock, -1, pinData, -1);
#endif
  pinMode(pinDc, OUTPUT);
  if (pinSelect >= 0) pinMode(pinSelect, OUTPUT);
  select(false);
  if (pinReset >= 0) {
    pinMode(pinReset, OUTPUT);
    digitalWrite(pinReset, LOW);
    delay(20);
    digitalWrite(pinReset, HIGH);
  }
  delay(150);
  command(0x01);  // Reinicio
  delay(150);
  command(0x11);  // Despierta
  delay(120);
  const uint8_t colors = 0x55, order = swapRedBlue ? 0x08 : 0x00;
  command(0x3A, &colors, 1);  // 16 bits por pixel
  command(0x36, &order, 1);
  command(0x21);              // Este panel va invertido
  command(0x13);
  command(0x29);              // Enciende
}

void show(const zenith::View &view) {
  const uint8_t across[] = {0, 0, 0, zenith::side - 1};
  command(0x2A, across, 4);
  command(0x2B, across, 4);
  command(0x2C);
  for (int top = 0; top < zenith::side; top += stripRows) {
    zenith::draw(view, {strip, top, stripRows});
    for (uint16_t &p : strip) p = p << 8 | p >> 8;  // La pantalla espera primero el byte alto
    SPI.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE3));
    select(true);
    SPI.writeBytes((uint8_t *)strip, sizeof(strip));
    select(false);
    SPI.endTransaction();
    yield();
  }
}

// ============================================================================
// RADIO
// ============================================================================
// Lo que llega se apunta aquí y se lee en loop(): en el ESP32 llega desde otra tarea
struct Note { uint8_t mac[6], size, data[sizeof(LinkPacket)]; };
const int noteCount = 8;
Note notes[noteCount];
volatile uint8_t noteIn = 0, noteOut = 0;

void note(const uint8_t *mac, const uint8_t *data, int size) {
  uint8_t next = (noteIn + 1) % noteCount;
  if (size < 1 || size > (int)sizeof(LinkPacket) || next == noteOut) return;
  Note &n = notes[noteIn];
  memcpy(n.mac, mac, 6);
  memcpy(n.data, data, size);
  n.size = size;
#ifndef ESP8266
  __sync_synchronize();  // Dos núcleos: primero el mensaje, luego el índice
#endif
  noteIn = next;
}

#ifdef ESP8266
void onRadio(uint8_t *mac, uint8_t *data, uint8_t size) { note(mac, data, size); }
#else
void onRadio(const esp_now_recv_info_t *info, const uint8_t *data, int size) { note(info->src_addr, data, size); }
#endif

bool radioBegin() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
#ifdef ESP8266
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();  // El programa de fábrica pudo dejar guardada una red
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  if (esp_now_init() != 0) return false;
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_add_peer(everyone, ESP_NOW_ROLE_COMBO, 0, NULL, 0);
#else
  esp_wifi_set_ps(WIFI_PS_NONE);
  if (esp_now_init() != ESP_OK) return false;
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, everyone, 6);
  peer.ifidx = WIFI_IF_STA;
  esp_now_add_peer(&peer);
#endif
  esp_now_register_recv_cb(onRadio);
  return true;
}

void tune(uint8_t channel) {
  if (channel == tunedChannel) return;
  tunedChannel = channel;
#ifdef ESP8266
  wifi_set_channel(channel);
#else
  esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
#endif
}

void hello() {
  LinkHello h = {RLINK_HELLO_MAGIC, RLINK_VERSION, receiver.helloFlags(millis()), {}};
  memcpy(h.scale, receiver.saved.mac, 6);
  esp_now_send(everyone, (uint8_t *)&h, sizeof(h));
}

void listen() {
  while (noteOut != noteIn) {
    Note n = notes[noteOut];
    noteOut = (noteOut + 1) % noteCount;
    if (receiver.take(n.mac, n.data, n.size, millis())) {
      tune(receiver.channel(millis()));
      hello();
    }
  }
  tune(receiver.channel(millis()));
}

void save() {
  EEPROM.put(0, receiver.saved);
  EEPROM.commit();
  receiver.dirty = false;
}

// ============================================================================
// ACTUALIZAR: abre su propia red con una clave nueva, que solo se ve en la pantalla
// ============================================================================
#ifdef ESP8266
ESP8266WebServer web(80);
#else
WebServer web(80);
#endif

const char updatePage[] PROGMEM = R"html(<!doctype html><html lang="es"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>paSCALE Zenith</title><style>body{background:#000;color:#e8ece8;font:18px/1.5 sans-serif;max-width:26em;margin:2em auto;padding:0 1em}
button{font:inherit;background:#ccff3e;border:0;padding:.6em 1em;margin:1em 0 2em}button.b{background:#333;color:#fff}input{font:inherit;color:inherit;max-width:100%}</style>
<h1>paSCALE Zenith</h1><p>Este cubo necesita el archivo <b>zenith-)html" ZENITH_BOARD R"html(.bin</b>.</p>
<form method="post" action="/cargar" enctype="multipart/form-data"><input type="file" name="programa" accept=".bin" required aria-label="Archivo del programa"><br>
<button>Cargar programa</button></form>
<form method="post" action="/olvidar"><p>Para enlazarla con otra Nadir:</p><button class="b">Olvidar la Nadir</button></form></html>)html";

void updateChunk() {
  HTTPUpload &up = web.upload();
  if (up.status == UPLOAD_FILE_START) {
    updateDone = 0.01f;
    show(zenith::Face::updating(updateNet, updateKey, "", updateDone));
#ifdef ESP8266
    Update.begin((ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000);
#else
    Update.begin(UPDATE_SIZE_UNKNOWN);
#endif
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (!Update.hasError()) Update.write(up.buf, up.currentSize);
    float done = min(0.98f, up.totalSize / programBytes);  // El navegador no dice cuánto pesa solo el archivo
    if (done - updateDone > 0.06f) {
      updateDone = done;
      show(zenith::Face::updating(updateNet, updateKey, "", updateDone));
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (!Update.end(true)) updateDone = 0;
  } else {  // Se cortó a la mitad: se queda el programa de antes
#ifdef ESP8266
    Update.end();
#else
    Update.abort();
#endif
    updateDone = 0;
  }
}

void updateBegin() {
  const char letters[] = "abcdefghjkmnpqrstuvwxyz23456789";  // Sin las que se confunden al copiarlas
  for (int i = 0; i < 8; i++) {
#ifdef ESP8266
    updateKey[i] = letters[ESP.random() % (sizeof(letters) - 1)];
#else
    updateKey[i] = letters[esp_random() % (sizeof(letters) - 1)];
#endif
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(updateNet, updateKey);
  web.on("/", HTTP_GET, []() { web.send_P(200, "text/html; charset=utf-8", updatePage); });
  web.on("/cargar", HTTP_POST, []() {
    bool ok = updateDone > 0 && !Update.hasError();
    web.send(ok ? 200 : 400, "text/plain; charset=utf-8", ok ? "Listo. La Zenith se está reiniciando." : "No se pudo cargar. Revisa que el archivo sea el de este cubo.");
    updateDone = 0;
    rebooting = ok;
  }, updateChunk);
  web.on("/olvidar", HTTP_POST, []() {
    receiver.forget(millis());
    save();
    web.send(200, "text/plain; charset=utf-8", "Listo. La Zenith se reinicia sin Nadir.");
    rebooting = true;
  });
  web.begin();
  updating = true;
}

// ============================================================================
void setup() {
  Serial.begin(115200);
  EEPROM.begin(64);
  zenith::Saved saved;
  EEPROM.get(0, saved);
  receiver.begin(saved, millis());
  bool update = ++receiver.saved.boots >= bootsToUpdate;
  if (update) receiver.saved.boots = 0;
  save();

  screenBegin();
  if (update) updateBegin();
  else if (!radioBegin()) ESP.restart();
}

void loop() {
  static unsigned long drawnAt = 0;
  unsigned long now = millis();

  if (updating) {
    web.handleClient();
    if (rebooting || now > updateLimitMs) {
      delay(800);  // Que alcance a salir la respuesta
      ESP.restart();
    }
  } else {
    listen();
    if (receiver.saved.boots && now > bootsClearMs) {
      receiver.saved.boots = 0;
      receiver.dirty = true;
    }
    if (receiver.dirty) save();
  }

  if (now - drawnAt < frameMs) {
    delay(1);
    return;
  }
  float dt = (now - drawnAt) / 1000.0f;
  drawnAt = now;
  uint8_t level = updating ? 255 : receiver.light(now);
  if (level) {
    show(updating ? zenith::Face::updating(updateNet, updateKey, "192.168.4.1", updateDone) : face.look(receiver, now, dt));
  }
  light(level);
}
