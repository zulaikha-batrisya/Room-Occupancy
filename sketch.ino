#define PIR_PIN   27
#define LED_GREEN 26
#define LED_RED   25

enum {AWAY=0, AVAILABLE=1};

struct Msg {
  uint8_t state; //Away or available 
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
  bool lastMotion = false;

  for (;;) {
    bool motion = digitalRead(PIR_PIN);

    digitalWrite(LED_GREEN, motion);
    digitalWrite(LED_RED, !motion);

    if (motion != lastMotion) {
      Msg m = { motion ? AVAILABLE : AWAY, millis() };
      sendLatest(m);
      lastMotion = motion;
    }

    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(100));
  }
}

void commTask(void *pvParameters) {
  Msg m;
  for (;;) {
    if (xQueueReceive(q, &m, portMAX_DELAY) == pdTRUE) {   // tunggu sampai ada mesej
      Serial.printf("{\"state\":\"%s\",\"uptime_s\":%lu}\n",
                    m.state == AVAILABLE ? "AVAILABLE" : "AWAY",
                    m.ts / 1000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIR_PIN, INPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_RED, OUTPUT);

  q=xQueueCreate (5, sizeof(Msg));
  xTaskCreate(sensorTask, "sensor", 4096, NULL, 2, NULL);
  xTaskCreate(commTask, "comm", 4096, NULL, 1 , NULL);
}

void loop() {
  vTaskDelete(NULL);
}
