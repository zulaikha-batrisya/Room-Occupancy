
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <time.h>

#include "ca_cert.h"
#include "secrets.h"

// Secure MQTT connection
WiFiClientSecure secureClient;
PubSubClient mqtt(secureClient);

// MQTT topic
const char* mqttTopic = "room/occupancy/status";

// Connect ESP32 to Wi-Fi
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

// Synchronise time for TLS certificate verification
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

// Connect to EMQX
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

// FreeRTOS communication task
void communicationTask(void *pvParameters) {

    unsigned long lastPublish = 0;

    for (;;) {

        // Reconnect Wi-Fi if disconnected
        if (WiFi.status() != WL_CONNECTED) {
            connectWiFi();
            syncTime();
        }

        // Reconnect MQTT if disconnected
        if (!mqtt.connected()) {
            connectMQTT();
        }

        // Maintain MQTT connection
        mqtt.loop();

        // Temporary occupancy data for testing
        if (millis() - lastPublish >= 5000) {
            lastPublish = millis();

            const char* occupancyStatus = "AVAILABLE";

            if (mqtt.publish(mqttTopic, occupancyStatus)) {
                Serial.print("Published occupancy status: ");
                Serial.println(occupancyStatus);
            } else {
                Serial.println("Message publishing failed.");
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void setup() {
    Serial.begin(115200);

    connectWiFi();
    syncTime();

    // Configure TLS certificate
    secureClient.setCACert(root_ca);

    // Configure MQTT broker
    mqtt.setServer(MQTT_BROKER, MQTT_PORT);
    mqtt.setKeepAlive(60);

    // Create FreeRTOS communication task
    BaseType_t taskCreated = xTaskCreate(
        communicationTask,
        "MQTT Communication",
        8192,
        NULL,
        1,
        NULL
    );

    if (taskCreated == pdPASS) {
        Serial.println("Communication task created!");
    } else {
        Serial.println("Failed to create communication task!");
    }
}

void loop() {
    vTaskDelete(NULL);
}
