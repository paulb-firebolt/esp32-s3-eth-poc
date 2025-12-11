#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include "certs.h"

#define WIFI_SSID "Access Denied"
#define WIFI_PASSWORD "thepriceoffreedom"
#define MQTT_BROKER "192.168.0.94"
#define MQTT_PORT 8883
#define MQTT_USER "esp32"
#define MQTT_PASSWORD "esp32password"

WiFiClientSecure espClient;
PubSubClient mqttClient(espClient);

void connectToWiFi() {
  Serial.print("[WiFi] Connecting to ");
  Serial.println(WIFI_SSID);
  Serial.flush();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  Serial.println();
  Serial.flush();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("[WiFi] ✓ Connected! IP: ");
    Serial.println(WiFi.localIP());
    Serial.flush();
  }
}

void connectToMqtt() {
  Serial.print("[MQTT] Connecting to ");
  Serial.print(MQTT_BROKER);
  Serial.print(":");
  Serial.println(MQTT_PORT);
  Serial.flush();

  // Load all three certificates for mutual TLS
  Serial.println("[TLS] Loading certificates for mutual TLS...");

  // CA cert - verify the broker
  espClient.setCACert(ca_cert);
  Serial.println("[TLS]   ✓ CA cert loaded");

  // Client cert - prove our identity
  espClient.setCertificate(client_cert);
  Serial.println("[TLS]   ✓ Client cert loaded");

  // Client key - sign the TLS handshake
  espClient.setPrivateKey(client_key);
  Serial.println("[TLS]   ✓ Private key loaded");
  Serial.flush();

  Serial.println("[TLS] Initiating TLS handshake...");
  if (!espClient.connect(MQTT_BROKER, MQTT_PORT)) {
    Serial.println("[TLS] ✗ TLS handshake failed!");
    Serial.flush();
    return;
  }

  Serial.println("[TLS] ✓ TLS handshake successful!");
  Serial.flush();

  // Now authenticate via MQTT
  if (mqttClient.connect("ESP32-S3-mTLS", MQTT_USER, MQTT_PASSWORD)) {
    Serial.println("[MQTT] ✓ Connected and authenticated!");
    Serial.flush();
    mqttClient.subscribe("test/command");
    Serial.println("[MQTT] Subscribed to: test/command");
  } else {
    Serial.print("[MQTT] ✗ Auth failed: ");
    Serial.println(mqttClient.state());
  }
  Serial.flush();
}

void publishTestData() {
  if (!mqttClient.connected()) return;

  String payload = "{\"device\": \"ESP32-S3-mTLS\", \"ip\": \"";
  payload += WiFi.localIP().toString();
  payload += "\", \"rssi\": " + String(WiFi.RSSI());
  payload += ", \"uptime\": " + String(millis() / 1000) + "}";

  if (mqttClient.publish("test/esp32/status", payload.c_str())) {
    Serial.print("[MQTT] ✓ Published: ");
    Serial.println(payload);
    Serial.flush();
  }
}

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  Serial.print("[MQTT] Message on: ");
  Serial.println(topic);
  Serial.print("[MQTT] Payload: ");
  for (unsigned int i = 0; i < length; i++) {
    Serial.print((char)payload[i]);
  }
  Serial.println();
  Serial.flush();
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  Serial.println("\n\n========================================");
  Serial.println("ESP32-S3 MQTT/TLS with Mutual Authentication");
  Serial.println("========================================");
  Serial.flush();

  connectToWiFi();

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(onMqttMessage);

  connectToMqtt();

  Serial.println("========================================");
  Serial.flush();
}

void loop() {
  // Maintain WiFi
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WiFi] Disconnected, reconnecting...");
    Serial.flush();
    connectToWiFi();
    delay(5000);
    return;
  }

  // Maintain MQTT
  if (!mqttClient.connected()) {
    static unsigned long lastAttempt = 0;
    if (millis() - lastAttempt > 10000) {
      lastAttempt = millis();
      Serial.println("[MQTT] Reconnecting...");
      Serial.flush();
      connectToMqtt();
    }
  } else {
    mqttClient.loop();
  }

  // Publish every 5 seconds
  static unsigned long lastPublish = 0;
  if (millis() - lastPublish > 5000) {
    lastPublish = millis();
    publishTestData();
  }

  delay(100);
}