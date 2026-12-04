#include <Arduino.h>

#define PIR_PIN   27
#define LED_GREEN 26
#define LED_RED   25

void sensorTask(void *pvParameters) {
    TickType_t lastWake = xTaskGetTickCount();
    bool lastMotion = false;

    for (;;) {
        bool motion = digitalRead(PIR_PIN);

        digitalWrite(LED_GREEN, motion);
        digitalWrite(LED_RED, !motion);

        if (motion != lastMotion) {
            Serial.println(motion ? "AVAILABLE" : "AWAY");
            lastMotion = motion;
        }

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(100));
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(PIR_PIN, INPUT);
    pinMode(LED_GREEN, OUTPUT);
    pinMode(LED_RED, OUTPUT);

    xTaskCreate(sensorTask, "sensor", 4096, NULL, 2, NULL);
}

void loop() {
    vTaskDelete(NULL);
}