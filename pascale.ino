// ============================================================================
// INCLUDES
// ============================================================================
#include <WiFi.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <OneButton.h>
#include <TFT_eSPI.h>
#include <HX711.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <EEPROM.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <algorithm>
#include <esp_system.h>
#include <Preferences.h>
#include <FFat.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "rm67162.h"
#include "sound.h"
#include "env.h"
#include "touch_keys.h"
#include "cups.h"
#include "pascale_link.h"
#include "model.h"
#ifdef PASCALE_HORIZON
// The screens and the touch gestures already run in the simulator (just sim-horizon). The board is still
// missing here: the AXS15231B display driver, its touch chip feeding screenTouch(), and pins that are free
// on the T-Display-S3-Long for the load cell, the buzzer, the temperature sensor and the shot signal
#error "paSCALE Horizon solo corre en el simulador por ahora: just sim-horizon"
#endif

// ============================================================================
// DEFINES
// ============================================================================
#define EEPROM_ADDRESS 0 // EEPROM address to store the counter
#define EEPROM_CHECKSUM_ADDRESS 4 // Address to store checksum for validation

// ============================================================================
// PIN DEFINITIONS
// ============================================================================
const int coffeeBtnPin = 16;    // Coffee button pin
const int btn1Pin = 0;          // TARE BUTTON on LilyGo
const int btn2Pin = 21;         // NEXT SCREEN BUTTON on LilyGo
const int tareBtnPin = 14;      // TARE BUTTON (with touchButtons, pins 11-14 are in touch_keys.h)
const int DOUT = 1;             // HX711 DT pin
const int CLK = 2;              // HX711 SCK pin
const int beep = 3;             // Buzzer pin

// ============================================================================
// DISPLAY CONSTANTS
// ============================================================================
const int WIDTH = SCREEN_WIDTH;    // 536 x 240 on Nadir, 640 x 180 on Horizon: see model.h
const int HEIGHT = SCREEN_HEIGHT;

// ============================================================================
// TEMPERATURE RECORDING
// ============================================================================
const int maxRecords = 600;     // Maximum temperature records to store
float records[maxRecords];      // Temperature records array
bool brewRecords[maxRecords];   // Brew state records array
int recordIndex = 0;            // Current record index

// ============================================================================
// SHOT RECORDING (weight + temperature graph while brewing)
// ============================================================================
const int shotSampleMs = 100;        // 10 samples/s, the HX711 rate
const int maxShotSamples = 1000;     // 100 s, the timer shows ERR beyond that
const float shotGraphSeconds = 45;   // Default X axis: one gauge triangle revolution
const float shotGraphGrams = 50;     // Default Y axis for weight
const unsigned long shotHoldMs = 15000;  // Keep the brew graph on screen after the shot
const float minSavedShotSeconds = 10;    // Shorter runs (group flushes) don't replace the last shot
const float optimalShotSeconds = 30;     // Center of the green time band on the scene 4 graph
const float shotTimeTolerance = 2;       // +/- seconds around it: 28-32 s

const int flowWindowSamples = 10;        // Flow = weight gained over the last 1 s
const float shotGraphFlow = 4;           // Flow curve scale: 0-4 g/s over the graph height
const int flowSmoothSamples = 10;        // Flow curve = least-squares slope over +/- 1 s around each sample
const float firstDropGrams = 1.0;        // Weight gain that counts as the first drops (preinfusion end)

// After the pump stops the last drops keep falling: the final weight is read once it settles.
// The scale learns how long your machine drips and how fast you react, and chimes early
// enough for the cup to end on the target instead of past it.
const unsigned long settleMs = 6000;     // Longest wait for the weight to settle
const unsigned long pumpKnockMs = 500;   // Switching the pump off shakes the reading: ignore it
const int settleSamples = 10;            // Settled = within settleRange grams for 1 s
const float settleRange = 0.4;
const float maxDripGrams = 8;            // More than this is something touching the scale, not coffee
const int trendSamples = 15;             // Flow at the end of the shot: line fit over 1.5 s
const float defaultDripSeconds = 1.2;    // Drip in grams = flow when stopping * this
const float defaultReactionSeconds = 0.5;  // From the chime to the pump stopping
const float maxReactionSeconds = 1.5;    // Slower than this, you chose to go on: don't learn it
const float learnRate = 0.3;             // Weight of each new shot in what was learned

struct ShotData {
  float weights[maxShotSamples];
  float temps[maxShotSamples];
  int samples;
  float dose;                  // Dose used for this shot (g)
  float ratio;                 // Target ratio for this shot: target weight = dose * ratio
  uint32_t startedAt;          // Unix time the shot started, 0 = clock not set yet
  float finalWeight;           // Settled weight in the cup, 0 = unknown (older shots)
};
ShotData currentShot;          // Being recorded, or the one that just ended
ShotData lastShot;             // Last complete shot (saved in flash)
ShotData previousShot;         // The one before it (saved in flash), drawn in grey
bool currentShotSaved = false; // currentShot became lastShot when it ended
unsigned long shotEndMillis = 0;

// Shot history: ring file on the FAT partition, one 4 KB slot per shot (sector aligned).
// Slot = (seq - 1) % historySize; the newest shot is the highest seq found at boot.
const int historySize = 100;
const char *historyPath = "/shots.bin";
const uint32_t historyMagic = 0x53484F54;  // "SHOT"
struct ShotHeader {            // Followed by int16 weights then temps, 0.1 g / 0.1 °C
  uint32_t magic;
  uint32_t seq;                // 1, 2, 3... for every saved shot
  uint32_t startedAt;
  float dose;
  uint16_t samples;
  uint16_t ratio100;           // Target ratio x 100; 0 in older records (fixed 1:2 back then)
};
const int historySlotSize = 4096;
// Final weight (float) in the last bytes of the slot, always 0 in older records
const int historyFinalOffset = historySlotSize - sizeof(float);
static_assert(sizeof(ShotHeader) + maxShotSamples * 4 <= historyFinalOffset, "Shot doesn't fit its slot");
bool historyOk = false;              // FAT partition mounted
volatile uint32_t historySeq = 0;    // Newest saved shot, 0 = none

// Scene 4 browses the history with the scale's tare button
const unsigned long doubleClickMs = 400;
int historyView = 0;                 // Shots back from the newest (0 = lastShot)
unsigned long historyClickAt = 0;    // First click waiting for a second one, 0 = none
ShotData viewShot;                   // Older shot read from the history
ShotData viewCompare;                // The one before it, drawn in grey
const float historyAnimSpeed = 30;   // Seconds of shot drawn per second of animation
unsigned long historyAnimAt = 0;     // When the scene 4 curves started drawing themselves

const char *timeZone = "CST6";       // POSIX TZ: Mexico City, UTC-6 without DST

// ============================================================================
// SETTINGS (persisted in flash with Preferences)
// ============================================================================
const float defaultDose = 18.0;       // g of ground coffee
const float defaultRatio = 2.0;       // 1:2 espresso; target weight = dose * ratio
const float ratios[] = {1.0, 1.5, 2.0, 2.5, 3.0};  // Stepped from the menu
const int ratioCount = sizeof(ratios) / sizeof(ratios[0]);
const float minDose = 5;              // Accepted range when setting the dose from the scale
const float maxDose = 40;
const int backflushEvery = 50;        // shots
const int descaleEvery = 500;         // shots
const int stabilitySeconds = 60;      // Window for the temperature variation (max-min)
const int preheatSeconds = 600;       // Warm-up time since the boiler starts heating
const float coldTemp = 60.0;          // Below this and not rising, the machine is off

// Electricity, estimated from how much the boiler temperature climbs (no power meter).
// Gaggia Classic Evo Pro, 1370 W heater: fitted to 8 days of readings, about +/-20 %.
// With a metering plug: new value = this one * real kWh / shown kWh
const float boilerKjPerDegree = 1.9;
// CFE, Tarifa 1 of June 2026 plus 16 % IVA. Stepped with a BOOT double click on scene 5
struct Tariff { const char *name; float pesosPerKwh; };
const Tariff tariffs[] = {{"Básico", 1.125 * 1.16}, {"Intermedio", 1.369 * 1.16}, {"Excedente", 4.004 * 1.16}};
const int tariffCount = sizeof(tariffs) / sizeof(tariffs[0]);
const float hotTemp = 80.0;           // Above this the machine counts as on
const unsigned long idleReminderSeconds = 2 * 3600;  // On this long without a shot: remind once
const int energyDays = 14;
struct EnergyDay {
  uint32_t date;                      // 20261217 in local time, 0 = clock not set yet
  float kwh;
  uint32_t hotSeconds;
  uint16_t shots;
  uint16_t coffee;                    // Ground coffee, 0.1 g. Was the high half of shots: 0 in older days
};
static_assert(sizeof(EnergyDay) == 16, "Saved days would no longer load");
// Caffeine in the cup per gram of ground arabica (mg). Studies measure 110-177 mg in a double
const float caffeinePerGram = 8.5;
EnergyDay energy[energyDays];         // Newest first: energy[0] is today
enum EnergyUnit { UNIT_PESOS, UNIT_KWH, UNIT_COFFEE, UNIT_COUNT };
int energyUnit = UNIT_PESOS;          // What scene 5 shows, changed with the scale's tare button
int tariff = 2;                       // What you would save by using less
unsigned long idleSeconds = 0;        // Hot since the last shot

Preferences prefs;
float dose = defaultDose;
float targetRatio = defaultRatio;
int soundMode = SOUND_MODE_MAX;       // Stepped by pressing both buttons
int backflushDoneAt = 0;              // Shot counter at the last backflush
int descaleDoneAt = 0;                // Shot counter at the last descale
float dripSeconds = defaultDripSeconds;          // Learned from every shot
float reactionSeconds = defaultReactionSeconds;  // Learned from the shots stopped at the chime

// Scene 3 is a menu: the scale's tare button moves, BOOT changes or enters, MENU goes back
enum MenuItem { MENU_RATIO, MENU_DOSE, MENU_FIGURES, MENU_SOUND, MENU_SAVER, MENU_TARIFF, MENU_BACKFLUSH, MENU_DESCALE,
                MENU_CALIBRATE, MENU_WIFI, MENU_MQTT, MENU_ZENITH, MENU_GAMES, MENU_SYSTEM, MENU_COUNT };
enum MenuLevel { MENU_LIST, MENU_PICK_FIGURES, MENU_PICK_GAME, MENU_CONFIRM };
int menuItem = MENU_RATIO;
int menuLevel = MENU_LIST;
int menuFigure = 0;                   // Being switched on or off
unsigned long menuPressedAt = 0;

// Shot figures (art.h) that may come up in a shot or in the screensaver, one bit each
const int figureCount = 14;
int figures = (1 << figureCount) - 1;

// Calibration with a known weight, opened from the menu
enum CalStep { CAL_OFF, CAL_EMPTY, CAL_WEIGHT, CAL_MEASURING, CAL_DONE };
const int calWeights[] = {20, 50, 100, 180, 200, 500};  // References to choose from (g)
const int calWeightCount = sizeof(calWeights) / sizeof(calWeights[0]);
volatile int calStep = CAL_OFF;
int calWeight = 100;
bool calPicked = false;               // Chosen with the tare button, not suggested
float calShown = 0;                   // What the scale said for calWeight before calibrating
float scaleFactor = scaleSetup;       // HX711 counts per gram, replaced by the calibration

// WiFi and MQTT setup, opened from the menu: the scale opens its own network, a phone joins it with
// the QR code and fills in a page there (wifi_setup.h). The screen only sets netOpen
enum NetStep { NET_OPENING, NET_QR, NET_PHONE, NET_TRYING, NET_FAILED, NET_DONE };
enum NetError { NET_NO_ERROR, NET_BAD_KEY, NET_NOT_FOUND, NET_OTHER, NET_NO_WIFI };
enum NetGoal { GOAL_WIFI, GOAL_MQTT };
const unsigned long netIdleMs = 10 * 60000UL;  // Closes on its own after this long in the same step
const unsigned long netDoneMs = 20000;
const char portalName[] = "pascale";
const char portalIp[] = "192.168.4.1";
const int portalKeySize = 8;
char portalKey[portalKeySize + 1] = "";  // A new one every time
volatile bool netOpen = false;

// paSCALE Zenith, the display that shows the shot over the radio (pascale_link.h)
const unsigned long zenithPairMs = 60000;
unsigned long zenithPairAt = 0;           // Since when it waits for a new display; 0 = it doesn't
volatile unsigned long zenithHeardAt = 0; // Last answer of a linked display
volatile bool zenithNew = false;          // One was just linked
volatile int netStep = NET_OPENING;
volatile int netError = NET_NO_ERROR;
volatile int netGoal = GOAL_WIFI;        // What is being set up
unsigned long netStepAt = 0;
char netTrying[64] = "";                 // Network or MQTT server being tried
char wifiName[33] = mySsid;              // In use, or the one being looked for

// MQTT server. Starts as the one in env.h; the phone page replaces it. Only mqttTask writes `broker`
struct Broker {
  char host[64];
  int port;
  char user[65], key[97];                // Empty user = the server doesn't ask for one
};
Broker broker = {mqttServer, mqttPort, mqttUser, mqttPassword};
Broker brokerTry;                        // Saved only if it connects
volatile bool brokerTest = false;        // brokerTry is ready for mqttTask to try it
volatile bool mqttConnected = false;
volatile unsigned long mqttSentAt = 0;   // Last message, so the menu can draw it

// Hidden game (doom_game.h): five quick BOOT clicks on menu > sistema
enum DoomState { DOOM_OFF, DOOM_WAITING, DOOM_LOADING, DOOM_PLAYING };
int doomState = DOOM_OFF;
void doomTap(int taps);

// Coffee games (games.h), from menu > juegos
const int gameCount = 8;
int gameOn = -1;                      // The one being played, -1 = none
int menuGame = 0;                     // The one picked in the menu
int gameRecords[gameCount] = {-1, -1, -1, -1, -1, -1, -1, -1};  // -1 = never played
void gameOpen(int game);

// Screensaver, so the AMOLED doesn't burn in
const int saverOptions[] = {1, 5, 15, 30, 0};  // Minutes without use, 0 = never
const int saverOptionCount = sizeof(saverOptions) / sizeof(saverOptions[0]);
int saverMinutes = 5;
bool saver = false;
unsigned long activeAt = 0;

// Short message in the middle of the screen (dose set, mute, maintenance done)
char toastText[48] = "";
unsigned long toastUntil = 0;

// Both buttons pressed together = next sound mode; their own actions are skipped meanwhile
bool comboActive = false;
unsigned long comboReleasedAt = 0;

// ============================================================================
// STATE VARIABLES
// ============================================================================
bool wifiConnected = false;
volatile bool tare = false;           // Tare in progress (weightTask)
volatile bool tareRequested = false;  // Tare requested from any task
volatile bool tareBtnPressed = false; // Scale's tare button, set by tareButtonTask, handled in loop()
volatile bool tareBtnDown = false;    // Held right now
volatile float weightRaw = 0;         // Last reading, unfiltered: the games need it fast
volatile bool scaleConnected = false; // HX711 answering with valid data
volatile bool tempSensorOk = true;    // DS18B20 gave a valid reading recently
const char *resetReason = "";         // Why the ESP32 last restarted (brownout = voltage dip)
bool counterIncremented = false;

int coffeeBtnState = 0;
int coffeeShotCounter = 0;
int timer = 0;
int wifiStrength = -80;
int autoTare = 0;                     // Auto-tare progress, 0-100
int autoTareCup = -1;                 // Cup resting on the scale (index in cups), -1 = none
unsigned long autoTareSince = 0;
volatile bool stopAlert = false;      // Time to stop the pump (until it stops)
unsigned long stopAlertAt = 0;
int scene = 2;
// Menu button order; long press always returns to the main screen (2)
const int sceneOrder[] = {2, 4, 1, 5, 3};
const int sceneCount = sizeof(sceneOrder) / sizeof(sceneOrder[0]);

float weight = 0;
float lastShotTime = 0;
float temp = 0.0;

unsigned long startupTime = 0;
unsigned long heatingSince = 0;  // startupTime when the boiler started heating from cold
bool boilerOff = false;          // The scale stays powered while the machine is off

IPAddress myIP;

// ============================================================================
// LIBRARY OBJECTS
// ============================================================================
OneWire ourWire(10);                    // Temperature sensor pin
OneButton btn1(btn1Pin, true);
OneButton btn2(btn2Pin, true);

TFT_eSPI tft = TFT_eSPI();
TFT_eSprite sprite = TFT_eSprite(&tft);
HX711 scale;
DallasTemperature sensors(&ourWire);

// MQTT
WiFiClient espClient;
PubSubClient mqttClient(espClient);

// ============================================================================
// SOUNDS (buzzer on `beep` pin, played by soundTask so nothing blocks)
// ============================================================================

const int soundStepMs = 4;  // How often soundTask updates pitch and volume

QueueHandle_t soundQueue = NULL;

// Touch keys: touchTask finds the fingers, loop() does what they ask
QueueHandle_t touchQueue = NULL;
TouchPads touchPads;

// ============================================================================
// CUPS (auto-tare when a known cup rests on the scale)
// ============================================================================
struct Cup {
  float minWeight, maxWeight;  // Detection range (g)
  const CupModel &model;       // 3D shape and colors, in cups.h
};

const Cup cups[] = {
  {52,  56,  cupJug},       // Espresso
  {121, 127, cupMarzocco},  // La Marzocco 124 g
  {179, 182, cupTumbler},   // Big cup
  {288, 294, cupBlue},      // Loveramics blue 291 g
  {296, 302, cupGray},      // Loveramics gray 299 g
  {307, 313, cupBlack},     // Loveramics black 310 g
  {315, 321, cupPink},      // Loveramics pink 318 g
};
const int cupCount = sizeof(cups) / sizeof(cups[0]);
const unsigned long autoTareMs = 3000;  // How long the cup must rest before it is tared

// Declared here: Arduino doesn't auto-generate prototypes for default arguments
void tareFunction(bool autoTared = false);
bool uiBoot(unsigned long ms);  // In ui.h, included below with the rest of the screen code
void keepWifiAlive(void *parameters);  // In wifi_setup.h

// ============================================================================
// GLOBAL VARIABLES
// ============================================================================

// Can be called from any task; drops the sound if the queue is full
void playSound(uint8_t sound, uint16_t pitch) {
  SoundCue cue = {sound, pitch, 100};
  if (soundQueue == NULL || !soundFits(soundMode, cue)) return;
  xQueueSend(soundQueue, &cue, 0);
  soundHeard = cue;
  soundHeardCount++;
}

// The newest sound replaces the one playing. The pulse width sets the volume
void soundTask(void * parameters) {
  SoundVoice voice;
  SoundCue cue;
  ledcAttach(beep, 2700, 10);
  ledcWrite(beep, 0);
  for (;;) {
    while (xQueueReceive(soundQueue, &cue, voice.playing() ? 0 : portMAX_DELAY) == pdTRUE) voice.start(cue, millis());
    float hz, loud;
    voice.read(millis(), hz, loud);
    if (hz > 0) ledcChangeFrequency(beep, hz, 10);
    ledcWrite(beep, hz > 0 ? max(1.0f, asinf(min(1.0f, loud)) * 1024 / (float)PI) : 0);
    vTaskDelay(soundStepMs / portTICK_PERIOD_MS);
  }
}

// Each screen has its own note; the main one is E7, the target note
uint16_t channelPitch() {
  int i = 0;
  while (i < sceneCount && sceneOrder[i] != scene) i++;
  return scene == 2 ? 1000 : soundScale[i % (soundScaleSize - 1)] * 1000UL / E7;
}

const char *getResetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "Encendido";
    case ESP_RST_BROWNOUT: return "Bajón de voltaje";  // Supply voltage dipped (e.g. a motor starting)
    case ESP_RST_SW:       return "Actualización";  // OTA update or ESP.restart()
    case ESP_RST_PANIC:    return "Error interno";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "Se trabó";
    case ESP_RST_EXT:      return "Botón de reset";
    default:               return "Desconocido";
  }
}

void setup() {
  resetReason = getResetReason();
  soundQueue = xQueueCreate(8, sizeof(SoundCue));
  xTaskCreate(soundTask, "soundTask", 4096, NULL, 2, NULL);  // Above loop(): late steps are audible

  pinMode(PIN_LED, OUTPUT);
  pinMode(38, OUTPUT);
  pinMode(coffeeBtnPin, INPUT);
  if (!touchKeys) pinMode(tareBtnPin, INPUT_PULLUP);
  pinMode(DOUT, INPUT);
  pinMode(CLK, OUTPUT);
  EEPROM.begin(512); // Initialize EEPROM with a size of 512 bytes  
  
  // Read the counter value from EEPROM with validation
  unsigned long storedCounter = 0;
  EEPROM.get(EEPROM_ADDRESS, storedCounter);
  unsigned long storedChecksum = 0;
  EEPROM.get(EEPROM_CHECKSUM_ADDRESS, storedChecksum);
  
  // Validate the stored data
  if (storedChecksum == (storedCounter * 12345 + 67890)) {
    coffeeShotCounter = storedCounter;
    Serial.print("Counter loaded from EEPROM: ");
    Serial.println(coffeeShotCounter);
  } else {
    coffeeShotCounter = 0;
    Serial.println("Invalid EEPROM data, counter reset to 0");
  }
  sensors.begin();
  rm67162_init();
  lcd_setRotation(3);
  sprite.createSprite(WIDTH, HEIGHT);
  sprite.fillScreen(TFT_BLACK);
  sprite.setTextColor(TFT_WHITE);
  sprite.setTextDatum(MC_DATUM);
  sprite.setSwapBytes(true);
  loadSettings();  // Before the first sound, which depends on the saved mode
  playSound(SOUND_BOOT);
  unsigned long bootAt = millis();
  bool booting = true;
  while (booting) {  // CRT power-on; its last frame stays until loop() starts
    booting = uiBoot(millis() - bootAt);
    lcd_PushColors(0, 0, 536, 240, (uint16_t *)sprite.getPointer());
  }
  Serial.begin(9600);
  scale.begin(DOUT, CLK, true); // fastProcessor: respect HX711 SCK timing on ESP32-S3
  pinMode(DOUT, INPUT_PULLUP);  // Unplugged HX711 reads as "not ready" instead of noise
  scale.set_scale(scaleFactor);
  // After power-up the HX711 needs ~400 ms for its first sample: wait for it, or the
  // boot tare fails and weightTask then "connects" the scale with its sound.
  scaleConnected = scale.wait_ready_timeout(1000, 1) && tareScale(20);
  if (!scaleConnected) {
    Serial.println("HX711 not connected, running without scale");
  }

  Serial.print("Reset reason: ");
  Serial.println(resetReason);

  setenv("TZ", timeZone, 1);  // Local time for the shot dates, before NTP sets the clock
  tzset();
  initHistory();

  // Stricter debounce than the 50 ms default, against electrical noise
  btn1.setDebounceTicks(80);  // ms (OneButton 2.0.x API)
  btn2.setDebounceTicks(80);

  // BOOT: click = tare, double click = dose from the scale (scene 5: tariff, scene 3: previous option),
  // long press = maintenance done
  btn1.setClickTicks(300);  // Shorter wait for the double click, so the tare isn't delayed much
  btn1.attachClick([]() { if (!comboActive) bootClick(); });
  btn1.attachDoubleClick([]() { if (!comboActive) bootDoubleClick(); });
  btn1.attachLongPressStart([]() { if (!comboActive) bootLongPress(); });
  btn1.attachMultiClick([]() {  // Three or more
    if (!comboActive && !wakeScreen() && scene == 3 && menuItem == MENU_SYSTEM) doomTap(btn1.getNumberClicks());
  });
  btn2.attachClick([]() { if (!comboActive) menuClick(); });
  btn2.attachLongPressStop([]() { if (!comboActive) menuLongPress(); });

  WiFi.mode(WIFI_STA);  // ESP-NOW needs the radio on before keepWifiAlive connects
  espNowInit();

  xTaskCreate(
    weightTask,
    "weightTask",
    10000,
    NULL,
    1,
    NULL
  );

  if (touchKeys) {
    touchQueue = xQueueCreate(16, sizeof(TouchNote));
    xTaskCreate(touchTask, "touchTask", 4096, NULL, 1, NULL);
  } else {
    xTaskCreate(tareButtonTask, "tareButtonTask", 2048, NULL, 1, NULL);
  }

  xTaskCreate(
    timerTask,
    "timerTask",
    10000,
    NULL,
    2,
    NULL
  );

  xTaskCreatePinnedToCore(
    keepWifiAlive,
    "keepWifiAlive",
    10000,
    NULL,
    1,
    NULL,
    CONFIG_ARDUINO_RUNNING_CORE
  );

  xTaskCreate(
    getTemperatureTask,
    "getTemperatureTask",
    10000,
    NULL,
    1,
    NULL
  );

  xTaskCreate(
    mqttTask,
    "mqttTask",
    8192,
    NULL,
    1,
    NULL
  );

}

// Can be called from any task: only weightTask touches the HX711,
// and only loop() draws on the screen.
void tareFunction(bool autoTared) {
  if (tare || tareRequested) return;
  playSound(autoTared ? SOUND_AUTO_TARE : SOUND_TARE);
  weight = 0;
  timer = 0;
  lastShotTime = 0;
  tareRequested = true;
}

// Never blocks for long, so everything else keeps working without the scale.
// Returns false if the HX711 doesn't answer (unplugged) or saturates (load cell unplugged).
bool readScaleRaw(long &raw) {
  if (!scale.wait_ready_timeout(200, 1)) return false;
  raw = (long)scale.read();
  return raw > -8388608 && raw < 8388607;
}

bool readScaleAverage(int samples, float &avg) {
  float sum = 0;
  for (int i = 0; i < samples; i++) {
    long raw;
    if (!readScaleRaw(raw)) return false;
    sum += raw;
  }
  avg = sum / samples;
  return true;
}

// Trimmed mean: drops the lowest and highest quarter, so a sample corrupted by an
// electrical spike doesn't shift the result. spread: range of the samples kept
bool readScaleTrimmed(int samples, float &avg, float &spread) {
  const int maxSamples = 32;
  long values[maxSamples];
  samples = min(samples, maxSamples);
  for (int i = 0; i < samples; i++) {
    if (!readScaleRaw(values[i])) return false;
  }
  std::sort(values, values + samples);
  int from = samples / 4;
  int to = samples - samples / 4;
  double sum = 0;
  for (int i = from; i < to; i++) sum += values[i];
  avg = sum / (to - from);
  spread = values[to - 1] - values[from];
  return true;
}

bool tareScale(int samples) {
  float avg, spread;
  if (!readScaleTrimmed(samples, avg, spread)) return false;
  scale.set_offset((long)avg);
  return true;
}

// Runs inside weightTask only
void doCalibrate() {
  float raw, spread;
  bool ok = readScaleTrimmed(20, raw, spread);
  finishCalibration(ok ? (raw - scale.get_offset()) / calWeight : 0, ok ? fabsf(spread / scaleFactor) : 0);
  scale.set_scale(scaleFactor);
}

// Scale's tare button, on a long cable that picks up the pump's interference.
// Sampled every 5 ms: it fires once after 50 ms of continuous LOW (so spikes never tare)
// and must read released for 50 ms before it can fire again.
void tareButtonTask(void * parameters) {
  const int stableSamples = 10;
  bool pressed = false;
  int count = 0;
  for (;;) {
    bool low = digitalRead(tareBtnPin) == LOW;
    if (low == pressed) {
      count = 0;
    } else if (++count >= stableSamples) {
      pressed = low;
      count = 0;
      tareBtnDown = pressed;
      if (pressed) tareBtnPressed = true;
    }
    vTaskDelay(5 / portTICK_PERIOD_MS);
  }
}

// The four touch keys. Finds the fingers and queues what they did for loop()
void touchTask(void * parameters) {
  unsigned long shownAt = 0;
  int light[TOUCH_COUNT] = {};
  for (int i = 0; i < TOUCH_COUNT; i++) ledcAttachChannel(touchLights[i], touchLightHz, 8, touchLightChannel + i);
  for (;;) {
    uint32_t raw[TOUCH_COUNT];
    for (int i = 0; i < TOUCH_COUNT; i++) raw[i] = touchRead(touchPins[i]);
    touchPads.update(raw, millis(), [](int key, int what) {
      TouchNote note = {(uint8_t)key, (uint8_t)what};
      xQueueSend(touchQueue, &note, 0);
    });
    for (int i = 0; i < TOUCH_COUNT; i++) {
      int next = touchFade(light[i], touchPads.down[i] ? 255 : touchWanted[i]);
      if (next != light[i]) ledcWrite(touchLights[i], light[i] = next);
    }
    // To choose touchThreshold (`just logs`): how much each key rises, while something is near
    float most = 0;
    for (int i = 0; i < TOUCH_COUNT; i++) most = max(most, touchPads.rise(i));
    if (most > touchThreshold * 0.3f && millis() - shownAt > 250 && Serial) {
      shownAt = millis();
      Serial.printf("Touch (%% over rest, counts from %.1f):", (float)touchThreshold);
      for (int i = 0; i < TOUCH_COUNT; i++) Serial.printf("  %s %.1f%s", touchNames[i], touchPads.rise(i), touchPads.down[i] ? "*" : "");
      Serial.println();
    }
    vTaskDelay(touchSampleMs / portTICK_PERIOD_MS);
  }
}

// by: 1 = next, -1 = previous
void stepRatio(int by) {
  int i = 0;
  while (i < ratioCount && fabs(ratios[i] - targetRatio) > 0.01f) i++;
  targetRatio = ratios[i < ratioCount ? (i + by + ratioCount) % ratioCount : 0];
  prefs.putFloat("ratio", targetRatio);
  playSound(SOUND_MENU);
}

// Steps through the ratios, from the menu
void nextRatio() {
  stepRatio(1);
}

// Runs inside weightTask only
void doTare() {
  tare = true;
  weight = 0;
  if (scaleConnected) {
    // Wait for the scale to settle before taring
    vTaskDelay(500 / portTICK_PERIOD_MS);
    scaleConnected = tareScale(20);
  }
  weight = 0;
  tareRequested = false;
  tare = false;
}

void weightTask(void * parameters) {
  const int maxFailedReads = 10;  // ~1-2 s of failed reads before "disconnected"
  int failedReads = 0;
  bool hasPendingJump = false;
  float pendingJump = 0;
  float filtered = 0;

  for (;;) {
    if (tareRequested) {
      doTare();
      filtered = 0;
      hasPendingJump = false;
    }

    if (calStep == CAL_MEASURING) doCalibrate();

    float raw;
    if (tareRequested) {
      // Tare pending, handled on next iteration
    } else if (!readScaleAverage(1, raw)) { // Every HX711 sample (10 SPS), smoothing below
      // Isolated failures are electrical noise: skip the sample, keep the last weight
      if (failedReads < maxFailedReads) failedReads++;
      if (failedReads >= maxFailedReads) {
        if (scaleConnected) {
          Serial.println("Scale disconnected");
          playSound(SOUND_SCALE_DISCONNECTED);
        }
        scaleConnected = false;
        weight = 0;
        filtered = 0;
      }
    } else if (!scaleConnected) {
      // Scale just plugged in: tare before trusting its readings
      Serial.println("Scale connected");
      playSound(SOUND_SCALE_CONNECTED);
      failedReads = 0;
      scaleConnected = true;
      tareRequested = true;
    } else {
      failedReads = 0;
      float g = (raw - scale.get_offset()) / scale.get_scale();
      float diff = fabs(g - filtered);
      weightRaw = g;
      if (diff > 20 && !(hasPendingJump && fabs(g - pendingJump) < 10)) {
        // A big jump must be confirmed by the next sample: a single corrupted read
        // (electrical spike) is dropped, a real cup is accepted ~100 ms later
        hasPendingJump = true;
        pendingJump = g;
      } else {
        hasPendingJump = false;
        // Adaptive smoothing: follow real changes almost instantly, filter only small noise
        if (diff > 5) filtered = g;
        else if (diff > 1) filtered = filtered * 0.4f + g * 0.6f;
        else filtered = filtered * 0.75f + g * 0.25f;
        weight = fabs(filtered) < 0.5f ? 0.0f : filtered;
      }
    }
    recordShot();
    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

const int brewPollMs = 10;       // Brew switch polling period
const int brewDebounceMs = 50;   // Switch must be stable this long to count as a change

void timerTask(void * parameters) {
  int lastRawState = digitalRead(coffeeBtnPin);
  unsigned long rawChangedAt = millis();
  unsigned long brewStart = 0;
  unsigned long lastSecond = millis();
  for (;;) {
    unsigned long now = millis();

    // Debounced brew switch, polled fast so the timer and graph start on time
    int rawState = digitalRead(coffeeBtnPin);
    if (rawState != lastRawState) {
      lastRawState = rawState;
      rawChangedAt = now;
    }
    if (rawState != coffeeBtnState && now - rawChangedAt >= brewDebounceMs) {
      coffeeBtnState = rawState;
      brewStart = now;
      timer = 0;  // Starts a new shot, or resets on release
    }

    if (coffeeBtnState) {
      timer = (now - brewStart) / 1000;
      lastShotTime = timer;
    }

    // Once per second
    if (now - lastSecond >= 1000) {
      lastSecond += 1000;
      recordTemperature();
      startupTime++;
      trackHeating();
      trackEnergy();
      if (!boilerOff && startupTime - heatingSince == preheatSeconds) {  // End of PREHEAT
        playSound(SOUND_PREHEAT_DONE);
      }
    }
    vTaskDelay(brewPollMs / portTICK_PERIOD_MS);
  }
}

void startOta() {
  ArduinoOTA.setHostname(boardName);

  ArduinoOTA.onStart([]() {
    String type;
    if (ArduinoOTA.getCommand() == U_FLASH) {
      type = "sketch";
    } else {  // U_SPIFFS
      type = "filesystem";
    }

    // NOTE: if updating SPIFFS this would be the place to unmount SPIFFS using SPIFFS.end()
    Serial.println("Start updating " + type);
  })
  .onEnd([]() {
    Serial.println("\nEnd");
  })
  .onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
  })
  .onError([](ota_error_t error) {
    Serial.printf("Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) {
      Serial.println("Auth Failed");
    } else if (error == OTA_BEGIN_ERROR) {
      Serial.println("Begin Failed");
    } else if (error == OTA_CONNECT_ERROR) {
      Serial.println("Connect Failed");
    } else if (error == OTA_RECEIVE_ERROR) {
      Serial.println("Receive Failed");
    } else if (error == OTA_END_ERROR) {
      Serial.println("End Failed");
    }
  });

  ArduinoOTA.begin();
}

const char *wifiKeyInUse = myPassword;  // Of wifiName
#include "wifi_setup.h"

const float maxTempJump = 15.0;  // Max plausible change between readings (1 s)
const int maxTempRejects = 3;    // Accept a sustained jump after this many readings

const int tempFailsBeforeReset = 5;      // Re-init the OneWire bus after this many failed reads
const unsigned long tempStaleMs = 10000; // Show ERR after this long without a valid reading

void getTemperatureTask(void * parameters) {
  bool hasValidTemp = false;
  bool steamReady = false;
  int rejected = 0;
  int failed = 0;
  unsigned long lastValidMillis = millis();
  for(;;) {
    sensors.requestTemperatures();
    float t = sensors.getTempCByIndex(0);

    // -127 (DEVICE_DISCONNECTED_C) = failed read, e.g. noise when the brew switch toggles
    bool valid = t != DEVICE_DISCONNECTED_C && t > -55;
    // 85.0 is the DS18B20 power-on value: the sensor was reset by a voltage dip
    if (valid && t == 85.0f && hasValidTemp && fabs(temp - 85.0f) > 2) valid = false;

    if (!valid) {
      failed++;
      if (failed % tempFailsBeforeReset == 0) {
        Serial.println("Temp sensor not responding, resetting OneWire bus");
        sensors.begin();
      }
    } else {
      failed = 0;
      lastValidMillis = millis();
      tempSensorOk = true;
    }
    if (millis() - lastValidMillis > tempStaleMs) {
      tempSensorOk = false;
    }

    if (valid) {
      if (hasValidTemp && fabs(t - temp) > maxTempJump && rejected < maxTempRejects) {
        rejected++;
      } else {
        temp = t;
        hasValidTemp = true;
        rejected = 0;
      }
    }

    // Announce steam once; re-arm after cooling 3 °C below (avoids repeats around the threshold)
    if (!steamReady && temp > steamTemp) {
      steamReady = true;
      playSound(SOUND_STEAM_READY);
    } else if (steamReady && temp < steamTemp - 3) {
      steamReady = false;
    }
    vTaskDelay(1000 / portTICK_PERIOD_MS);
  }
}

// ============================================================================
// ESP-NOW LINK (paSCALE Zenith, see pascale_link.h)
// ============================================================================
const unsigned long espNowSendMs = 100;  // 10 packets/s, the HX711 rate
uint8_t espNowBroadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
bool espNowReady = false;

// Broadcast: no pairing, any display listening on the router's channel receives it
void espNowInit() {
  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, espNowBroadcast, 6);
  peer.channel = 0;  // 0 = current channel, follows the router once connected
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  espNowReady = esp_now_add_peer(&peer) == ESP_OK;
  esp_now_register_recv_cb(onZenithHello);
}

// What Zenith shows. Runs on every loop(): shot times in ms from the debounced coffeeBtnState edges.
// Apart from the radio, so the simulator sends exactly the same
LinkPacket linkPacket() {
  static unsigned long brewStart = 0;
  static uint32_t lastShotMs = 0;
  static bool lastBrewing = false;

  unsigned long now = millis();
  bool brewing = coffeeBtnState;
  if (brewing && !lastBrewing) brewStart = now;
  if (!brewing && lastBrewing) lastShotMs = now - brewStart;
  if (!brewing && lastShotTime == 0) lastShotMs = 0;  // Cleared by a tare, like the main screen
  lastBrewing = brewing;

  LinkPacket pkt = {};
  pkt.magic = RLINK_MAGIC;
  pkt.version = RLINK_VERSION;
  pkt.flags = (brewing ? RLINK_FLAG_BREWING : 0) |
              (tare || tareRequested ? RLINK_FLAG_TARE : 0) |
              (scaleConnected ? 0 : RLINK_FLAG_NO_SCALE) |
              (tempSensorOk ? 0 : RLINK_FLAG_TEMP_ERR) |
              (brewing && stopAlert ? RLINK_FLAG_STOP : 0);
  pkt.weight = weight;
  pkt.target = targetWeight();
  pkt.dose = dose;
  pkt.shotMs = brewing ? now - brewStart : 0;
  pkt.lastShotMs = lastShotMs;
  pkt.temp = temp;
  pkt.graphTMin = minTemp;
  pkt.graphTMax = maxTemp;
  pkt.optTMin = optimalMin;
  pkt.optTMax = optimalMax;
  pkt.steamT = steamTemp;
  pkt.gridStep = graphScale;
  return pkt;
}

// In the WiFi task: only takes note, updateZenith() does the rest
void onZenithHello(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  LinkHello hello;
  uint8_t mine[6];
  if (len != (int)sizeof(hello)) return;
  memcpy(&hello, data, sizeof(hello));
  if (hello.magic != RLINK_HELLO_MAGIC || hello.version != RLINK_VERSION) return;
  if (esp_wifi_get_mac(WIFI_IF_STA, mine) != ESP_OK || memcmp(mine, hello.scale, 6)) return;
  zenithHeardAt = millis();
  if (hello.flags & RLINK_HELLO_NEW) zenithNew = true;
}

void handleEspNow() {
  static unsigned long lastSend = 0, lastBeacon = 0;
  LinkPacket pkt = linkPacket();
  unsigned long now = millis();
  if (!espNowReady) return;
  if (now - lastSend >= espNowSendMs) {
    lastSend = now;
    esp_now_send(espNowBroadcast, (uint8_t *)&pkt, sizeof(pkt));
  }
  if (now - lastBeacon >= (zenithPairing() ? 200 : 1000)) {
    lastBeacon = now;
    LinkBeacon beacon = {RLINK_BEACON_MAGIC, RLINK_VERSION, (uint8_t)(zenithPairing() ? RLINK_BEACON_PAIR : 0), 0};
    wifi_second_chan_t second;
    if (esp_wifi_get_channel(&beacon.channel, &second) == ESP_OK) esp_now_send(espNowBroadcast, (uint8_t *)&beacon, sizeof(beacon));
  }
}

// ============================================================================
// MQTT FUNCTIONS
// ============================================================================
// "online" while connected. The server itself publishes "offline" when the scale disappears, so
// Home Assistant shows "unavailable" instead of the last weight
const char *mqttAliveTopic = mqttId "/status";

void sendDiscoveryMsg(const char* sensorId, const char* name, const char* unit, const char* icon, const char* valueTemplate) {
  String discoveryTopic = "homeassistant/sensor/" mqttId "/" + String(sensorId) + "/config";
  
  StaticJsonDocument<512> doc;
  doc["name"] = name;
  doc["unique_id"] = mqttId "_" + String(sensorId);
  doc["state_topic"] = mqttId "/state";
  doc["value_template"] = valueTemplate;
  doc["icon"] = icon;
  doc["availability_topic"] = mqttAliveTopic;
  if (strlen(unit) > 0) {
    doc["unit_of_measurement"] = unit;
  }
  
  JsonObject device = doc.createNestedObject("device");
  device["identifiers"][0] = mqttId "_01";
  device["name"] = "paSCALE Nadir";
  device["model"] = "ESP32-S3 LilyGo";
  device["manufacturer"] = "paSCALE";
  
  String payload;
  serializeJson(doc, payload);
  mqttClient.publish(discoveryTopic.c_str(), payload.c_str(), true);
}

bool mqttLogin(const Broker &b) {
  bool named = *b.user;
  mqttClient.setServer(b.host, b.port);  // Keeps the pointer: b must stay in memory
  String clientId = mqttId "-" + String(WiFi.macAddress());
  mqttConnected = mqttClient.connect(clientId.c_str(), named ? b.user : NULL, named ? b.key : NULL,
                                     mqttAliveTopic, 0, true, "offline");
  if (!mqttConnected) {
    Serial.print("MQTT: connection failed, rc=");
    Serial.println(mqttClient.state());
    return false;
  }
  Serial.println("MQTT: connected");
  mqttClient.publish(mqttAliveTopic, "online", true);

  // Send Home Assistant Auto-Discovery messages
  sendDiscoveryMsg("temperature",    "Temperatura",     "°C",   "mdi:thermometer",       "{{ value_json.tmp }}");
  sendDiscoveryMsg("weight",         "Peso",            "g",    "mdi:scale",             "{{ value_json.w }}");
  sendDiscoveryMsg("timer",          "Timer",           "s",    "mdi:timer",             "{{ value_json.t }}");
  sendDiscoveryMsg("last_shot_time", "Último Shot",     "s",    "mdi:coffee",            "{{ value_json.ls }}");
  sendDiscoveryMsg("shot_counter",   "Contador Shots",  "shots","mdi:counter",           "{{ value_json.s }}");
  sendDiscoveryMsg("wifi_rssi",      "Señal WiFi",      "dBm", "mdi:wifi",              "{{ value_json.rssi }}");
  sendDiscoveryMsg("pump_state",     "Estado Bomba",    "",     "mdi:pump",              "{{ value_json.b }}");
  sendDiscoveryMsg("dose",           "Dosis",           "g",    "mdi:coffee-maker",      "{{ value_json.d }}");
  sendDiscoveryMsg("ratio",          "Ratio",           "",     "mdi:scale-balance",     "{{ value_json.r }}");
  return true;
}

void saveBroker() {
  prefs.putString("mqHost", broker.host);
  prefs.putInt("mqPort", broker.port);
  prefs.putString("mqUser", broker.user);
  prefs.putString("mqKey", broker.key);
}

void loadBroker() {
  if (!prefs.isKey("mqHost")) return;
  prefs.getString("mqHost", broker.host, sizeof(broker.host));
  broker.port = prefs.getInt("mqPort", mqttPort);
  broker.user[0] = broker.key[0] = 0;
  prefs.getString("mqUser", broker.user, sizeof(broker.user));
  prefs.getString("mqKey", broker.key, sizeof(broker.key));
}

// What the phone page sent. If it fails, or the setup was closed meanwhile, mqttTask goes back to `broker`
void testBroker() {
  if (mqttClient.connected()) {
    mqttClient.publish(mqttAliveTopic, "offline", true);  // Leaving on purpose doesn't trigger the server's notice
    mqttClient.disconnect();
  }
  bool ok = mqttLogin(brokerTry);
  int why = mqttClient.state();
  if (ok && netOpen) {
    broker = brokerTry;
    mqttClient.setServer(broker.host, broker.port);
    saveBroker();
    netGo(NET_DONE);
  } else {
    if (ok) {
      mqttClient.publish(mqttAliveTopic, "offline", true);
      mqttClient.disconnect();
    }
    mqttConnected = false;
    netError = why == MQTT_CONNECT_BAD_CREDENTIALS || why == MQTT_CONNECT_UNAUTHORIZED ? NET_BAD_KEY
               : (why == MQTT_CONNECT_FAILED || why == MQTT_CONNECTION_TIMEOUT ? NET_NOT_FOUND : NET_OTHER);
    netGo(NET_FAILED);
  }
  memset(&brokerTry, 0, sizeof(brokerTry));
}

void publishMqttData() {
  if (!mqttClient.connected()) return;
  
  StaticJsonDocument<256> doc;
  if (tempSensorOk) doc["tmp"] = temp;
  else doc["tmp"] = nullptr;  // Home Assistant shows "unknown" instead of a stale value
  doc["w"] = weight;
  doc["t"] = timer;
  doc["ls"] = lastShotTime;
  doc["b"] = coffeeBtnState;
  doc["s"] = coffeeShotCounter;
  doc["rssi"] = wifiStrength;
  doc["d"] = dose;         // Target weight = dose * ratio, so remote graphs match the gauge zones
  doc["r"] = targetRatio;
  
  String payload;
  serializeJson(doc, payload);
  if (mqttClient.publish(mqttId "/state", payload.c_str())) mqttSentAt = millis();
}

const unsigned long mqttIdlePublishMs = 5000;   // Normal state publish period
const unsigned long mqttBrewPublishMs = 250;    // During a shot the weight moves fast (HX711 gives 10 SPS)
const unsigned long mqttAfterShotMs = 10000;    // Keep the fast rate while the last drops fall
const unsigned long mqttReconnectMs = 5000;     // Don't hammer the broker when it's down

void mqttTask(void * parameters) {
  loadBroker();
  // Wait for WiFi to connect first
  while (WiFi.status() != WL_CONNECTED) {
    vTaskDelay(1000 / portTICK_PERIOD_MS);
  }

  mqttClient.setBufferSize(768); // Larger buffer for discovery messages
  mqttClient.setSocketTimeout(5);

  unsigned long lastPublish = 0;
  unsigned long lastReconnectTry = 0;
  unsigned long brewEndedAt = 0;
  bool wasBrewing = false;
  bool publishedBrewing = false;

  for (;;) {
    unsigned long now = millis();
    bool brewing = coffeeBtnState;
    if (wasBrewing && !brewing) brewEndedAt = now;
    wasBrewing = brewing;
    bool fast = brewing || (brewEndedAt && now - brewEndedAt < mqttAfterShotMs);

    if (brokerTest) {
      testBroker();
      brokerTest = false;
      lastPublish = lastReconnectTry = 0;
      continue;
    }
    mqttConnected = mqttClient.connected();
    if (WiFi.status() == WL_CONNECTED) {
      if (!mqttConnected && (lastReconnectTry == 0 || now - lastReconnectTry >= mqttReconnectMs)) {
        mqttLogin(broker);
        lastReconnectTry = millis();
      }
      mqttClient.loop();
      // Publish on schedule, and right away when the pump starts or stops
      unsigned long period = fast ? mqttBrewPublishMs : mqttIdlePublishMs;
      if (mqttClient.connected() && (lastPublish == 0 || now - lastPublish >= period || brewing != publishedBrewing)) {
        publishMqttData();
        lastPublish = now;
        publishedBrewing = brewing;
      }
    }
    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

float targetWeight() {
  return dose * targetRatio;
}

void recordTemperature() {
  records[recordIndex] = temp;
  brewRecords[recordIndex] = coffeeBtnState;
  recordIndex = (recordIndex + 1) % maxRecords; // Circular buffer
}

// Once per second, after recordTemperature(). Preheat counts from the moment the cold
// boiler starts rising, not from the scale's boot.
void trackHeating() {
  if (!tempSensorOk) return;
  if (temp >= coldTemp) {
    boilerOff = false;
    return;
  }
  float before = records[(recordIndex - 11 + maxRecords) % maxRecords];  // 10 s ago
  if (before <= 0) return;  // Just booted
  boilerOff = temp - before < 0.5f;
  if (boilerOff) heatingSince = startupTime;
}

// Local date as 20261217, or 0 while the clock isn't set
uint32_t localDate(int daysAgo) {
  time_t now = clockNow();
  if (now == 0) return 0;
  struct tm day;
  localtime_r(&now, &day);
  day.tm_mday -= daysAgo;
  day.tm_hour = 12;
  mktime(&day);
  return (day.tm_year + 1900) * 10000 + (day.tm_mon + 1) * 100 + day.tm_mday;
}

// Once per second. Every degree climbed is heat the element put in; the falls are that
// same heat leaving, so only the climbs count
void trackEnergy() {
  static float level = 0;  // Temperature already accounted for
  uint32_t date = localDate(0);
  if (date > energy[0].date) {
    if (energy[0].date != 0) {  // New day
      memmove(&energy[1], &energy[0], sizeof(EnergyDay) * (energyDays - 1));
      energy[0] = {};
    }
    energy[0].date = date;
  }
  if (!tempSensorOk || temp <= 0) return;
  if (level == 0 || temp < level) {
    level = temp;
  } else if (temp > level + 0.5f) {  // Ignores sensor flicker
    energy[0].kwh += (temp - level) * boilerKjPerDegree / 3600;
    level = temp;
  }
  if (temp < hotTemp || coffeeBtnState) idleSeconds = 0;
  else if (++idleSeconds == idleReminderSeconds) playSound(SOUND_REMINDER);
  if (temp >= hotTemp) energy[0].hotSeconds++;
}

void toggleEnergyUnit() {
  energyUnit = (energyUnit + 1) % UNIT_COUNT;
  prefs.putInt("unit", energyUnit);
  playSound(SOUND_MENU);
}

void nextTariff() {
  tariff = (tariff + 1) % tariffCount;
  energyUnit = UNIT_PESOS;
  prefs.putInt("tariff", tariff);
  prefs.putBool("pesos", true);
  playSound(SOUND_MENU);
}

// From loop(): to flash every 10 minutes, only if something changed
void saveEnergy() {
  static unsigned long savedAt = 0;
  static uint32_t savedDate = 0, savedSeconds = 0;
  if (coffeeBtnState || millis() - savedAt < 600000) return;
  savedAt = millis();
  if (energy[0].date == savedDate && energy[0].hotSeconds == savedSeconds) return;
  savedDate = energy[0].date;
  savedSeconds = energy[0].hotSeconds;
  prefs.putBytes("energy", energy, sizeof(energy));
}

bool preheating() {
  return !boilerOff && startupTime - heatingSince < (unsigned long)preheatSeconds;
}

// Line fit over the last trendSamples, leaving out the newest `skip`:
// flow (g/s) and the weight that line gives for the last sample
void shotTrend(const float *weights, int samples, int skip, float &flow, float &grams) {
  int b = samples - 1 - skip;
  int a = max(0, b - trendSamples + 1);
  int n = b - a + 1;
  flow = 0;
  grams = samples > 0 ? weights[samples - 1] : 0;
  if (n < 3) return;
  float meanX = (a + b) / 2.0f, meanY = 0, num = 0, den = 0;
  for (int k = a; k <= b; k++) meanY += weights[k];
  meanY /= n;
  for (int k = a; k <= b; k++) {
    num += (k - meanX) * (weights[k] - meanY);
    den += (k - meanX) * (k - meanX);
  }
  float slope = num / den;
  grams = meanY + slope * (samples - 1 - meanX);
  flow = slope * 1000.0f / shotSampleMs;
}

// Once per shot: chimes when stopping now would leave the target weight in the cup
void checkStopAlert() {
  static int due = 0;  // In a row, so a single noisy sample doesn't chime
  if (currentShot.samples < 2) due = 0;
  if (stopAlert) return;
  float flow, grams, target = targetWeight();
  shotTrend(currentShot.weights, currentShot.samples, 0, flow, grams);
  bool early = flow > 0.3f && grams > target / 2 && grams + flow * (dripSeconds + reactionSeconds) >= target;
  due = early || weight > target - 1 ? due + 1 : 0;
  if (due < 3) return;
  stopAlertAt = millis();
  stopAlert = true;
  playSound(SOUND_STOP);
}

void learn(float &value, float seen, const char *key) {
  value += (seen - value) * learnRate;
  prefs.putFloat(key, value);
}

// The weight settled (or the cup is gone): learns from the shot and saves it
// reaction: seconds from the chime to the pump stopping, negative = no chime
void finishShot(float offWeight, float offFlow, float reaction) {
  if (currentShot.finalWeight > 0) {
    if (offFlow > 0.5f) {
      learn(dripSeconds, constrain((currentShot.finalWeight - offWeight) / offFlow, 0.0f, 4.0f), "drip");
    }
  } else {
    currentShot.finalWeight = max(0.0f, offWeight);
  }
  if (reaction >= 0 && reaction <= maxReactionSeconds) learn(reactionSeconds, reaction, "react");

  if (!coffeeBtnState) {
    playSound(shotResultSound(currentShot.finalWeight - currentShot.dose * currentShot.ratio,
                              currentShot.samples * shotSampleMs / 1000.0f - optimalShotSeconds, shotTimeTolerance));
  }

  previousShot = lastShot;
  lastShot = currentShot;
  currentShotSaved = true;
  appendHistory(lastShot.weights, lastShot.temps, lastShot.samples, lastShot.dose, lastShot.ratio,
                lastShot.startedAt, lastShot.finalWeight);
}

// Follows the weight after the pump stops. Returns true when there is nothing left to wait for
bool settleShot(float offWeight) {
  static float window[settleSamples];
  static int count = 0;
  unsigned long elapsed = millis() - shotEndMillis;
  if (elapsed < pumpKnockMs) {
    count = 0;
    return false;
  }
  if (weight < offWeight - 3) return true;  // Cup removed
  if (elapsed >= pumpKnockMs + count * shotSampleMs) {
    window[count++ % settleSamples] = weight;
    if (count >= settleSamples) {
      float lo = window[0], hi = window[0], sum = 0;
      for (float w : window) {
        lo = min(lo, w);
        hi = max(hi, w);
        sum += w;
      }
      float mean = sum / settleSamples, drip = mean - offWeight;
      if (hi - lo <= settleRange && drip > -1 && drip < maxDripGrams) currentShot.finalWeight = mean;
    }
  }
  return elapsed >= settleMs;
}

// Runs in weightTask: one sample every shotSampleMs while brewing, filling any gap
void recordShot() {
  static bool recording = false, settling = false;
  static unsigned long shotStart = 0;
  static float offWeight = 0, offFlow = 0, reaction = -1;
  if (!coffeeBtnState) {
    if (recording) {
      recording = false;
      shotEndMillis = millis();
      reaction = stopAlert ? (shotEndMillis - stopAlertAt) / 1000.0f : -1;
      stopAlert = false;
      settling = currentShot.samples * shotSampleMs >= minSavedShotSeconds * 1000;
      shotTrend(currentShot.weights, currentShot.samples, 3, offFlow, offWeight);
    }
    if (settling && settleShot(offWeight)) {
      settling = false;
      finishShot(offWeight, offFlow, reaction);
    }
    return;
  }
  if (!recording) {
    if (settling) {  // Next shot started before the weight settled
      settling = false;
      finishShot(offWeight, offFlow, reaction);
    }
    recording = true;
    stopAlert = false;
    currentShot.finalWeight = 0;
    shotStart = millis();
    currentShot.samples = 0;
    currentShot.dose = dose;
    currentShot.ratio = targetRatio;
    currentShot.startedAt = clockNow();
    currentShotSaved = false;
  }
  int index = (millis() - shotStart) / shotSampleMs;
  while (currentShot.samples <= index && currentShot.samples < maxShotSamples) {
    currentShot.weights[currentShot.samples] = weight;
    currentShot.temps[currentShot.samples] = temp;
    currentShot.samples++;
    checkStopAlert();
  }
}

// Brewing, or the shot just ended and its graph is still held on screen
bool showingShotGraph() {
  return coffeeBtnState || (currentShot.samples > 0 && millis() - shotEndMillis < shotHoldMs);
}

// Axes grow when the shot runs longer or heavier than the defaults
// Axes fit both the shot and the grey comparison shot
void getShotAxes(const float *weights, int samples, const float *prevWeights, int prevSamples,
                 float target, float &maxSeconds, float &maxGrams) {
  maxSeconds = max(shotGraphSeconds, max(samples, prevSamples) * shotSampleMs / 1000.0f);
  maxGrams = max(shotGraphGrams, target * 1.4f);
  for (int i = 0; i < samples; i++) maxGrams = max(maxGrams, weights[i] * 1.1f);
  for (int i = 0; i < prevSamples; i++) maxGrams = max(maxGrams, prevWeights[i] * 1.1f);
}

// Flow (g/s) at sample i, over the last flowWindowSamples
float shotFlowAt(const float *weights, int i) {
  int j = max(0, i - flowWindowSamples);
  if (i <= j) return 0;
  return max(0.0f, (weights[i] - weights[j]) * 1000.0f / ((i - j) * shotSampleMs));
}

// Seconds until the first drops reached the cup, or -1 if not detected
float shotPreinfusionSeconds(const float *weights, int samples) {
  for (int i = 0; i + 1 < samples; i++) {
    if (weights[i] - weights[0] >= firstDropGrams && weights[i + 1] - weights[0] >= firstDropGrams) {
      return i * shotSampleMs / 1000.0f;
    }
  }
  return -1;
}

// Smoothed flow (g/s) at sample i for the graph: least-squares slope of the weight over
// +/- flowSmoothSamples around it (fewer at the ends), so scale noise doesn't make it jagged
float shotSmoothFlowAt(const float *weights, int samples, int i) {
  int a = max(0, i - flowSmoothSamples);
  int b = min(samples - 1, i + flowSmoothSamples);
  int n = b - a + 1;
  if (n < 3) return 0;
  float meanX = (a + b) / 2.0f;
  float meanY = 0;
  for (int k = a; k <= b; k++) meanY += weights[k];
  meanY /= n;
  float num = 0, den = 0;
  for (int k = a; k <= b; k++) {
    num += (k - meanX) * (weights[k] - meanY);
    den += (k - meanX) * (k - meanX);
  }
  return max(0.0f, num / den * 1000.0f / shotSampleMs);
}

// "24/09/26 08:15" in local time, or "sin fecha" when the clock wasn't set yet
String shotDate(uint32_t startedAt) {
  if (startedAt == 0) return "sin fecha";
  time_t t = startedAt;
  struct tm local;
  localtime_r(&t, &local);
  char text[16];
  strftime(text, sizeof(text), "%d/%m/%y %H:%M", &local);
  return text;
}

void handleLedStatus() {
  if(
    (coffeeBtnState && (stopAlert || weight > targetWeight() - 1) && weight < targetWeight() + 4) ||
    (!coffeeBtnState && temp > steamTemp)
  ) {
    digitalWrite(PIN_LED, HIGH);
  } else {
    digitalWrite(PIN_LED, LOW);
  }
}

void incrementCoffeeShotCounter() {
  coffeeShotCounter++;
  energy[0].shots++;
  energy[0].coffee += lroundf(dose * 10);
  
  // Save the updated counter value to EEPROM with checksum validation
  EEPROM.put(EEPROM_ADDRESS, coffeeShotCounter);
  unsigned long checksum = coffeeShotCounter * 12345 + 67890;
  EEPROM.put(EEPROM_CHECKSUM_ADDRESS, checksum);
  EEPROM.commit(); // Ensure the value is written to EEPROM
  
  Serial.print("Coffee Shot Counter Updated: ");
  Serial.println(coffeeShotCounter);

  if (coffeeShotCounter - backflushDoneAt == backflushEvery ||
      coffeeShotCounter - descaleDoneAt == descaleEvery) {
    playSound(SOUND_REMINDER);
  }
}

bool backflushDue() {
  return coffeeShotCounter - backflushDoneAt >= backflushEvery;
}

bool descaleDue() {
  return coffeeShotCounter - descaleDoneAt >= descaleEvery;
}

// BOOT long press: marks the due maintenance as done (descale first)
void maintenanceDone(bool descale) {
  (descale ? descaleDoneAt : backflushDoneAt) = coffeeShotCounter;
  prefs.putInt(descale ? "dsAt" : "bfAt", coffeeShotCounter);
}

void acknowledgeMaintenance() {
  if (descaleDue()) {
    maintenanceDone(true);
    showToast("Descalcificado listo");
  } else if (backflushDue()) {
    maintenanceDone(false);
    showToast("Backflush listo");
  } else {
    return;
  }
  playSound(SOUND_CONFIRM);
}

// BOOT double click: the weight on the scale (ground coffee, tared container) becomes the dose
void setDoseFromScale() {
  if (!scaleConnected || weight < minDose || weight > maxDose) {
    showToast("Para la dosis, pesa de 5 a 40 g");
    return;
  }
  dose = weight;
  prefs.putFloat("dose", dose);
  char text[32];
  snprintf(text, sizeof(text), "Dosis: %.1f g", dose);
  showToast(text);
  playSound(SOUND_CONFIRM);
}

void nextSoundMode() {
  soundMode = (soundMode + 1) % SOUND_MODE_COUNT;
  prefs.putInt("sound", soundMode);
  wakeScreen();
  if (scene != 3 || menuItem != MENU_SOUND) showToast(soundModeNames[soundMode]);  // The menu already shows it
  playSound(soundMode == SOUND_MODE_MAX ? SOUND_SHOT_PERFECT : SOUND_CONFIRM);  // A taste of the new mode
}

// ============================================================================
// CALIBRATION
// ============================================================================
void startCalibration() {
  if (coffeeBtnState) return;
  if (!scaleConnected) {
    showToast("Conecta la báscula para calibrar");
    return;
  }
  calStep = CAL_EMPTY;
  playSound(SOUND_MENU);
}

void stepCalWeight(int by) {
  int i = 0;
  while (i < calWeightCount && calWeights[i] != calWeight) i++;
  calWeight = calWeights[(i + by + calWeightCount) % calWeightCount];
  calPicked = true;
  playSound(SOUND_MENU);
}

void nextCalWeight() {
  stepCalWeight(1);
}

// BOOT while calibrating. The measuring itself runs in weightTask
void calNext() {
  if (calStep == CAL_EMPTY) {
    calPicked = false;
    tareFunction();
    calStep = CAL_WEIGHT;
  } else if (calStep == CAL_WEIGHT) {
    if (tare || tareRequested) return;
    if (weight < calWeight * 0.5f || weight > calWeight * 2) {
      char text[40];
      snprintf(text, sizeof(text), "Pon la pesa de %d g", calWeight);
      showToast(text);
      return;
    }
    calStep = CAL_MEASURING;
    playSound(SOUND_MENU);
  } else if (calStep == CAL_DONE) {
    calStep = CAL_OFF;
    playSound(SOUND_MENU);
  }
}

// Until the tare button picks one, suggests the reference closest to what is on the scale
void updateCalibration() {
  if (scene != 3) menuLevel = MENU_LIST;
  if (calStep == CAL_OFF) return;
  if (coffeeBtnState || scene != 3) {
    calStep = CAL_OFF;
    return;
  }
  if (calStep != CAL_WEIGHT || calPicked || tare || tareRequested || weight < calWeights[0] * 0.7f) return;
  for (int grams : calWeights) {
    if (fabsf(logf(weight / grams)) < fabsf(logf(weight / calWeight))) calWeight = grams;
  }
}

// factor: raw counts per gram, 0 = the scale didn't answer. spread: how much it moved, in grams
void finishCalibration(float factor, float spread) {
  if (calStep != CAL_MEASURING) return;  // Cancelled meanwhile
  float change = factor / scaleSetup;
  const char *problem = factor == 0 ? "La báscula no responde"
                        : change < 0.5f || change > 2 ? "Ese peso no coincide"
                        : spread > max(0.5f, calWeight * 0.005f) ? "Se movió, intenta otra vez" : NULL;
  if (problem) {
    showToast(problem);
    playSound(SOUND_SHOT_UNDER);
    calStep = CAL_WEIGHT;
    return;
  }
  calShown = calWeight * factor / scaleFactor;
  scaleFactor = factor;
  prefs.putFloat("scale", scaleFactor);
  calStep = CAL_DONE;
  playSound(SOUND_CONFIRM);
}

// ============================================================================
// SCREENSAVER
// ============================================================================
// Any button wakes the screen. true = it was asleep, so that press does nothing else
bool wakeScreen() {
  bool asleep = saver;
  saver = false;
  activeAt = millis();
  return asleep;
}

// Something on the scale, a shot, the warm-up and steam also wake it
void trackActivity() {
  static float resting = 0;  // Follows slow drift, so only a real change counts
  static bool connected = false;
  bool moved = fabsf(weight - resting) > 3 || connected != scaleConnected;
  resting = moved ? weight : resting + (weight - resting) * 0.01f;
  connected = scaleConnected;
  if (moved || coffeeBtnState || tare || tareRequested || preheating() || (tempSensorOk && temp > steamTemp) ||
      netOpen || zenithPairing() || idleSeconds == idleReminderSeconds) {
    wakeScreen();
  } else if (!saver && saverMinutes && millis() - activeAt > saverMinutes * 60000UL) {
    saver = true;
    calStep = CAL_OFF;
  }
}

uint8_t screenBrightness() {
  return !saver ? 0xD0 : (boilerOff ? 0x30 : 0x70);
}

// ============================================================================
// MENU (scene 3)
// ============================================================================
// The nth active figure, going around
int figureAt(unsigned long n) {
  int count = 0;
  for (int i = 0; i < figureCount; i++) count += figures >> i & 1;
  n %= max(1, count);
  for (int i = 0; i < figureCount; i++) {
    if ((figures >> i & 1) && n-- == 0) return i;
  }
  return 0;
}

// An active figure, never the same twice in a row unless it is the only one. roll: 0-1
int pickFigure(int last, float roll) {
  int options[figureCount], count = 0;
  for (int i = 0; i < figureCount; i++) {
    if ((figures >> i & 1) && i != last) options[count++] = i;
  }
  return count ? options[min(count - 1, (int)(roll * count))] : last;
}

void toggleFigure(int figure) {
  int changed = figures ^ 1 << figure;
  if (!changed) {
    showToast("Deja al menos una figura");
    return;
  }
  figures = changed;
  prefs.putInt("figuresOff", ~figures & ((1 << figureCount) - 1));  // New figures start active
  playSound(figures >> figure & 1 ? SOUND_CONFIRM : SOUND_SCALE_DISCONNECTED);
}

void nextSaverOption() {
  int i = 0;
  while (i < saverOptionCount && saverOptions[i] != saverMinutes) i++;
  saverMinutes = saverOptions[(i + 1) % saverOptionCount];
  prefs.putInt("saver", saverMinutes);
  playSound(SOUND_MENU);
}

// by: 1 = next, -1 = previous. Each option has its own note
void menuStep(int by) {
  if (menuLevel == MENU_CONFIRM) {
    menuLevel = MENU_LIST;
    playSound(SOUND_MENU);
    return;
  }
  int &at = menuLevel == MENU_PICK_FIGURES ? menuFigure : (menuLevel == MENU_PICK_GAME ? menuGame : menuItem);
  int count = menuLevel == MENU_PICK_FIGURES ? (int)figureCount : (menuLevel == MENU_PICK_GAME ? (int)gameCount : (int)MENU_COUNT);
  at = (at + by + count) % count;
  playSound(SOUND_MENU, soundScale[at % (soundScaleSize - 1)] * 1000UL / E7);
}

void menuPress() {
  menuPressedAt = millis();
  if (menuLevel == MENU_PICK_FIGURES) {
    toggleFigure(menuFigure);
    return;
  }
  if (menuLevel == MENU_PICK_GAME) {
    gameOpen(menuGame);
    return;
  }
  if (menuLevel == MENU_CONFIRM) {
    maintenanceDone(menuItem == MENU_DESCALE);
    menuLevel = MENU_LIST;
    playSound(SOUND_CONFIRM);
    return;
  }
  switch (menuItem) {
    case MENU_RATIO: nextRatio(); break;
    case MENU_DOSE: setDoseFromScale(); break;
    case MENU_SOUND: nextSoundMode(); break;
    case MENU_SAVER: nextSaverOption(); break;
    case MENU_TARIFF: nextTariff(); break;
    case MENU_CALIBRATE: startCalibration(); break;
    case MENU_WIFI: openNetSetup(GOAL_WIFI); break;
    case MENU_MQTT: openNetSetup(GOAL_MQTT); break;
    case MENU_ZENITH: pairZenith(); break;
    case MENU_SYSTEM: doomTap(1); break;
    case MENU_GAMES:
      menuLevel = MENU_PICK_GAME;
      playSound(SOUND_MENU);
      break;
    case MENU_FIGURES:
    case MENU_BACKFLUSH:
    case MENU_DESCALE:
      menuLevel = menuItem == MENU_FIGURES ? MENU_PICK_FIGURES : MENU_CONFIRM;
      playSound(SOUND_MENU);
      break;
  }
}

// ============================================================================
// WIFI SETUP (scene 3)
// ============================================================================
void netGo(int step) {
  if (netStep == step) return;
  netStep = step;
  netStepAt = millis();
  if (step == NET_DONE) playSound(SOUND_CONFIRM);
  else if (step == NET_FAILED) playSound(SOUND_SCALE_DISCONNECTED);
  else if (step == NET_PHONE || step == NET_TRYING) playSound(SOUND_MENU);
}

// Zenith: any display without a scale links to this one during zenithPairMs
bool zenithPairing() {
  return zenithPairAt && millis() - zenithPairAt < zenithPairMs;
}

bool zenithConnected() {
  return zenithHeardAt && millis() - zenithHeardAt < 10000;
}

void pairZenith() {
  zenithPairAt = zenithPairing() ? 0 : max(1UL, (unsigned long)millis());
  zenithNew = false;
  playSound(SOUND_MENU);
}

void updateZenith() {
  if (!zenithNew) return;
  zenithNew = false;
  if (!zenithPairing()) return;
  zenithPairAt = 0;
  playSound(SOUND_CONFIRM);
}

void openNetSetup(int goal) {
  if (coffeeBtnState) return;
  netGoal = goal;
  netStep = NET_OPENING;
  netError = NET_NO_ERROR;
  netStepAt = millis();
  netOpen = true;
  playSound(SOUND_MENU);
}

void updateNetSetup() {
  if (!netOpen) return;
  unsigned long limit = netStep == NET_DONE ? netDoneMs : netIdleMs;
  if (coffeeBtnState || scene != 3 || millis() - netStepAt > limit) netOpen = false;
}

// BOOT or the scale's tare button
void netNext() {
  if (netStep != NET_DONE) return;
  netOpen = false;
  playSound(SOUND_MENU);
}

// ============================================================================
// BUTTONS
// ============================================================================
void bootClick() {
  if (wakeScreen()) return;
  if (calStep) calNext();
  else if (netOpen) netNext();
  else if (scene == 3) menuPress();
  else tareFunction();
}

void bootDoubleClick() {
  if (wakeScreen() || calStep || netOpen) return;
  if (scene == 5) nextTariff();
  else if (scene == 3) menuStep(-1);
  else setDoseFromScale();
}

void bootLongPress() {
  if (wakeScreen() || calStep || netOpen) return;
  acknowledgeMaintenance();
}

void menuClick() {
  if (wakeScreen()) return;
  if (scene == 3 && (calStep || menuLevel || netOpen)) {  // Back to the list
    calStep = CAL_OFF;
    netOpen = false;
    menuLevel = MENU_LIST;
    playSound(SOUND_MENU);
    return;
  }
  int i = 0;
  while (i < sceneCount && sceneOrder[i] != scene) i++;
  scene = sceneOrder[(i + 1) % sceneCount];
  if (scene == 4) {  // The history always opens on the newest shot
    historyView = 0;
    historyClickAt = 0;
    historyAnimAt = millis();
  }
  playSound(SOUND_CHANNEL, channelPitch());
}

void menuLongPress() {
  if (wakeScreen()) return;
  scene = 2;
  playSound(SOUND_MENU_LONG);
}

// Scale's tare button: what it does depends on the screen
void tareClick() {
  if (wakeScreen()) return;
  if (calStep == CAL_WEIGHT) nextCalWeight();
  else if (calStep) calNext();
  else if (netOpen) netNext();
  else if (scene == 4) browseHistory(true);
  else if (scene == 3) menuStep(1);
  else if (scene == 5) toggleEnergyUnit();
  else tareFunction();
}

// Touch - and +: the previous or next of whatever is on screen
void touchStep(int by, bool repeated) {
  if (calStep) {
    if (calStep == CAL_WEIGHT) stepCalWeight(by);
    return;
  }
  if (netOpen) return;
  if (scene == 3) {
    menuStep(by);
    return;
  }
  if (repeated) return;  // Holding only runs through lists
  if (scene == 4) showHistoryShot(historyView - by);  // + = newer
  else if (scene == 5 && by > 0) toggleEnergyUnit();
  else if (scene == 5) nextTariff();
  else if (scene == 2 && !coffeeBtnState) {  // A shot keeps the target it started with
    stepRatio(by);
    char text[32];
    snprintf(text, sizeof(text), "Ratio 1:%.1f, %.1f g", targetRatio, targetWeight());
    showToast(text);
  }
}

// Only the keys that do something on this screen stay lit
bool touchUseful(int key) {
  if (saver) return false;
  if (doomState != DOOM_OFF || gameOn >= 0) return true;
  const bool step = key == TOUCH_MINUS || key == TOUCH_PLUS;
  if (calStep) return step ? calStep == CAL_WEIGHT : key == TOUCH_MODE || calStep != CAL_MEASURING;
  if (netOpen) return key == TOUCH_MODE || (key == TOUCH_TARE && netStep == NET_DONE);
  if (!step) return true;
  if (scene == 4) return historyCount() > 1;
  return scene == 3 || scene == 5 || (scene == 2 && !coffeeBtnState);
}

// What each touch key does. In order: press, then repeats and long press, or click
void touchEvent(int key, int what) {
  if (what == TOUCH_PRESS) touchIgnore[key] = wakeScreen();
  if (touchIgnore[key]) return;
  wakeScreen();  // Holding counts as using it
  if (key == TOUCH_MINUS || key == TOUCH_PLUS) {
    if (what == TOUCH_PRESS || what == TOUCH_REPEAT) touchStep(key == TOUCH_PLUS ? 1 : -1, what == TOUCH_REPEAT);
  } else if (key == TOUCH_MODE) {
    if (what == TOUCH_CLICK) menuClick();
    else if (what == TOUCH_LONG) menuLongPress();
  } else {  // Tare: also says yes in the menu, like BOOT
    if (what == TOUCH_CLICK) bootClick();
    else if (what == TOUCH_LONG && scene == 3) bootClick();
    else if (what == TOUCH_LONG) setDoseFromScale();
  }
}

// Both buttons held ~150 ms toggle mute. Their click/long-press actions stay disabled
// until both have been released for 1 s (OneButton fires clicks after release).
void handleButtonCombo() {
  static unsigned long bothSince = 0;
  bool b1 = digitalRead(btn1Pin) == LOW;
  bool b2 = digitalRead(btn2Pin) == LOW;
  if (b1 && b2) {
    if (bothSince == 0) bothSince = millis();
    if (!comboActive && millis() - bothSince > 150) {
      comboActive = true;
      nextSoundMode();
    }
  } else {
    bothSince = 0;
  }
  if (comboActive) {
    if (b1 || b2) comboReleasedAt = millis();
    else if (millis() - comboReleasedAt > 1000) comboActive = false;
  }
}

void showToast(const char *text) {
  strncpy(toastText, text, sizeof(toastText) - 1);
  toastUntil = millis() + 2000;
}

// Unix time, or 0 while NTP hasn't set the clock
uint32_t clockNow() {
  time_t now = time(nullptr);
  return now > 1700000000 ? now : 0;
}

int historyCount() {
  return min((uint32_t)historySeq, (uint32_t)historySize);
}

// Runs in weightTask when a shot ends (and at boot for the NVS migration)
bool appendHistory(const float *weights, const float *temps, int samples, float shotDose, float shotRatio,
                   uint32_t startedAt, float finalWeight) {
  if (!historyOk) return false;
  static uint8_t slot[historySlotSize];
  uint32_t seq = historySeq + 1;
  ShotHeader header = {historyMagic, seq, startedAt, shotDose, (uint16_t)samples,
                       (uint16_t)lroundf(shotRatio * 100)};
  memcpy(slot, &header, sizeof(header));
  int16_t *w = (int16_t *)(slot + sizeof(header));
  int16_t *t = w + samples;
  for (int i = 0; i < samples; i++) {
    w[i] = constrain(weights[i] * 10, -32768.0f, 32767.0f);
    t[i] = constrain(temps[i] * 10, -32768.0f, 32767.0f);
  }
  memcpy(slot + historyFinalOffset, &finalWeight, sizeof(finalWeight));
  fs::File f = FFat.open(historyPath, FFat.exists(historyPath) ? "r+" : "w");
  if (!f) return false;
  // Whole aligned sector: a single flash write, no read-modify-write
  bool ok = f.seek(((seq - 1) % historySize) * historySlotSize) &&
            f.write(slot, historySlotSize) == historySlotSize;
  f.close();
  if (ok) historySeq = seq;
  return ok;
}

// back = 0 is the newest saved shot. Returns its samples, 0 if missing or unreadable.
int readHistory(int back, float *weights, float *temps, float &shotDose, float &shotRatio, uint32_t &startedAt,
                float &finalWeight) {
  if (!historyOk || back >= historyCount()) return 0;
  static int16_t data[maxShotSamples * 2];
  uint32_t seq = historySeq - back;
  fs::File f = FFat.open(historyPath, "r");
  if (!f) return 0;
  ShotHeader header;
  bool ok = f.seek(((seq - 1) % historySize) * historySlotSize) &&
            f.read((uint8_t *)&header, sizeof(header)) == sizeof(header) &&
            header.magic == historyMagic && header.seq == seq && header.samples <= maxShotSamples &&
            f.read((uint8_t *)data, header.samples * 4) == header.samples * 4u &&
            f.seek(((seq - 1) % historySize) * historySlotSize + historyFinalOffset) &&
            f.read((uint8_t *)&finalWeight, sizeof(finalWeight)) == sizeof(finalWeight);
  f.close();
  if (!ok) return 0;
  for (int i = 0; i < header.samples; i++) {
    weights[i] = data[i] / 10.0f;
    temps[i] = data[header.samples + i] / 10.0f;
  }
  shotDose = header.dose;
  shotRatio = header.ratio100 ? header.ratio100 / 100.0f : 2.0f;  // Older records: the fixed 1:2
  startedAt = header.startedAt;
  return header.samples;
}

// Mounts the FAT partition (formatted on first use), finds the newest shot
// and loads the two newest into lastShot / previousShot
void initHistory() {
  historyOk = FFat.begin(true);
  if (!historyOk) {
    Serial.println("FAT partition not mounted: no shot history");
    return;
  }
  fs::File f = FFat.open(historyPath, "r");
  if (f) {
    ShotHeader header;
    for (int slot = 0; slot < historySize; slot++) {
      if (!f.seek(slot * historySlotSize) || f.read((uint8_t *)&header, sizeof(header)) != sizeof(header)) break;
      if (header.magic == historyMagic && header.seq > historySeq) historySeq = header.seq;
    }
    f.close();
  }

  // One-time move of the two shots older firmware kept in NVS (oldest first, no date)
  if (prefs.isKey("newest")) {
    if (historySeq == 0) {
      bool newestIs0 = prefs.getUChar("newest", 0) == 0;
      const char *keys[] = {newestIs0 ? "shot1" : "shot0", newestIs0 ? "shot0" : "shot1"};
      for (const char *key : keys) {
        int n = readShotBlob(key, lastShot.weights, lastShot.temps, lastShot.dose);
        if (n > 0) appendHistory(lastShot.weights, lastShot.temps, n, lastShot.dose, 0, 0, 0);  // No ratio, date or final weight
      }
    }
    if (historySeq > 0) {
      prefs.remove("shot0");
      prefs.remove("shot1");
      prefs.remove("newest");
    }
  }

  lastShot.samples = readHistory(0, lastShot.weights, lastShot.temps, lastShot.dose, lastShot.ratio,
                                 lastShot.startedAt, lastShot.finalWeight);
  previousShot.samples = readHistory(1, previousShot.weights, previousShot.temps, previousShot.dose,
                                     previousShot.ratio, previousShot.startedAt, previousShot.finalWeight);
  Serial.printf("Shot history: %d shots\n", historyCount());
}

// Scene 4: the scale's tare button browses the history. One click = older shot,
// two clicks = newer; a single click waits doubleClickMs for a possible second one.
void browseHistory(bool pressed) {
  static uint32_t seenSeq = 0;
  if (historySeq != seenSeq) {  // A new shot was saved: show it
    seenSeq = historySeq;
    historyView = 0;
    historyAnimAt = millis();
  }
  if (pressed) {
    if (historyClickAt) {
      historyClickAt = 0;
      showHistoryShot(historyView - 1);
    } else {
      historyClickAt = millis();
    }
  } else if (historyClickAt && millis() - historyClickAt > doubleClickMs) {
    historyClickAt = 0;
    showHistoryShot(historyView + 1);
  }
}

// Wraps around both ends; older shots are read from flash (the newest are in RAM)
void showHistoryShot(int index) {
  int count = historyCount();
  if (count < 2) return;
  historyView = (index + count) % count;
  if (historyView > 0) {
    viewShot.samples = readHistory(historyView, viewShot.weights, viewShot.temps, viewShot.dose,
                                   viewShot.ratio, viewShot.startedAt, viewShot.finalWeight);
    viewCompare.samples = readHistory(historyView + 1, viewCompare.weights, viewCompare.temps,
                                      viewCompare.dose, viewCompare.ratio, viewCompare.startedAt,
                                      viewCompare.finalWeight);
  }
  historyAnimAt = millis();
  playSound(SOUND_MENU);
}

// Shots saved by older firmware in NVS: [uint16 samples][2 unused][float dose][int16 weights...][int16 temps...]
int readShotBlob(const char *key, float *weights, float *temps, float &shotDose) {
  static uint8_t blob[8 + maxShotSamples * 4];
  size_t len = prefs.getBytesLength(key);
  if (len < 8 || len > sizeof(blob)) return 0;
  prefs.getBytes(key, blob, len);
  uint16_t n;
  memcpy(&n, blob, 2);
  if (n > maxShotSamples || len != 8 + n * 4u) return 0;
  memcpy(&shotDose, blob + 4, 4);
  int16_t *w = (int16_t *)(blob + 8);
  int16_t *t = w + n;
  for (int i = 0; i < n; i++) {
    weights[i] = w[i] / 10.0f;
    temps[i] = t[i] / 10.0f;
  }
  return n;
}

void loadSettings() {
  prefs.begin("ramsden", false);  // Its first name. Changing it would erase the calibration
  dose = prefs.getFloat("dose", defaultDose);
  targetRatio = prefs.getFloat("ratio", defaultRatio);
  soundMode = constrain(prefs.getInt("sound", prefs.getBool("muted", false) ? SOUND_MODE_OFF : SOUND_MODE_MAX), 0, SOUND_MODE_COUNT - 1);  // "muted": older versions
  scaleFactor = prefs.getFloat("scale", scaleSetup);
  saverMinutes = prefs.getInt("saver", saverMinutes);
  int savedFigures = ~prefs.getInt("figuresOff", 0) & ((1 << figureCount) - 1);
  if (savedFigures) figures = savedFigures;
  dripSeconds = prefs.getFloat("drip", defaultDripSeconds);
  reactionSeconds = prefs.getFloat("react", defaultReactionSeconds);
  energyUnit = prefs.getInt("unit", prefs.getBool("pesos", true) ? UNIT_PESOS : UNIT_KWH);  // "pesos": older versions
  tariff = constrain(prefs.getInt("tariff", tariff), 0, tariffCount - 1);
  if (prefs.getBytesLength("energy") == sizeof(energy)) prefs.getBytes("energy", energy, sizeof(energy));
  // First boot: maintenance intervals start from the current shot count
  if (!prefs.isKey("bfAt")) prefs.putInt("bfAt", coffeeShotCounter);
  if (!prefs.isKey("dsAt")) prefs.putInt("dsAt", coffeeShotCounter);
  backflushDoneAt = prefs.getInt("bfAt", coffeeShotCounter);
  descaleDoneAt = prefs.getInt("dsAt", coffeeShotCounter);
  for (int i = 0; i < gameCount; i++) gameRecords[i] = prefs.getInt((String("game") + String(i)).c_str(), -1);
}

void checkAndIncrementCoffeeShotCounter() {
  if (timer > 15 && !counterIncremented) {
    incrementCoffeeShotCounter();
    counterIncremented = true; // Set the flag to prevent multiple increments
  }
}

void resetCounterFlag() {
  if (timer == 0) {
    counterIncremented = false;
  }
}

void resetCoffeeShotCounter() {
  coffeeShotCounter = 0;
  EEPROM.put(EEPROM_ADDRESS, coffeeShotCounter);
  unsigned long checksum = coffeeShotCounter * 12345 + 67890;
  EEPROM.put(EEPROM_CHECKSUM_ADDRESS, checksum);
  EEPROM.commit();
  Serial.println("Coffee Shot Counter Reset to 0");
}

// Finds the cup resting on the scale and tares it after autoTareMs (main screen only)
void updateCupDetection() {
  int found = -1;
  float grams = weight * scaleFactor / scaleSetup;  // The ranges were measured with scaleSetup
  if (scene == 2 && !coffeeBtnState && scaleConnected && !tare && !tareRequested) {
    for (int i = 0; i < cupCount && found < 0; i++) {
      if (grams >= cups[i].minWeight && grams <= cups[i].maxWeight) found = i;
    }
  }
  if (found != autoTareCup) {
    autoTareCup = found;  // Restart progress when the cup changes or is removed
    autoTareSince = millis();
  }
  autoTare = found < 0 ? 0 : min(100UL, (millis() - autoTareSince) * 100 / autoTareMs);
  if (autoTare >= 100) {
    digitalWrite(PIN_LED, HIGH);
    autoTareCup = -1;
    autoTare = 0;
    tareFunction(true);
  }
}

// ============================================================================
// SCREEN
// ============================================================================
#include "ui.h"
const char doomWadPath[] = "/ffat/doom1.wad";
#include "doom_game.h"
#include "doom_task.h"
#include "touch_screen.h"

void loop() {
  ArduinoOTA.handle();
  const bool playing = doomState != DOOM_OFF || gameOn >= 0;
  if (!playing) {  // Playing, the buttons are the controls (readGamePad)
    handleButtonCombo();
    btn1.tick();
    btn2.tick();
  }
  TouchNote note;
  while (touchQueue && xQueueReceive(touchQueue, &note, 0)) {
    if (doomState == DOOM_OFF && gameOn < 0) touchEvent(note.key, note.what);
  }
  for (int i = 0; i < TOUCH_COUNT; i++) touchWanted[i] = touchUseful(i) ? touchGlow : 0;
  bool tarePressed = tareBtnPressed;
  if (tarePressed) {
    tareBtnPressed = false;
    if (!playing) tareClick();
  } else if (scene == 4) {
    browseHistory(false);
  }
  trackActivity();
  updateCalibration();
  updateNetSetup();
  updateZenith();

  resetCounterFlag();
  // Grey curve behind the live shot: the last saved one, or the one before it
  // once the shot on screen has itself been saved
  const ShotData &compareShot = currentShotSaved ? previousShot : lastShot;
  // Check and increment the coffee shot counter
  checkAndIncrementCoffeeShotCounter();

  updateCupDetection();
  handleLedStatus();
  saveEnergy();
  handleEspNow();
  if (doomState != DOOM_OFF) {
    if (doomUpdate()) lcd_PushColors(0, 0, 536, 240, (uint16_t *)sprite.getPointer());
    else delay(1);
    return;
  }
  if (gameOn >= 0) {
    if (gameUpdate()) lcd_PushColors(0, 0, 536, 240, (uint16_t *)sprite.getPointer());
    else delay(1);
    return;
  }
  uiRender(compareShot);
  shotSounds(coffeeBtnState, uiArt.part * targetWeight(), targetWeight(), uiArt.ahead, uiArt.eclipse,
             stopAlert ? millis() - stopAlertAt + 1 : 0, millis());
  static uint8_t brightness = 0;
  if (brightness != screenBrightness()) {
    brightness = screenBrightness();
    lcd_brightness(brightness);
  }
  lcd_PushColors(0, 0, 536, 240, (uint16_t *)sprite.getPointer());
}
