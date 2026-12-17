#define PIR_PIN 27
#define LED_GREEN 26
#define LED_RED 25
#define BTN_PIN 14

enum { MODE_AUTO = 0, MODE_MAN_AVAIL = 1, MODE_MAN_AWAY = 2 };
enum { AWAY = 0, AVAILABLE = 1 };

QueueHandle_t q;

// Sensor Task
void sensorTask(void *pvParameters) {

    uint8_t mode = MODE_AUTO;

    bool lastMotion = false;

    // Button debounce
    bool lastButtonReading = HIGH;
    bool stableButtonState = HIGH;

    unsigned long lastDebounceTime = 0;
    const unsigned long debounceDelay = 50;

    Serial.println("Sensor task started.");
    Serial.println("Mode: AUTO");

    // Read initial PIR status
    lastMotion = (digitalRead(PIR_PIN) == HIGH);

    // Apply initial status
    digitalWrite(LED_GREEN, lastMotion);
    digitalWrite(LED_RED, !lastMotion);

    // Send initial status to communication task
    xQueueOverwrite(q, &lastMotion);

    Serial.println(lastMotion ? "AVAILABLE" : "AWAY");

    for (;;) {

        // Read button
        bool buttonReading = digitalRead(BTN_PIN);

        if (buttonReading != lastButtonReading) {
            lastDebounceTime = millis();
        }

        if ((millis() - lastDebounceTime) > debounceDelay) {

            if (buttonReading != stableButtonState) {

                stableButtonState = buttonReading;

                // Button pressed
                if (stableButtonState == LOW) {

                    if (mode == MODE_AUTO) {

                        // AUTO -> MANUAL AVAILABLE
                        mode = MODE_MAN_AVAIL;
                        lastMotion = true;

                        Serial.println("Mode: MANUAL");
                        Serial.println("Status: AVAILABLE");

                    } 
                    else if (mode == MODE_MAN_AVAIL) {

                        // MANUAL AVAILABLE -> MANUAL AWAY
                        mode = MODE_MAN_AWAY;
                        lastMotion = false;

                        Serial.println("Mode: MANUAL");
                        Serial.println("Status: AWAY");

                    } 
                    else {

                        // MANUAL AWAY -> AUTO
                        mode = MODE_AUTO;
                        lastMotion = (digitalRead(PIR_PIN) == HIGH);

                        Serial.println("Mode: AUTO");

                        Serial.println(
                            lastMotion ? "Status: AVAILABLE"
                                       : "Status: AWAY"
                        );
                    }

                    // Update LEDs
                    digitalWrite(LED_GREEN, lastMotion);
                    digitalWrite(LED_RED, !lastMotion);

                    // Send updated status
                    xQueueOverwrite(q, &lastMotion);
                }
            }
        }

        lastButtonReading = buttonReading;

        // Automatic sensor control
        if (mode == MODE_AUTO) {

            bool motion = (digitalRead(PIR_PIN) == HIGH);

            if (motion != lastMotion) {

                lastMotion = motion;

                digitalWrite(LED_GREEN, motion);
                digitalWrite(LED_RED, !motion);

                Serial.println(
                    motion ? "Sensor status: AVAILABLE"
                           : "Sensor status: AWAY"
                );

                // Send updated status
                xQueueOverwrite(q, &motion);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}


// Communication Task
void commTask(void *pvParameters) {

    bool motionStatus = false;

    Serial.println("Communication task started.");

    for (;;) {

        if (xQueueReceive(q, &motionStatus, pdMS_TO_TICKS(100)) == pdTRUE) {

            Serial.println(
                motionStatus ? "AVAILABLE" : "AWAY"
            );
        }
    }
}


// Setup
void setup() {

    Serial.begin(115200);

    pinMode(PIR_PIN, INPUT);
    pinMode(LED_GREEN, OUTPUT);
    pinMode(LED_RED, OUTPUT);
    pinMode(BTN_PIN, INPUT_PULLUP);

    q = xQueueCreate(1, sizeof(bool));

    if (q == NULL) {
        Serial.println("Queue creation failed!");
        return;
    }

    xTaskCreate(sensorTask, "sensor", 4096, NULL, 2, NULL);

    xTaskCreate(commTask, "comm", 4096, NULL, 1, NULL);
}

void loop() {
    vTaskDelete(NULL);
}
