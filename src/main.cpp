
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <time.h>

#include "ca_cert.h"
#include "secrets.h"

// ---------------- PIN CONFIGURATION ----------------

#define PIR_PIN       27
#define LED_GREEN     26
#define LED_RED       25
#define BUTTON_PIN    14

// ---------------- MQTT CONFIGURATION ----------------

const char* mqttTopic = "room/occupancy/status";

WiFiClientSecure secureClient;
PubSubClient mqtt(secureClient);

// ---------------- FREERTOS QUEUE ----------------

// Queue stores the latest PIR motion status.
// true = AVAILABLE, false = AWAY.

QueueHandle_t occupancyQueue;

// ---------------- WIFI CONNECTION ----------------

void connectWiFi() {
    Serial.println("Connecting to WiFi...");

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    while (WiFi.status() != WL_CONNECTED) {
        vTaskDelay(pdMS_TO_TICKS(500));
        Serial.print(".");
    }

    Serial.println("\nWiFi connected!");
    Serial.println(WiFi.localIP());
}

// ---------------- TIME SYNCHRONISATION ----------------

void syncTime() {
    Serial.println("Synchronising time...");

    configTime(0, 0, "pool.ntp.org", "time.google.com");

    time_t now = time(nullptr);
    int attempts = 0;

    while (now < 1700000000 && attempts < 60) {
        vTaskDelay(pdMS_TO_TICKS(500));
        now = time(nullptr);
        attempts++;
    }

    if (now < 1700000000) {
        Serial.println("Time synchronisation failed.");
    } else {
        Serial.println("Time synchronised!");
    }
}

// ---------------- MQTT CONNECTION ----------------

void connectMQTT() {
    while (!mqtt.connected()) {
        Serial.println("Connecting to EMQX...");

        if (mqtt.connect(
            "room-occupancy-esp32",
            MQTT_USERNAME,
            MQTT_PASSWORD
        )) {
            Serial.println("Connected to EMQX!");
        } else {
            Serial.print("MQTT connection failed. State: ");
            Serial.println(mqtt.state());

            vTaskDelay(pdMS_TO_TICKS(3000));
        }
    }
}

// ---------------- SENSOR TASK ----------------


void sensorTask(void *pvParameters) {

    // Operating modes
    enum ControlMode {
        AUTO_MODE,
        MANUAL_AVAILABLE,
        MANUAL_AWAY
    };

    ControlMode currentMode = AUTO_MODE;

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
    xQueueOverwrite(occupancyQueue, &lastMotion);

    Serial.println(lastMotion ? "AVAILABLE" : "AWAY");

    for (;;) {

        // Read button
        bool buttonReading = digitalRead(BUTTON_PIN);

        if (buttonReading != lastButtonReading) {
            lastDebounceTime = millis();
        }

        if ((millis() - lastDebounceTime) > debounceDelay) {

            if (buttonReading != stableButtonState) {

                stableButtonState = buttonReading;

                // Button pressed
                if (stableButtonState == LOW) {

                    if (currentMode == AUTO_MODE) {

                        // First press: AUTO -> MANUAL AVAILABLE
                        currentMode = MANUAL_AVAILABLE;
                        lastMotion = true;

                        Serial.println("Mode: MANUAL");
                        Serial.println("Status: AVAILABLE");

                    } else if (currentMode == MANUAL_AVAILABLE) {

                        // Second press: MANUAL AVAILABLE -> AWAY
                        currentMode = MANUAL_AWAY;
                        lastMotion = false;

                        Serial.println("Mode: MANUAL");
                        Serial.println("Status: AWAY");

                    } else {

                        // Third press: MANUAL AWAY -> AUTO
                        currentMode = AUTO_MODE;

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

                    // Send updated status to MQTT task
                    xQueueOverwrite(occupancyQueue, &lastMotion);
                }
            }
        }

        lastButtonReading = buttonReading;

        // Automatic sensor control
        if (currentMode == AUTO_MODE) {

            bool motion = (digitalRead(PIR_PIN) == HIGH);

            if (motion != lastMotion) {

                lastMotion = motion;

                digitalWrite(LED_GREEN, motion);
                digitalWrite(LED_RED, !motion);

                Serial.println(
                    motion ? "Sensor status: AVAILABLE"
                           : "Sensor status: AWAY"
                );

                // Send updated status to communication task
                xQueueOverwrite(occupancyQueue, &motion);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}


// ---------------- COMMUNICATION TASK ----------------

void communicationTask(void *pvParameters) {

    bool motionStatus = false;
    bool hasReceivedStatus = false;
    bool messageNeedsPublishing = false;

    Serial.println("Communication task started.");

    for (;;) {

        // Reconnect WiFi if necessary
        if (WiFi.status() != WL_CONNECTED) {
            connectWiFi();
            syncTime();
        }

        // Reconnect MQTT if necessary
        if (!mqtt.connected()) {
            connectMQTT();

            // Publish latest known status after reconnection
            if (hasReceivedStatus) {
                messageNeedsPublishing = true;
            }
        }

        // Maintain MQTT connection
        mqtt.loop();

        // Receive latest sensor status from FreeRTOS queue
        if (xQueueReceive(
            occupancyQueue,
            &motionStatus,
            pdMS_TO_TICKS(100)
        ) == pdTRUE) {

            hasReceivedStatus = true;
            messageNeedsPublishing = true;
        }

        // Publish only when the status changes or reconnects
        if (mqtt.connected() &&
            hasReceivedStatus &&
            messageNeedsPublishing) {

            const char* occupancyStatus =
                motionStatus ? "AVAILABLE" : "AWAY";

            if (mqtt.publish(mqttTopic, occupancyStatus)) {

                Serial.print("Published occupancy status: ");
                Serial.println(occupancyStatus);

                messageNeedsPublishing = false;

            } else {
                Serial.println("Message publishing failed.");
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// ---------------- SETUP ----------------

void setup() {

    Serial.begin(115200);

    // Configure pins
    pinMode(PIR_PIN, INPUT);
    pinMode(LED_GREEN, OUTPUT);
    pinMode(LED_RED, OUTPUT);
    pinMode(BUTTON_PIN, INPUT_PULLUP);

    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_RED, LOW);

    // Create queue before starting tasks
    occupancyQueue = xQueueCreate(1, sizeof(bool));

    if (occupancyQueue == NULL) {
        Serial.println("Failed to create occupancy queue!");
        return;
    }

    Serial.println("Occupancy queue created!");

    // Connect to WiFi
    connectWiFi();

    // Synchronise time before TLS connection
    syncTime();

    // Configure TLS certificate
    secureClient.setCACert(root_ca);

    // Configure MQTT broker
    mqtt.setServer(MQTT_BROKER, MQTT_PORT);
    mqtt.setKeepAlive(60);

    // Create sensor task
    BaseType_t sensorCreated = xTaskCreate(
        sensorTask,
        "Sensor Task",
        4096,
        NULL,
        2,
        NULL
    );

    // Create communication task
    BaseType_t communicationCreated = xTaskCreate(
        communicationTask,
        "MQTT Communication",
        8192,
        NULL,
        1,
        NULL
    );

    if (sensorCreated == pdPASS) {
        Serial.println("Sensor task created!");
    } else {
        Serial.println("Failed to create sensor task!");
    }

    if (communicationCreated == pdPASS) {
        Serial.println("Communication task created!");
    } else {
        Serial.println("Failed to create communication task!");
    }
}

// ---------------- LOOP ----------------

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
