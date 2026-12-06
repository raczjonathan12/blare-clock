#include "buzzer.h"

// One step of a beep pattern. freq 0 = silence.
struct Step {
  uint16_t freq;
  uint16_t ms;
};

// Each stage loops for STAGE_MS, then the alarm moves to the next, more urgent stage.
static const Step STAGE0[] = {{2000, 100}, {0, 1900}};                                            // single beep every 2 s
static const Step STAGE1[] = {{2400, 100}, {0, 150}, {2400, 100}, {0, 1650}};                     // double beep
static const Step STAGE2[] = {{2800, 100}, {0, 100}, {2800, 100}, {0, 100}, {2800, 100}, {0, 700}};  // triple beep
static const Step STAGE3[] = {{3200, 80}, {0, 80}};                                               // fast continuous

struct Stage {
  const Step *steps;
  uint8_t count;
};

static const Stage STAGES[] = {
  {STAGE0, sizeof(STAGE0) / sizeof(Step)},
  {STAGE1, sizeof(STAGE1) / sizeof(Step)},
  {STAGE2, sizeof(STAGE2) / sizeof(Step)},
  {STAGE3, sizeof(STAGE3) / sizeof(Step)},
};
static const uint8_t STAGE_COUNT = sizeof(STAGES) / sizeof(STAGES[0]);
static const uint32_t STAGE_MS = 30000;

static bool ringing = false;
static uint32_t ringStart = 0, stepStart = 0;
static uint8_t stage = 0, stepIdx = 0;

static void playStep() {
  const Step &s = STAGES[stage].steps[stepIdx];
  if (s.freq) tone(PIN_BUZZER, s.freq);
  else noTone(PIN_BUZZER);
  stepStart = millis();
}

void buzzerBegin() {
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
}

void buzzerAlarmStart() {
  ringing = true;
  ringStart = millis();
  stage = 0;
  stepIdx = 0;
  playStep();
}

void buzzerAlarmStop() {
  ringing = false;
  noTone(PIN_BUZZER);
}

void buzzerUpdate() {
  if (!ringing) return;
  uint32_t now = millis();
  const Stage &stg = STAGES[stage];
  if (now - stepStart < stg.steps[stepIdx].ms) return;

  stepIdx++;
  if (stepIdx >= stg.count) {  // pattern finished: maybe move to a more urgent stage
    stepIdx = 0;
    uint32_t want = (now - ringStart) / STAGE_MS;
    stage = want >= STAGE_COUNT ? STAGE_COUNT - 1 : want;
  }
  playStep();
}

void buzzerBeep(uint16_t freq, uint16_t ms) {
  if (!ringing) tone(PIN_BUZZER, freq, ms);
}
