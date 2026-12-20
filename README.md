# IoT Vehicle Tracking & Theft Prevention System

An ESP32 demonstration project for simulated vehicle location tracking, geofence monitoring, theft alerts, remote lock/unlock commands, and live browser monitoring.

> **Safety notice:** This prototype uses simulated GPS data and demonstration outputs only. It does not connect to a real ignition, fuel system, immobilizer, vehicle CAN bus, or physical security system.

## Project Overview

The system combines ESP32 Arduino firmware, Wokwi circuit simulation, MQTT messaging, and a browser dashboard. The ESP32 publishes simulated telemetry, receives vehicle controls, monitors a 500-meter geofence, and demonstrates theft detection through an LED and buzzer.

## Objectives

- Demonstrate real-time vehicle telemetry using public MQTT infrastructure.
- Provide a browser-based live location and status interface.
- Demonstrate lock and unlock command handling.
- Detect simulated geofence exits and theft events.
- Produce visible and audible theft alerts.
- Provide a reproducible ESP32 simulation in Chrome through Wokwi.

## Features

- Simulated GPS coordinates and movement around San Francisco.
- Live MQTT vehicle telemetry every three seconds.
- Lock and unlock commands from the dashboard.
- 500-meter circular geofence monitoring.
- Theft test command and physical theft-button input.
- Alert history in the browser.
- Status LED for lock/alert indication.
- Buzzer alternation during theft alerts.
- MQTT retained status and last-will offline status.
- Responsive Leaflet/OpenStreetMap browser dashboard.

## System Architecture

```text
Wokwi ESP32
  -> Wi-Fi / MQTT TCP :1883
  -> HiveMQ public broker
  -> MQTT WebSocket :8884
  -> Local Chrome dashboard

Topics:
  vehicle/demo-001/data
  vehicle/demo-001/status
  vehicle/demo-001/control
  vehicle/demo-001/alert
```

The ESP32 publishes telemetry and status, subscribes to control commands, and publishes alert events. The dashboard subscribes to telemetry, status, and alert topics and publishes control commands.

## Hardware

| Function | Component | ESP32 GPIO |
|---|---|---|
| Status/lock indicator | Green LED | GPIO 2 |
| Theft alarm | Buzzer | GPIO 4 |
| Theft simulation | Push button | GPIO 12 |
| Ground | Common ground | GND |

The physical circuit is defined in `diagram.json` and uses GPIO pins matching `src/main.cpp`.

## Software Stack

- ESP32 Arduino framework
- PlatformIO
- PubSubClient 2.8.0
- ArduinoJson 7.4.3
- Wokwi ESP32 simulator
- HiveMQ public MQTT broker
- MQTT.js browser client
- Leaflet and OpenStreetMap
- HTML, CSS, and JavaScript
- Local Python HTTP server

## MQTT Topics and Message Formats

| Topic | Direction | Format |
|---|---|---|
| `vehicle/demo-001/data` | ESP32 -> dashboard | Telemetry JSON |
| `vehicle/demo-001/status` | ESP32 -> dashboard | Status JSON |
| `vehicle/demo-001/control` | dashboard -> ESP32 | `{"command":"LOCK"}` or `{"command":"UNLOCK"}` |
| `vehicle/demo-001/alert` | ESP32 -> dashboard | Alert JSON |

Broker endpoints:

- TCP: `broker.hivemq.com:1883`
- Browser WebSocket: `wss://broker.hivemq.com:8884/mqtt`

Example telemetry:

```json
{
  "vehicleId": "demo-001",
  "lat": 37.7749,
  "lon": -122.4194,
  "speed": 18.0,
  "battery": 88,
  "locked": true,
  "geofence": true,
  "theftAlert": false
}
```

Control commands:

```json
{"command":"LOCK"}
{"command":"UNLOCK"}
{"command":"THEFT_TEST"}
{"command":"CLEAR_ALERT"}
```

## Installation

### Requirements

- Git
- Python 3
- PlatformIO Core
- Google Chrome
- Internet access

Install PlatformIO Core only if it is not already available:

```powershell
python -m pip install platformio
```

### Firmware Build

From the project root:

```powershell
pio run
```

The compiled Wokwi files are:

- `.pio/build/esp32dev/firmware.bin`
- `.pio/build/esp32dev/firmware.elf`

## Execution

### Start the Browser Dashboard

```powershell
python -m http.server 8080 --directory "D:\Ai projects\IoT Vehicle Tracking & Theft Prevention System\dashboard"
```

Open `http://localhost:8080` in Google Chrome.

### Open in Wokwi

1. Open `https://wokwi.com/` in Chrome.
2. Create or open an ESP32 project.
3. Use `diagram.json` for the circuit.
4. Use `wokwi.toml` for firmware build references.
5. Upload or select `.pio/build/esp32dev/firmware.bin` when required.
6. Start the Wokwi simulation.
7. Confirm that MQTT telemetry appears in the local dashboard.

The Wokwi project uses the built-in `Wokwi-GUEST` Wi-Fi network. Internet access is required for Wi-Fi and HiveMQ connectivity.

## Testing

1. Verify `pio run` completes successfully.
2. Verify the dashboard loads at `http://localhost:8080`.
3. Start Wokwi and confirm MQTT connection status changes to connected.
4. Confirm location, speed, battery, and geofence values update.
5. Click **Lock vehicle** and confirm `LOCKED` status.
6. Click **Unlock vehicle** and confirm `UNLOCKED` status.
7. Click **Simulate theft** and confirm the dashboard alert, LED, and buzzer behavior.
8. Press the simulated theft button and verify the equivalent theft event.
9. Click **Clear alert** and confirm the alert clears.

## Results

The firmware has passed local PlatformIO compilation. The dashboard JavaScript and firmware MQTT topics have also been checked for consistency.

The live demonstration depends on Wokwi internet access and availability of the public HiveMQ broker. MQTT traffic should not contain sensitive or authenticated production data.

## Screenshots

### Dashboard and Project Views

![Screenshot 711](dashboard/images/Screenshot%20(711).png)

![Screenshot 712](dashboard/images/Screenshot%20(712).png)

![Screenshot 713](dashboard/images/Screenshot%20(713).png)

![Screenshot 714](dashboard/images/Screenshot%20(714).png)

### MQTT and Simulation Views

![Screenshot 715](dashboard/images/Screenshot%20(715).png)

![Screenshot 716](dashboard/images/Screenshot%20(716).png)

### Additional Results

![Screenshot 717](dashboard/images/Screenshot%20(717).png)

![Screenshot 718](dashboard/images/Screenshot%20(718).png)

![Screenshot 720](dashboard/images/Screenshot%20(720).png)

## Repository Structure

```text
.
├── src/main.cpp
├── platformio.ini
├── diagram.json
├── wokwi.toml
├── dashboard/
│   ├── index.html
│   ├── styles.css
│   ├── app.js
│   └── images/
├── README.md
└── .gitignore
```

## Future Enhancements

- Real GPS module support using GPS NMEA data.
- Vehicle-specific authentication and private MQTT broker.
- TLS MQTT connections and protected dashboard controls.
- Persistent alert and telemetry database.
- Push notifications or SMS/email integration.
- Authenticated role-based dashboard access.
- Trip history and route playback.
- Real geofence editing.
- OTA firmware updates.
- Professional immobilizer integration only with authorized, safety-certified vehicle hardware.
