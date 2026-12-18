// Four capacitive buttons: copper tape behind the front panel, one wire each (pcb_tht, J5).
// Turned on with `#define touchButtons true` in env.h. Everything here but the pins is plain C++,
// so `just test-tactil` checks it on the PC with made-up readings.
#pragma once
#include <math.h>
#include <stdint.h>

#ifndef touchButtons
#define touchButtons false      // false = the old tare button, from GPIO 14 to GND
#endif
#ifndef touchThreshold
#define touchThreshold 1.0f     // % a reading must rise to count as a finger. Lower = more sensitive
#endif
#ifndef touchGlow
#define touchGlow 40            // Light around each button that does something now, 0-255. 0 = only when touched
#endif

enum TouchKey { TOUCH_MINUS, TOUCH_MODE, TOUCH_PLUS, TOUCH_TARE, TOUCH_COUNT };
enum TouchWhat {
  TOUCH_PRESS,    // Finger down
  TOUCH_REPEAT,   // Still down: again and again, to run through a list
  TOUCH_LONG,     // Still down after touchLongMs, once
  TOUCH_CLICK     // Released before touchLongMs
};
struct TouchNote { uint8_t key, what; };

const int touchPins[TOUCH_COUNT] = {11, 12, 13, 14};
const char *const touchNames[TOUCH_COUNT] = {"-", "modo", "+", "tara"};
const int touchLights[TOUCH_COUNT] = {42, 41, 40, 39};  // One LED under each key
const int touchLightChannel = 2;           // PWM channels 2-5: 0 and 1 share their timer with the buzzer
const int touchLightHz = 20000;            // Far above what the eye, and a slow touch reading, can follow
const int touchSampleMs = 10;
const unsigned long touchLongMs = 600, touchRepeatMs = 180;
const unsigned long touchStuckMs = 20000;  // Nobody holds one this long: water, or something left on top
const unsigned long touchCrowdMs = 2000;   // Three or more at once: a hand, a cloth, the charger plugged in

bool touchKeys = touchButtons;             // A variable so the simulator can show both
bool touchIgnore[TOUCH_COUNT] = {};        // This touch already did its job (woke the screen, closed a game)

volatile uint8_t touchWanted[TOUCH_COUNT] = {};  // Light each key should rest at, from loop()

// One step of a light towards its level: up at once, so the touch feels answered, and down softly
inline int touchFade(int now, int wanted) {
  return now < wanted ? (wanted - now > 60 ? now + 60 : wanted) : now - (now - wanted + 7) / 8;
}

// The ESP32-S3 reading goes UP with a finger. What it reads at rest depends on the wire, the
// panel and the humidity, so each key follows its own rest level and only a change counts
struct TouchPads {
  float level[TOUCH_COUNT] = {}, rest[TOUCH_COUNT] = {};
  volatile bool down[TOUCH_COUNT] = {};
  uint8_t steady[TOUCH_COUNT] = {};
  bool told[TOUCH_COUNT] = {};             // Its long press was already sent
  unsigned long downAt[TOUCH_COUNT] = {}, repeatAt[TOUCH_COUNT] = {}, crowdAt = 0;
  int samples = 0;

  float rise(int i) const { return rest[i] > 0 ? (level[i] / rest[i] - 1) * 100 : 0; }  // %

  // Call every touchSampleMs. event(key, what)
  template <class Event>
  void update(const uint32_t *raw, unsigned long now, Event event, float threshold = touchThreshold) {
    const int learning = 30, stable = 3;
    for (int i = 0; i < TOUCH_COUNT; i++) {
      if (raw[i]) level[i] += (raw[i] - level[i]) * (level[i] ? 0.5f : 1);  // 0 = not measured yet
    }
    if (samples < learning) {
      samples++;
      for (int i = 0; i < TOUCH_COUNT; i++) rest[i] += (level[i] - rest[i]) * (samples < 10 ? 1 : 0.2f);
      return;
    }
    float most = 0;
    int over = 0;
    for (int i = 0; i < TOUCH_COUNT; i++) most = fmaxf(most, rise(i));
    // A finger also lifts its neighbours a little, so only those close to the strongest count
    const float least = fmaxf(threshold, most * 0.6f);
    for (int i = 0; i < TOUCH_COUNT; i++) over += rise(i) >= least;
    if (over < 3) crowdAt = now;
    const bool settled = now - crowdAt > touchCrowdMs;  // All of them stayed up: that is the new rest

    for (int i = 0; i < TOUCH_COUNT; i++) {
      float up = rise(i);
      if (settled || (down[i] && now - downAt[i] > touchStuckMs)) {
        rest[i] = level[i];
        down[i] = false;
        steady[i] = 0;
        continue;
      }
      bool finger = down[i] ? up > threshold * 0.6f : over < 3 && up >= least;
      if (finger == down[i]) steady[i] = 0;
      else if (++steady[i] >= stable) {
        steady[i] = 0;
        if (finger) {
          downAt[i] = now;
          repeatAt[i] = now + touchLongMs - touchRepeatMs;
          told[i] = false;
          event(i, TOUCH_PRESS);
        } else if (!told[i]) {
          event(i, TOUCH_CLICK);
        }
        down[i] = finger;  // After the event: whoever sees it up finds its events already sent
      }
      if (down[i]) {
        if (!told[i] && now - downAt[i] >= touchLongMs) {
          told[i] = true;
          event(i, TOUCH_LONG);
        }
        if ((long)(now - repeatAt[i]) >= (long)touchRepeatMs) {
          repeatAt[i] = now;
          event(i, TOUCH_REPEAT);
        }
      } else if (up < threshold) {  // Slow drift; quick when it drops (it learned with a finger on)
        rest[i] += (level[i] - rest[i]) * (up < -threshold * 0.5f ? 0.1f : 0.003f);
      }
    }
  }
};
