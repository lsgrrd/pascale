// Conexión WiFi y página de configuración. Se incluye desde pascale.ino.
// La red se cambia en menú > wifi y el servidor MQTT en menú > mqtt: la báscula abre una red propia con clave nueva cada vez, el
// celular entra con el código QR y ahí se escribe todo. Solo se guarda lo que de verdad conecta.
// Todo lo del radio pasa en la tarea keepWifiAlive; la pantalla solo prende y apaga netOpen.
#pragma once
#include <FS.h>
using fs::FS;  // TFT_eSPI lo esconde y WebServer lo necesita
#include <WebServer.h>
#include <DNSServer.h>
#include "wifi_page.h"

const unsigned long wifiTryMs = 20000;
const unsigned long wifiQuickMs = 7000;   // Con la red apagada, basta para saberlo
const unsigned long wifiRestMs = 60000;   // Entre un intento y otro

static char savedName[33] = mySsid, savedKey[65] = myPassword;  // env.h hasta que se elija otra en el menú
static char tryKey[65] = "";
static bool tryBegun = false;
static unsigned long tryAt = 0;
static int tryDrops = 0, tryReason = 0;
static volatile int dropReason = 0;  // Por qué falló el último intento (wifi_err_reason_t)
static WebServer portal(80);
static DNSServer portalDns;

static void wifiReady() {
  wifiConnected = true;
  wifiStrength = WiFi.RSSI();
  myIP = WiFi.localIP();
  configTzTime(timeZone, "pool.ntp.org", "time.google.com");  // El reloj para las fechas de los shots
  startOta();
  Serial.print("WiFi ready, IP address: ");
  Serial.println(myIP);
}

// Contesta solo a quien entró por la red de la báscula, no al resto de la casa
static bool fromPhone() {
  if (portal.client().localIP() == WiFi.softAPIP()) return true;
  portal.send(403, "text/plain", "");
  return false;
}

static void portalRoutes() {
  portal.on("/", HTTP_GET, []() {
    if (fromPhone()) portal.send_P(200, "text/html; charset=utf-8", wifiPage);
  });
  portal.on("/redes", HTTP_GET, []() {
    if (!fromPhone()) return;
    int found = WiFi.scanComplete();
    if (netStep != NET_TRYING && (found == WIFI_SCAN_FAILED || (found >= 0 && portal.hasArg("otra")))) {
      WiFi.scanDelete();
      WiFi.scanNetworks(true);
      found = WIFI_SCAN_RUNNING;
    }
    if (found < 0) {
      portal.send(200, "application/json", "{\"buscando\":true}");
      return;
    }
    String list = "{\"redes\":[";
    for (int i = 0; i < found; i++) {
      if (i) list += ",";
      list += wifiNetworkJson(WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
    }
    portal.send(200, "application/json", list + "]}");
  });
  portal.on("/estado", HTTP_GET, []() {
    if (fromPhone()) portal.send(200, "application/json", wifiStatusJson());
  });
  portal.on("/conectar", HTTP_POST, []() {
    if (!fromPhone()) return;
    String name = portal.arg("red"), key = portal.arg("clave");
    bool keyFits = key.length() == 0 || (key.length() >= 8 && key.length() <= 64);
    if (name.length() == 0 || name.length() > 32 || !keyFits || netStep == NET_TRYING || netStep == NET_DONE) {
      portal.send(400, "text/plain", "");
      return;
    }
    strlcpy(netTrying, name.c_str(), sizeof(netTrying));
    strlcpy(tryKey, key.c_str(), sizeof(tryKey));
    tryBegun = false;
    netGoal = GOAL_WIFI;
    netError = NET_NO_ERROR;
    netGo(NET_TRYING);
    portal.send(200, "text/plain", "ok");
  });
  portal.on("/para", HTTP_POST, []() {  // La página pasó del wifi al servidor, o al revés
    if (!fromPhone()) return;
    if (netStep != NET_TRYING) {
      netGoal = portal.arg("que") == "mqtt" ? GOAL_MQTT : GOAL_WIFI;
      netGo(NET_PHONE);
    }
    portal.send(200, "text/plain", "ok");
  });
  portal.on("/servidor", HTTP_GET, []() {
    if (fromPhone()) portal.send(200, "application/json", brokerJson());
  });
  portal.on("/buscar", HTTP_GET, []() {  // Home Assistant se anuncia en la red de la casa. Tarda 3 s
    if (!fromPhone()) return;
    String found = "";
    if (WiFi.status() == WL_CONNECTED && netStep != NET_TRYING) {
      int count = MDNS.queryService("home-assistant", "tcp");
      for (int i = 0; i < count && found == ""; i++) {
        if (MDNS.address(i) != IPAddress(0, 0, 0, 0)) found = MDNS.address(i).toString();
      }
    }
    portal.send(200, "application/json", String("{\"ip\":") + wifiJsonText(found.c_str()) + "}");
  });
  portal.on("/mqtt", HTTP_POST, []() {
    if (!fromPhone()) return;
    bool ok = !brokerTest && netStep != NET_TRYING &&
              readBroker(portal.arg("host").c_str(), portal.arg("puerto").c_str(), portal.arg("usuario").c_str(), portal.arg("clave").c_str());
    if (ok) {
      netGoal = GOAL_MQTT;
      if (WiFi.status() == WL_CONNECTED) {
        netError = NET_NO_ERROR;
        netGo(NET_TRYING);
        brokerTest = true;  // Lo prueba mqttTask
      } else {
        netError = NET_NO_WIFI;
        netGo(NET_FAILED);
      }
    }
    portal.send(ok ? 200 : 400, "text/plain", "");
  });
  portal.onNotFound([]() {  // El celular pregunta por otras páginas: así descubre que debe abrir esta
    if (!fromPhone()) return;
    portal.sendHeader("Location", String("http://") + portalIp + "/");
    portal.send(302, "text/plain", "");
  });
}

static void failTry(int error, bool goBack) {
  netError = error;
  WiFi.disconnect();
  if (goBack) WiFi.begin(wifiName, wifiKeyInUse);  // Sigue en la red de antes mientras corriges
  netGo(NET_FAILED);
}

// Un paso del intento. goBack: había una red que funcionaba
static void tryNetwork(bool goBack) {
  if (!tryBegun) {
    if (WiFi.scanComplete() == WIFI_SCAN_RUNNING || millis() - netStepAt < 300) return;  // Que alcance a salir la respuesta
    WiFi.disconnect(false, false, 1000);
    wifiConnected = false;
    dropReason = tryReason = tryDrops = 0;
    WiFi.begin(netTrying, *tryKey ? tryKey : NULL);
    tryBegun = true;
    tryAt = millis();
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    strlcpy(savedName, netTrying, sizeof(savedName));
    strlcpy(savedKey, tryKey, sizeof(savedKey));
    prefs.putString("wifiName", savedName);
    prefs.putString("wifiKey", savedKey);
    strlcpy(wifiName, savedName, sizeof(wifiName));
    wifiKeyInUse = savedKey;
    wifiReady();
    netGo(NET_DONE);
    return;
  }
  if (dropReason) {  // Con mala señal la clave buena también falla a veces: se insiste una vez
    tryReason = dropReason;
    dropReason = 0;
    tryDrops++;
  } else if (millis() - tryAt < wifiTryMs) {
    return;
  }
  bool badKey = tryReason == WIFI_REASON_AUTH_FAIL || tryReason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                tryReason == WIFI_REASON_HANDSHAKE_TIMEOUT || tryReason == WIFI_REASON_AUTH_EXPIRE;
  bool missing = tryReason == WIFI_REASON_NO_AP_FOUND;
  if (millis() - tryAt >= wifiTryMs || ((badKey || missing) && tryDrops >= 2)) {
    failTry(badKey ? NET_BAD_KEY : (missing ? NET_NOT_FOUND : NET_OTHER), goBack);
  } else {
    WiFi.begin(netTrying, *tryKey ? tryKey : NULL);
  }
}

static void runNetSetup() {
  static bool routed = false;
  bool hadNetwork = WiFi.status() == WL_CONNECTED;
  WiFi.setAutoReconnect(false);  // Buscando una red perdida el radio salta de canal y tira al celular
  const char letters[] = "abcdefghjkmnpqrstuvwxyz23456789";  // Sin las que se confunden al copiarlas
  for (int i = 0; i < portalKeySize; i++) portalKey[i] = letters[esp_random() % (sizeof(letters) - 1)];

  WiFi.mode(WIFI_AP_STA);
  if (!WiFi.softAP(portalName, portalKey)) {
    netOpen = false;
    showToast("No pude abrir la red");
  }
  portalDns.start(53, "*", WiFi.softAPIP());
  if (!routed) portalRoutes();
  routed = true;
  portal.begin();
  if (WiFi.scanComplete() != WIFI_SCAN_RUNNING) WiFi.scanNetworks(true);

  while (netOpen) {
    portal.handleClient();
    bool phone = WiFi.softAPgetStationNum() > 0;
    // Si el celular se salió, hay que volver a mostrar el código. Antes, un momento para leer el error
    bool failedAlone = netStep == NET_FAILED && !phone && millis() - netStepAt > 12000;
    if (netStep == NET_OPENING || (netStep == NET_PHONE && !phone) || failedAlone) netGo(NET_QR);
    else if (netStep == NET_QR && phone) netGo(NET_PHONE);
    else if (netStep == NET_TRYING && netGoal == GOAL_WIFI) {
      tryNetwork(hadNetwork);
      if (netStep == NET_DONE) hadNetwork = true;
    }
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }

  portal.stop();
  portalDns.stop();
  WiFi.scanDelete();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);  // ESP-NOW sigue usando el radio
  WiFi.setAutoReconnect(true);
  memset(tryKey, 0, sizeof(tryKey));
  // Cerrado a medio intento: la red que se probaba no se queda
  if (netStep == NET_TRYING && netGoal == GOAL_WIFI) WiFi.disconnect(false, false, 1000);
}

// Espera que se corta al abrir la configuración
static void wifiWait(unsigned long ms, bool untilConnected) {
  unsigned long from = millis();
  while (!netOpen && millis() - from < ms && !(untilConnected && WiFi.status() == WL_CONNECTED)) {
    vTaskDelay(100 / portTICK_PERIOD_MS);
  }
}

void keepWifiAlive(void *parameters) {
  if (prefs.isKey("wifiName")) {
    prefs.getString("wifiName", savedName, sizeof(savedName));
    savedKey[0] = 0;
    prefs.getString("wifiKey", savedKey, sizeof(savedKey));
  }
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
    int why = info.wifi_sta_disconnected.reason;
    if (why != WIFI_REASON_ASSOC_LEAVE) dropReason = why;  // Esa es la báscula al soltar la red anterior
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

  bool factory = false;  // Si la guardada no aparece, se alterna con la de env.h
  for (;;) {
    if (netOpen) {
      runNetSetup();
      factory = false;
      continue;
    }
    if (WiFi.status() == WL_CONNECTED) {
      if (wifiConnected) wifiStrength = WiFi.RSSI();
      else wifiReady();
      wifiWait(10000, false);
      continue;
    }
    wifiConnected = false;
    strlcpy(wifiName, factory ? mySsid : savedName, sizeof(wifiName));
    wifiKeyInUse = factory ? myPassword : savedKey;
    while (coffeeBtnState && !netOpen) vTaskDelay(200 / portTICK_PERIOD_MS);  // Buscar red salta de canal y corta a la Zenith
    dropReason = 0;
    WiFi.begin(wifiName, *wifiKeyInUse ? wifiKeyInUse : NULL);
    wifiWait(wifiQuickMs, true);
    if (dropReason != WIFI_REASON_NO_AP_FOUND) wifiWait(wifiTryMs - wifiQuickMs, true);
    if (WiFi.status() == WL_CONNECTED || netOpen) continue;
    Serial.println("WiFi connection failed, trying again");
    factory = !factory && strcmp(savedName, mySsid) != 0;
    if (factory) continue;
    WiFi.disconnect();  // Sin red, se queda quieta en un canal para la Zenith
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
    wifiWait(wifiRestMs, false);
  }
}
