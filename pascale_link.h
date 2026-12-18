// ============================================================================
// PASCALE LINK - ESP-NOW packet from paSCALE Nadir (the scale) to paSCALE Zenith (the display)
// Both programs use this file. Broadcast on the router's WiFi channel: LinkPacket 10 per second and
// LinkBeacon once per second. Zenith only listens to the scale it was linked to, by its address.
// ============================================================================
#pragma once
#include <stdint.h>

#define RLINK_MAGIC   0x4C435352UL  // "RSCL"
#define RLINK_VERSION 2

#define RLINK_FLAG_BREWING  0x01    // Coffee button on (shot running)
#define RLINK_FLAG_TARE     0x02    // Tare in progress
#define RLINK_FLAG_NO_SCALE 0x04    // HX711 not connected
#define RLINK_FLAG_TEMP_ERR 0x08    // Temperature sensor not answering
#define RLINK_FLAG_STOP     0x10    // Time to stop the pump

typedef struct __attribute__((packed)) {
  uint32_t magic;
  uint8_t  version;
  uint8_t  flags;
  float    weight;      // g
  float    target;      // Target weight = dose * ratio (g)
  float    dose;        // Ground coffee (g)
  uint32_t shotMs;      // Running shot duration (ms), 0 when not brewing
  uint32_t lastShotMs;  // Last shot duration (ms), 0 after a tare
  float    temp;        // °C
  // Temperature graph settings from env.h (°C); named apart from its macros
  int16_t  graphTMin, graphTMax;    // Graph Y axis
  int16_t  optTMin, optTMax;        // Brew range
  int16_t  steamT;
  uint8_t  gridStep;                // Grid step
} LinkPacket;

// Scale -> display. The channel is here because at close range a radio also hears the channels next to its own
#define RLINK_BEACON_MAGIC 0x42435352UL  // "RSCB"
#define RLINK_BEACON_PAIR  0x01          // Menu > zenith > link: an unlinked display may take this scale
typedef struct __attribute__((packed)) {
  uint32_t magic;
  uint8_t  version;
  uint8_t  flags;
  uint8_t  channel;
} LinkBeacon;

// Display -> scale, right after each beacon
#define RLINK_HELLO_MAGIC 0x48435352UL  // "RSCH"
#define RLINK_HELLO_NEW   0x01          // Just linked
typedef struct __attribute__((packed)) {
  uint32_t magic;
  uint8_t  version;
  uint8_t  flags;
  uint8_t  scale[6];  // Address of the scale it is linked to
} LinkHello;
