#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

#define LED_PIN 2
#define BUZZER_PIN 4
#define THEFT_BUTTON_PIN 12

static const char* WIFI_SSID = "Wokwi-GUEST";
static const char* WIFI_PASSWORD = "";
static const char* MQTT_HOST = "broker.hivemq.com";
static const uint16_t MQTT_PORT = 1883;

static const char* VEHICLE_ID = "demo-001";
static const char* DATA_TOPIC = "vehicle/demo-001/data";
static const char* STATUS_TOPIC = "vehicle/demo-001/status";
static const char* CONTROL_TOPIC = "vehicle/demo-001/control";
static const char* ALERT_TOPIC = "vehicle/demo-001/alert";

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

bool vehicleLocked = true;
bool theftAlertActive = false;
bool outsideGeofence = false;
bool lastTheftButtonState = HIGH;
double vehicleLat = 37.7749;
double vehicleLon = -122.4194;
double geofenceLat = 37.7749;
double geofenceLon = -122.4194;
const double GEOFENCE_RADIUS_METERS = 500.0;
unsigned long lastTelemetryAt = 0;
unsigned long lastStatusAt = 0;
unsigned long lastWifiAttemptAt = 0;
unsigned long lastMqttAttemptAt = 0;
unsigned long alertBuzzerAt = 0;
unsigned long uptimeStartAt = 0;
double movementPhase = 0.0;

double degreesToRadians(double degrees) {
  return degrees * PI / 180.0;
}

double haversineMeters(double lat1, double lon1, double lat2, double lon2) {
  const double earthRadiusMeters = 6371000.0;
  double latDelta = degreesToRadians(lat2 - lat1);
  double lonDelta = degreesToRadians(lon2 - lon1);
  double a = sin(latDelta / 2.0) * sin(latDelta / 2.0) +
             cos(degreesToRadians(lat1)) * cos(degreesToRadians(lat2)) *
             sin(lonDelta / 2.0) * sin(lonDelta / 2.0);
  return earthRadiusMeters * 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
}

void publishJson(const char* topic, JsonDocument& document, bool retained = false) {
  char payload[512];
  size_t length = serializeJson(document, payload, sizeof(payload));
  mqtt.publish(topic, reinterpret_cast<const uint8_t*>(payload), length, retained);
}

void publishStatus() {
  JsonDocument doc;
  doc["vehicleId"] = VEHICLE_ID;
  doc["state"] = theftAlertActive ? "THEFT_ALERT" : (vehicleLocked ? "LOCKED" : "UNLOCKED");
  doc["locked"] = vehicleLocked;
  doc["mqttConnected"] = mqtt.connected();
  doc["uptimeSeconds"] = (millis() - uptimeStartAt) / 1000;
  publishJson(STATUS_TOPIC, doc, true);
}

void publishAlert(const char* type, const char* severity, const char* message) {
  JsonDocument doc;
  doc["vehicleId"] = VEHICLE_ID;
  doc["type"] = type;
  doc["severity"] = severity;
  doc["message"] = message;
  doc["lat"] = vehicleLat;
  doc["lon"] = vehicleLon;
  doc["timestamp"] = (millis() - uptimeStartAt) / 1000;
  publishJson(ALERT_TOPIC, doc, false);
}

void publishTelemetry() {
  movementPhase += 0.08;
  vehicleLat = geofenceLat + 0.00018 * sin(movementPhase);
  vehicleLon = geofenceLon + 0.00018 * cos(movementPhase);

  double geofenceDistance = haversineMeters(vehicleLat, vehicleLon, geofenceLat, geofenceLon);
  bool nowOutside = geofenceDistance > GEOFENCE_RADIUS_METERS;

  if (nowOutside && !outsideGeofence) {
    theftAlertActive = true;
    publishAlert("GEOFENCE_EXIT", "warning", "Vehicle left the geofence");
  }
  outsideGeofence = nowOutside;

  JsonDocument doc;
  doc["vehicleId"] = VEHICLE_ID;
  doc["lat"] = vehicleLat;
  doc["lon"] = vehicleLon;
  doc["speed"] = 18.0 + 7.0 * sin(movementPhase * 0.7);
  doc["battery"] = 88;
  doc["locked"] = vehicleLocked;
  doc["geofence"] = !outsideGeofence;
  doc["geofenceDistance"] = static_cast<int>(geofenceDistance);
  doc["theftAlert"] = theftAlertActive;
  doc["timestamp"] = (millis() - uptimeStartAt) / 1000;
  publishJson(DATA_TOPIC, doc, false);

  if (mqtt.connected()) {
    publishStatus();
  }
}

void startTheftAlert(const char* message) {
  theftAlertActive = true;
  publishAlert("THEFT", "critical", message);
  publishStatus();
}

void clearTheftAlert() {
  theftAlertActive = false;
  publishAlert("ALERT_CLEARED", "info", "Theft alert cleared");
  publishStatus();
}

void handleControlPayload(const byte* payload, unsigned int length) {
  JsonDocument commandDoc;
  DeserializationError error = deserializeJson(commandDoc, payload, length);

  String command;
  if (!error) {
    command = String(static_cast<const char*>(commandDoc["command"] | ""));
  } else {
    char text[64];
    unsigned int copyLength = min(length, static_cast<unsigned int>(sizeof(text) - 1));
    memcpy(text, payload, copyLength);
    text[copyLength] = '\0';
    command = String(text);
  }
  command.toUpperCase();
  command.trim();

  if (command == "LOCK") {
    vehicleLocked = true;
    publishAlert("VEHICLE_LOCKED", "info", "Vehicle locked");
  } else if (command == "UNLOCK") {
    vehicleLocked = false;
    publishAlert("VEHICLE_UNLOCKED", "info", "Vehicle unlocked");
  } else if (command == "THEFT_TEST" || command == "THEFT") {
    startTheftAlert("Theft simulation triggered");
  } else if (command == "CLEAR_ALERT") {
    clearTheftAlert();
  }
  publishStatus();
  publishTelemetry();
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (strcmp(topic, CONTROL_TOPIC) == 0) {
    handleControlPayload(payload, length);
  }
}

void connectMqtt() {
  if (mqtt.connected()) {
    return;
  }
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(mqttCallback);

  String clientId = "wokwi-demo-001-";
  clientId += String((uint32_t)ESP.getEfuseMac(), HEX);

  JsonDocument will;
  will["vehicleId"] = VEHICLE_ID;
  will["state"] = "OFFLINE";
  will["locked"] = vehicleLocked;
  will["mqttConnected"] = false;
  char willPayload[192];
  serializeJson(will, willPayload);

  if (mqtt.connect(clientId.c_str(), STATUS_TOPIC, 1, true, willPayload)) {
    mqtt.subscribe(CONTROL_TOPIC);

    JsonDocument online;
    online["vehicleId"] = VEHICLE_ID;
    online["state"] = vehicleLocked ? "LOCKED" : "UNLOCKED";
    online["locked"] = vehicleLocked;
    online["mqttConnected"] = true;
    online["uptimeSeconds"] = (millis() - uptimeStartAt) / 1000;
    publishJson(STATUS_TOPIC, online, true);

    publishAlert("SYSTEM_ONLINE", "info", "ESP32 demo vehicle connected");
  }
}

void connectWifi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.println("Connecting to Wokwi WiFi...");
}

void setup() {
  Serial.begin(115200);
  uptimeStartAt = millis();

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(THEFT_BUTTON_PIN, INPUT_PULLUP);
  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  connectWifi();
  mqtt.setBufferSize(512);
}

void loop() {
  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED) {
    if (now - lastWifiAttemptAt >= 5000) {
      lastWifiAttemptAt = now;
      connectWifi();
    }
  } else if (!mqtt.connected()) {
    if (now - lastMqttAttemptAt >= 3000) {
      lastMqttAttemptAt = now;
      connectMqtt();
    }
  } else {
    mqtt.loop();
  }

  bool theftButtonState = digitalRead(THEFT_BUTTON_PIN);
  if (lastTheftButtonState == HIGH && theftButtonState == LOW) {
    startTheftAlert("Physical theft button triggered");
  }
  lastTheftButtonState = theftButtonState;

  if (mqtt.connected() && now - lastTelemetryAt >= 3000) {
    lastTelemetryAt = now;
    publishTelemetry();
  }

  if (mqtt.connected() && now - lastStatusAt >= 10000) {
    lastStatusAt = now;
    publishStatus();
  }

  if (theftAlertActive) {
    if (now - alertBuzzerAt >= 500) {
      alertBuzzerAt = now;
      digitalWrite(BUZZER_PIN, !digitalRead(BUZZER_PIN));
      digitalWrite(LED_PIN, digitalRead(BUZZER_PIN));
    }
  } else {
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(LED_PIN, vehicleLocked ? HIGH : LOW);
  }

  delay(10);
}
