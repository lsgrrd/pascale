// La parte de doom_game.h que depende de la báscula: botones, la tarea del motor y cómo llega
// doom1.wad. Se incluye desde pascale.ino.
#pragma once
#include <MD5Builder.h>
#include <esp_heap_caps.h>

const int doomPort = 666;
const size_t doomWadSize = 4196020;  // doom1.wad 1.9, el episodio gratuito
const char doomWadMd5[] = "f0cefca49926d00903cf57551d901abe";
const char doomWadFile[] = "/doom1.wad", doomPartFile[] = "/doom1.tmp";  // Igual que doomWadPath, sin /ffat
const int doomStack = 16384;         // Memoria rápida, solo mientras se juega

static TaskHandle_t doomTaskHandle = NULL;
static volatile bool doomWorking = false, doomQuit = false;
static WiFiServer doomServer(doomPort);
static bool doomListening = false;

// Cómo se lee tara sin tocarla, tomado al abrir el juego: según el botón conectado, suelto puede
// leerse LOW (contacto normalmente cerrado), y entonces dispararía siempre
static bool tareRest = false;

GamePad readGamePad() {
  return {digitalRead(btn1Pin) == LOW || touchPads.down[TOUCH_MINUS], digitalRead(btn2Pin) == LOW || touchPads.down[TOUCH_PLUS],
          tareBtnDown != tareRest || touchPads.down[TOUCH_TARE],
          scaleConnected ? (float)weight : 0, scaleConnected ? (float)weightRaw : 0, touchPads.down[TOUCH_MODE]};
}

void padOpen() {
  tareRest = tareBtnDown;
}

void padClose() {
  btn1.reset();
  btn2.reset();
  tareBtnPressed = false;
  if (touchQueue) xQueueReset(touchQueue);
  for (bool &ignore : touchIgnore) ignore = true;
  comboActive = true;  // Soltar los botones no debe hacer nada más
  comboReleasedAt = millis();
}

void playTones(const Tone *tones) {
  SoundCue cue = {SOUND_CONFIRM, 1000, 100, tones};
  if (soundMode != SOUND_MODE_OFF) xQueueSend(soundQueue, &cue, 0);
}

// Cargar tarda segundos: sin esto el núcleo 0 parecería trabado y la báscula se reiniciaría
extern "C" void doomYield() {
  static unsigned long last = 0;
  if (millis() - last < 50) return;
  vTaskDelay(1);
  last = millis();
}

static void doomTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, 100 / portTICK_PERIOD_MS);  // Despierta sola para ver si ya se cerró
    if (doomWorking) doomWork();
    doomWorking = false;
    if (doomQuit) break;
  }
  doomTaskHandle = NULL;
  vTaskDelete(NULL);
}

bool doomPrepare(const char *&missing) {
  if (doomTaskHandle) missing = "Un momento";  // Todavía se está cerrando
  else if (!historyOk) missing = "Sin espacio para DOOM";
  else if (!doomReady && heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < 4300 * 1024) missing = "Sin memoria para DOOM";
  else {
    doomQuit = doomWorking = false;
    // En el otro núcleo: así dibuja un cuadro mientras loop() manda el anterior a la pantalla
    if (xTaskCreatePinnedToCore(doomTask, "doomTask", doomStack, NULL, 1, &doomTaskHandle, 0) == pdPASS) return true;
    doomTaskHandle = NULL;
    missing = "Sin memoria para DOOM";
  }
  return false;
}

void doomKick() {
  doomWorking = true;
  xTaskNotifyGive(doomTaskHandle);
}

bool doomBusy() {
  return doomWorking;
}

bool doomHasWad() {
  fs::File f = FFat.open(doomWadFile, "r");
  return f && f.size() == doomWadSize;
}

static WiFiClient doomClient;
static fs::File doomPart;
static MD5Builder doomMd5;
static size_t doomGot = 0;
static unsigned long doomHeardAt = 0;

static void doomDrop(const char *status, const char *why) {
  if (doomPart) doomPart.close();
  doomClient.printf("HTTP/1.1 %s\r\nContent-Type: text/plain; charset=utf-8\r\nConnection: close\r\n\r\n%s\n", status, why);
  doomClient.flush();
  doomClient.stop();
}

// Recibe un POST con doom1.wad. Solo escucha con la pantalla de "falta doom1.wad" abierta, y solo
// se queda con el archivo exacto
bool doomReceive(float &part) {
  if (!doomListening && WiFi.status() == WL_CONNECTED) {
    doomServer.begin();
    doomListening = true;
  }
  if (!doomListening) return false;  // Sin WiFi
  if (!doomPart) {
    doomClient = doomServer.available();
    if (!doomClient) return false;
    doomClient.setTimeout(3000);
    size_t size = 0;
    for (int lines = 0; lines < 40; lines++) {
      String line = doomClient.readStringUntil('\n');
      line.trim();
      if (line == "") break;
      line.toLowerCase();
      if (line.startsWith("content-length:")) size = line.substring(15).toInt();
    }
    if (size != doomWadSize) {
      doomDrop("400 Bad Request", "Ese no es doom1.wad 1.9 (4196020 bytes)");
      return false;
    }
    FFat.remove(doomPartFile);
    if (FFat.totalBytes() - FFat.usedBytes() < doomWadSize + 65536 || !(doomPart = FFat.open(doomPartFile, "w"))) {
      doomDrop("507 Insufficient Storage", "No cabe en la báscula");
      return false;
    }
    doomMd5.begin();
    doomGot = 0;
    doomHeardAt = millis();
  }

  const size_t most = 8192;
  // No ps_malloc(): en esta placa el núcleo de Arduino no la activa y siempre devuelve NULL
  static uint8_t *chunk = (uint8_t *)heap_caps_malloc(most, MALLOC_CAP_SPIRAM);
  if (!chunk) {
    doomDrop("507 Insufficient Storage", "Sin memoria para recibirlo");
    return false;
  }
  unsigned long from = millis();
  while (doomGot < doomWadSize && millis() - from < 100) {  // Un rato y regresa, para que loop() siga vivo
    int n = doomClient.read(chunk, min(most, doomWadSize - doomGot));
    if (n <= 0) break;
    doomHeardAt = millis();
    doomMd5.add(chunk, n);
    if (doomPart.write(chunk, n) != (size_t)n) {
      doomDrop("507 Insufficient Storage", "No se pudo guardar");
      return false;
    }
    doomGot += n;
  }
  part = doomGot / (float)doomWadSize;
  wakeScreen();
  if (doomGot < doomWadSize) {
    if (millis() - doomHeardAt > 10000) doomDrop("408 Request Timeout", "Se cortó. Intenta otra vez");
    return false;
  }
  doomPart.close();
  doomMd5.calculate();
  if (doomMd5.toString() != doomWadMd5) {
    FFat.remove(doomPartFile);
    doomDrop("400 Bad Request", "El archivo llegó dañado o es otra versión");
    return false;
  }
  FFat.remove(doomWadFile);
  if (!FFat.rename(doomPartFile, doomWadFile)) {
    doomDrop("500 Internal Server Error", "No se pudo guardar");
    return false;
  }
  doomDrop("200 OK", "Listo: mira la báscula");
  doomServer.end();
  doomListening = false;
  return true;
}

void doomRelease() {
  if (doomPart) doomDrop("503 Service Unavailable", "Se cerró DOOM en la báscula");
  if (doomListening) doomServer.end();
  doomListening = false;
  doomQuit = true;  // La tarea termina lo que esté haciendo y devuelve su memoria
}
