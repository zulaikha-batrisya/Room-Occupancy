# ESP32 Room Occupancy Monitoring System

## 1. Project Overview

This project implements an ESP32-based room occupancy monitoring system using a PIR motion sensor and a physical control button.

The system determines room occupancy status as AVAILABLE or AWAY and publishes updates through MQTT using EMQX Cloud.

## 2. System Components

- ESP32 (Wokwi Simulator)
- PIR Motion Sensor
- Green LED and Red LED
- Physical Push Button
- FreeRTOS Tasks
- EMQX Cloud MQTT Broker
- MQTTX Web (Second MQTT Client)

## 3. Main Features

- Automatic occupancy detection using a PIR sensor.
- Manual occupancy control using a physical button.
- FreeRTOS sensor and communication tasks.
- MQTT communication over TLS.
- MQTT username and password authentication.
- WoT Thing Description.
- Second MQTT client for receiving occupancy updates.

## 4. MQTT Configuration

- Broker: EMQX Cloud
- MQTT Port: 8883
- MQTT Topic: `room/occupancy/status`
- Second Client: MQTTX Web
- Secure WebSocket Port: 8084

Credentials not included in this submission. Configure your own MQTT credentials before running the project.

## 5. GitHub Repository

https://github.com/zulaikha-batrisya/Room-Occupancy

## 6. Wokwi Simulation

https://wokwi.com/projects/482300956815695873

## 7. Running the Project

1. Open the project using Visual Studio Code.
2. Install PlatformIO.
3. Create `src/secrets.h` using the provided `src/nokeypassword.h` template.
4. Configure your own MQTT credentials in `src/secrets.h`.
5. Ensure the CA certificate is available in `src/ca_cert.h`.
6. Build and run the ESP32 project using PlatformIO or the provided Wokwi simulation configuration.
7. Connect MQTTX Web to EMQX Cloud.
8. Subscribe to `room/occupancy/status` to receive occupancy updates.

## 8. Thing Description

The WoT Thing Description is provided in `thing-description.json`.

It describes the ESP32 device, its occupancy status event and MQTT communication configuration.

## 9. Security Notice

No MQTT passwords, private keys or other secret credentials are included in this submission.
