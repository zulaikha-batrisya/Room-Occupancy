
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <time.h>

#include "ca_cert.h"
#include "secrets.h"

WiFiClientSecure secureClient;
PubSubClient mqtt(secureClient);

const char* mqttTopic = "room/occupancy/test";

void connectWiFi() {
    Serial.println("Connecting to WiFi...");

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }

    Serial.println("\nWiFi connected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
}

void syncTime() {
    Serial.println("Synchronising time...");

    configTime(0, 0, "pool.ntp.org", "time.google.com");

    time_t now = time(nullptr);
    int attempts = 0;

    while (now < 1700000000 && attempts < 60) {
        delay(500);
        now = time(nullptr);
        attempts++;
    }

    if (now < 1700000000) {
        Serial.println("Time synchronisation failed.");
    } else {
        Serial.println("Time synchronised!");
    }
}

void connectMQTT() {
    while (!mqtt.connected()) {
        Serial.println("Connecting to EMQX...");

        if (mqtt.connect(
            "room-occupancy-esp32-test",
            MQTT_USERNAME,
            MQTT_PASSWORD
        )) {
            Serial.println("Connected to EMQX!");
        } else {
            Serial.print("MQTT connection failed. State: ");
            Serial.println(mqtt.state());
            delay(3000);
        }
    }
}

void setup() {
    Serial.begin(115200);

    connectWiFi();
    syncTime();

    secureClient.setCACert(root_ca);

    mqtt.setServer(MQTT_BROKER, MQTT_PORT);
    mqtt.setKeepAlive(60);

    connectMQTT();
}

void loop() {
    if (WiFi.status() != WL_CONNECTED) {
        connectWiFi();
        syncTime();
    }

    if (!mqtt.connected()) {
        connectMQTT();
    }

    mqtt.loop();

    static unsigned long lastPublish = 0;

    if (millis() - lastPublish >= 5000) {
        lastPublish = millis();

        if (mqtt.publish(mqttTopic, "ESP32 connected securely to EMQX")) {
            Serial.println("Test message published!");
        } else {
            Serial.println("Message publishing failed.");
        }
    }
}
