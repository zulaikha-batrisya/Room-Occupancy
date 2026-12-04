#define PIR_PIN   27
#define LED_GREEN 26
#define LED_RED   25
#define BTN_PIN   14

enum { MODE_AUTO = 0, MODE_MAN_AVAIL = 1, MODE_MAN_AWAY = 2};

const uint32_t AWAY_TIMEOUT_MS = 30000;
const uint32_t WINDOW_MS       = 60000;

enum {AWAY=0, AVAILABLE=1};

struct Msg {
  uint8_t state; //Away or available 
  uint8_t mode;
  uint16_t motionPerMin;
  uint32_t ts;   // time in ms
};

QueueHandle_t q;

void sendLatest(const Msg &m) {
  if (xQueueSend(q, &m, 0) != pdTRUE) {   // penuh?
    Msg old;
    xQueueReceive(q, &old, 0);            // buang yang paling lama
    xQueueSend(q, &m, 0);                 // letak yang baru
  }
}

void sensorTask(void *pvParameters) {
  TickType_t lastWake = xTaskGetTickCount();
  bool prev = false, haveMotion = false;
  uint32_t lastMotionTime = 0, windowStart = millis();
  uint16_t events = 0;
  uint8_t mode = MODE_AUTO;                // baru
  bool btnPrev = HIGH;                     // baru
  uint8_t lastState = 255, lastMode = 255; // lastMode baru

  for (;;) {
    // 1. Baca PIR
    bool now = digitalRead(PIR_PIN);
    if (now && !prev) events++;
    if (now) { lastMotionTime = millis(); haveMotion = true; }
    prev = now;

    // 2. Baca button (baru)
    bool btn = digitalRead(BTN_PIN);
    if (btnPrev == HIGH && btn == LOW) mode = (mode + 1) % 3;
    btnPrev = btn;

    // 3. Tentukan status ikut mod (baru)
    uint8_t state;
    if (mode == MODE_MAN_AVAIL)      state = AVAILABLE;
    else if (mode == MODE_MAN_AWAY)  state = AWAY;
    else state = (haveMotion && millis() - lastMotionTime < AWAY_TIMEOUT_MS)
                 ? AVAILABLE : AWAY;

    digitalWrite(LED_GREEN, state == AVAILABLE);
    digitalWrite(LED_RED,   state == AWAY);

    // 4. Hantar bila status ATAU mod berubah, atau setiap 1 minit
    bool windowDone = millis() - windowStart >= WINDOW_MS;
    if (state != lastState || mode != lastMode || windowDone) {
      Msg m = { state, mode, events, millis() };
      sendLatest(m);
      lastState = state;
      lastMode = mode;
      if (windowDone) { events = 0; windowStart = millis(); }
    }
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(100));
  }
}

void commTask(void *pvParameters) {
  Msg m;
  for (;;) {
    if (xQueueReceive(q, &m, portMAX_DELAY) == pdTRUE) {
      const char* modeStr = (m.mode == MODE_AUTO) ? "AUTO"
                          : (m.mode == MODE_MAN_AVAIL) ? "MANUAL_AVAILABLE"
                          : "MANUAL_AWAY";
      Serial.printf("{\"state\":\"%s\",\"mode\":\"%s\",\"motionPerMin\":%u,\"uptime_s\":%lu}\n",
                    m.state == AVAILABLE ? "AVAILABLE" : "AWAY",
                    modeStr, m.motionPerMin, m.ts / 1000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIR_PIN, INPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(BTN_PIN, INPUT_PULLUP);

  q=xQueueCreate (5, sizeof(Msg));
  xTaskCreate(sensorTask, "sensor", 4096, NULL, 2, NULL);
  xTaskCreate(commTask, "comm", 4096, NULL, 1 , NULL);
}

void loop() {
  vTaskDelete(NULL);
}
