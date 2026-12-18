// Touch on the screen itself: paSCALE Horizon has no buttons, so a finger does everything.
// ScreenFinger turns "touching at x, y" into gestures and is plain C++: the simulator feeds it
// the mouse, the scale will feed it the touch chip. screenGesture() says what each gesture does.
// Included after ui.h and the games, because the touch areas are the places where things are drawn.
#pragma once
#include <stdlib.h>

enum Gesture {
  GESTURE_PRESS,   // Finger down. Always the first of a touch
  GESTURE_TAP,     // Lifted without moving, before fingerLongMs
  GESTURE_LONG,    // Still down, without moving, after fingerLongMs. Once
  GESTURE_LEFT,    // Slid sideways. Once per touch
  GESTURE_RIGHT,
  GESTURE_UP,      // Slid up or down: again every fingerStepPx, to run through a list
  GESTURE_DOWN,
  GESTURE_RELEASE  // Finger up. Always the last of a touch
};

const int fingerSlopPx = 14;    // Less than this is a finger that shakes, not one that slides
const int fingerSwipePx = 56;   // Sideways travel that counts as a swipe
const int fingerStepPx = 26;    // Up or down: one step of a list
const unsigned long fingerLongMs = 600;

struct ScreenFinger {
  bool down = false, sliding = false, sideways = false, done = false;
  int startX = 0, startY = 0, stepY = 0;
  unsigned long downAt = 0;

  // Call on every reading, and at least every 50 ms while touching. event(gesture, x, y): where the touch began
  template <class Event>
  void feed(bool touching, int x, int y, unsigned long now, Event event) {
    if (touching && !down) {
      down = true;
      sliding = sideways = done = false;
      startX = x;
      startY = stepY = y;
      downAt = now;
      event(GESTURE_PRESS, x, y);
      return;
    }
    if (!touching) {
      if (down && !sliding && !done) event(GESTURE_TAP, startX, startY);
      if (down) event(GESTURE_RELEASE, startX, startY);
      down = false;
      return;
    }
    int dx = x - startX, dy = y - startY;
    if (!sliding && !done && (abs(dx) > fingerSlopPx || abs(dy) > fingerSlopPx)) {
      sliding = true;
      sideways = abs(dx) > abs(dy);
    }
    if (!sliding) {
      if (!done && now - downAt >= fingerLongMs) {
        done = true;
        event(GESTURE_LONG, startX, startY);
      }
    } else if (sideways) {
      if (!done && abs(dx) >= fingerSwipePx) {
        done = true;
        event(dx < 0 ? GESTURE_LEFT : GESTURE_RIGHT, startX, startY);
      }
    } else {
      while (abs(y - stepY) >= fingerStepPx) {
        stepY += y < stepY ? -fingerStepPx : fingerStepPx;
        event(y < startY ? GESTURE_UP : GESTURE_DOWN, startX, startY);
      }
    }
  }
};

#ifdef PASCALE_HORIZON
// ============================================================================
// WHAT EACH GESTURE DOES
//   slide sideways   next or previous screen; inside the menu, calibrating or setting up wifi: go back
//   slide up or down the next or previous of what is on screen: ratio, menu option, saved shot, unit
//   touch            the thing touched: the weight tares, the boiler opens its graph, an option is picked
//   touch and hold   on the weight: what is on the scale becomes the dose. On other screens: back to the main one
// ============================================================================
static void screenOpen(int view) {
  scene = view;
  if (scene == 4) {  // The history always opens on the newest shot
    historyView = 0;
    historyClickAt = 0;
    historyAnimAt = millis();
  }
  playSound(SOUND_CHANNEL, channelPitch());
}

// Like the mode key, forwards or backwards
static void screenTurn(int by) {
  int i = 0;
  while (i < sceneCount && sceneOrder[i] != scene) i++;
  screenOpen(sceneOrder[(i + by + sceneCount) % sceneCount]);
}

// Playing, the screen is the three buttons of the other models: which one is under the finger
static int screenButton(int x, int y) {
  if (doomState != DOOM_OFF) {  // Beside the picture: turn. On it: the top half opens doors, the bottom half shoots
    if (x < doomLeft) return HIT_BOOT;
    if (x >= doomLeft + DOOM_W) return HIT_MENU;
    return y < HEIGHT / 2 ? HIT_BOOT | HIT_MENU : HIT_TARE;
  }
  if (gameOn == GAME_RUSH && gameStage == GAME_PLAY) {  // The bar touched gets the next coffee
    for (int i = 1; i < rushLanes; i++) if (abs(y + 16 - rushY(i)) < abs(y + 16 - rushY(rush.lane))) rush.lane = i;
    if (abs(y + 16 - rushY(0)) < abs(y + 16 - rushY(rush.lane))) rush.lane = 0;
    return HIT_TARE;
  }
  return x < WIDTH / 3 ? HIT_BOOT : (x < WIDTH * 2 / 3 ? HIT_TARE : HIT_MENU);  // Left, middle and right
}

void screenGesture(int gesture, int x, int y) {
  static bool ignore = false;  // This touch woke the screen up: it does nothing else
  const bool playing = doomState != DOOM_OFF || gameOn >= 0;
  if (gesture == GESTURE_RELEASE) {
    gameFinger = 0;
    return;
  }
  if (gesture == GESTURE_PRESS) {
    ignore = wakeScreen();
    if (ignore) return;
    uiTouched(x, y);
    if (playing) gameHit |= gameFinger = screenButton(x, y);
    return;
  }
  if (ignore) return;
  wakeScreen();
  const bool sideways = gesture == GESTURE_LEFT || gesture == GESTURE_RIGHT;
  const bool step = gesture == GESTURE_UP || gesture == GESTURE_DOWN;
  const int by = gesture == GESTURE_LEFT || gesture == GESTURE_UP ? 1 : -1;

  if (playing) {  // The finger is already a button (screenButton). Sliding sideways leaves, like everywhere else
    if (sideways) gameFingerLeave = true;
    return;
  }
  const bool inside = calStep || netOpen || (scene == 3 && menuLevel);  // Somewhere to go back from
  if (sideways) {
    if (inside) menuClick();
    else screenTurn(by);
    return;
  }
  if (step) {
    touchStep(by, false);
    return;
  }
  if (gesture == GESTURE_LONG) {
    if (scene == 2 && x < panelStart) setDoseFromScale();
    else if (scene != 2 && !inside) menuLongPress();
    return;
  }

  // A touch
  if (calStep == CAL_WEIGHT && x >= calWeightsX - 14 && y < calWeightsY + 40) {  // One of the known weights
    int i = constrain((x - calWeightsX + 14) / calWeightsStep, 0, calWeightCount - 1);
    if (calWeights[i] != calWeight) stepCalWeight(i - (int)(std::find(calWeights, calWeights + calWeightCount, calWeight) - calWeights));
  } else if (calStep || netOpen) {
    bootClick();
  } else if (scene == 3) {
    // On the list: the option touched comes to the middle. Anywhere else, or on the one in the middle: pick it
    int away = x < menuInfoX - 14 ? lroundf(asinf(constrain((y - menuDrumY) / (float)menuDrumR, -1.0f, 1.0f)) / menuDrumAngle) : 0;
    if (away) menuStep(away);
    else menuPress();
  } else if (scene == 4) {
    showHistoryShot(historyView + (x < WIDTH / 2 ? 1 : -1));  // Left half: older
  } else if (scene == 5) {
    if (x < panelEnd) toggleEnergyUnit();
    else nextTariff();
  } else if (scene == 1) {
    screenOpen(2);
  } else if (showingShotGraph()) {
    // During a shot nothing changes with a touch
  } else if (x < panelStart) {
    if (x > wellX && y > wellY + wellGoal - 16) touchStep(1, false);  // The target: next ratio
    else tareFunction();
  } else {
    screenOpen(x < panelEnd && y > panelBigY + 24 ? 4 : 1);  // Last shot: history. The boiler: its graph
  }
}

static ScreenFinger screenFinger;
static bool screenFingerDown = false;
static int screenFingerX = 0, screenFingerY = 0;

// A new reading from the touch chip, or from the simulator
void screenTouch(bool touching, int x, int y) {
  screenFingerDown = touching;
  screenFingerX = x;
  screenFingerY = y;
  screenFinger.feed(touching, x, y, millis(), screenGesture);
}

// Every loop: a finger that stays still sends no new readings, and holding is a gesture too
void screenTouchTick() {
  if (screenFingerDown) screenFinger.feed(true, screenFingerX, screenFingerY, millis(), screenGesture);
}
#endif
