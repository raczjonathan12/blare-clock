#include "buttons.h"

static const uint8_t PINS[BTN_COUNT] = {PIN_SW1, PIN_SW2, PIN_SW3, PIN_SW4};
static const uint32_t DEBOUNCE_MS = 25;

struct BtnState {
  bool pressed;       // debounced state
  bool lastRaw;
  uint32_t rawSince;  // when lastRaw last changed
  uint32_t pressedAt;
  bool longDone;      // long / repeat already fired for this press
  uint32_t lastRepeat;
};

static BtnState st[BTN_COUNT];

static const uint8_t QSIZE = 8;
static BtnEvent queue[QSIZE];
static uint8_t qHead = 0, qTail = 0;

static void push(uint8_t b, BtnEventType t) {
  uint8_t next = (qHead + 1) % QSIZE;
  if (next == qTail) return;  // full, drop
  queue[qHead] = {b, t};
  qHead = next;
}

static bool repeats(uint8_t b) { return b == BTN_UP || b == BTN_DOWN; }

void buttonsBegin() {
  for (uint8_t b = 0; b < BTN_COUNT; b++) {
    pinMode(PINS[b], INPUT_PULLUP);
    st[b] = {false, false, 0, 0, false, 0};
  }
}

void buttonsUpdate() {
  uint32_t now = millis();
  for (uint8_t b = 0; b < BTN_COUNT; b++) {
    BtnState &s = st[b];
    bool raw = digitalRead(PINS[b]) == LOW;
    if (raw != s.lastRaw) {
      s.lastRaw = raw;
      s.rawSince = now;
    }
    if (raw != s.pressed && now - s.rawSince >= DEBOUNCE_MS) {
      s.pressed = raw;
      if (raw) {
        s.pressedAt = now;
        s.longDone = false;
      } else if (!s.longDone) {
        push(b, BTN_SHORT);
      }
    }
    if (!s.pressed) continue;

    if (!s.longDone && now - s.pressedAt >= LONG_PRESS_MS) {
      s.longDone = true;
      s.lastRepeat = now;
      push(b, repeats(b) ? BTN_REPEAT : BTN_LONG);
    } else if (s.longDone && repeats(b) && now - s.lastRepeat >= REPEAT_MS) {
      s.lastRepeat = now;
      push(b, BTN_REPEAT);
    }
  }
}

bool buttonsNext(BtnEvent &ev) {
  if (qHead == qTail) return false;
  ev = queue[qTail];
  qTail = (qTail + 1) % QSIZE;
  return true;
}
