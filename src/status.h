// status.h - Device status web server (when connected to WiFi)
#ifndef STATUS_H
#define STATUS_H

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>

class StatusServer {
private:
  WebServer server;
  bool running;

  // These will be set by main.cpp
  String deviceName;
  String mqttBroker;
  bool* mqttConnectedPtr;  // Pointer to main.cpp's mqtt_connected flag

public:
  StatusServer() : server(80), running(false) {}

  void begin(const char* hostname, String broker, bool* mqttStatus) {
    deviceName = "ESP32-S3-Thermal";
    mqttBroker = broker;
    mqttConnectedPtr = mqttStatus;

    Serial.println("[Status] Starting status server...");
    Serial.flush();

    // Start mDNS
    if (!MDNS.begin(hostname)) {
      Serial.println("[mDNS] Failed to start");
      return;
    }
    MDNS.addService("http", "tcp", 80);
    Serial.print("[mDNS] ✓ Started: http://");
    Serial.print(hostname);
    Serial.println(".local");
    Serial.flush();

    // Setup routes
    setupRoutes();

    // Start server
    server.begin();
    running = true;
    Serial.println("[Status] ✓ Web server started on port 80");
    Serial.flush();
  }

  void stop() {
    if (running) {
      server.stop();
      MDNS.end();
      running = false;
      Serial.println("[Status] Stopped");
    }
  }

  void handleClient() {
    if (running) {
      server.handleClient();
    }
  }

  bool isRunning() {
    return running;
  }

private:
  void setupRoutes() {
    server.on("/", HTTP_GET, [this]() { handleStatusPage(); });
    server.on("/api/status", HTTP_GET, [this]() { handleStatusAPI(); });
    server.onNotFound([this]() {
      server.sendHeader("Location", "http://esp32-thermal.local/", true);
      server.send(302, "text/plain", "");
    });
  }

  void handleStatusPage() {
    String html = R"HTML(
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Thermal Sensor Status</title>
  <style>
    * { margin: 0; padding: 0; box-sizing: border-box; }
    body {
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
      background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
      min-height: 100vh;
      padding: 20px;
    }
    .container {
      max-width: 500px;
      margin: 0 auto;
    }
    .card {
      background: white;
      border-radius: 12px;
      padding: 25px;
      margin-bottom: 20px;
      box-shadow: 0 10px 40px rgba(0,0,0,0.2);
    }
    h1 {
      font-size: 28px;
      margin-bottom: 10px;
      color: #333;
    }
    .subtitle {
      font-size: 14px;
      color: #888;
      margin-bottom: 25px;
    }
    .status-item {
      display: flex;
      justify-content: space-between;
      padding: 12px 0;
      border-bottom: 1px solid #eee;
    }
    .status-item:last-child {
      border-bottom: none;
    }
    .status-label {
      font-weight: 600;
      color: #555;
      font-size: 14px;
    }
    .status-value {
      color: #333;
      font-family: monospace;
      text-align: right;
    }
    .badge {
      display: inline-block;
      padding: 4px 12px;
      border-radius: 20px;
      font-size: 12px;
      font-weight: 600;
    }
    .badge-success { background: #e8f5e9; color: #2e7d32; }
    .badge-warning { background: #fff3e0; color: #e65100; }
    .section-title {
      font-size: 16px;
      font-weight: 600;
      color: #333;
      margin-top: 20px;
      margin-bottom: 15px;
      padding-bottom: 10px;
      border-bottom: 2px solid #667eea;
    }
    .signal-bar {
      display: inline-block;
      width: 100px;
      height: 20px;
      background: #f0f0f0;
      border-radius: 4px;
      overflow: hidden;
      margin-left: 10px;
    }
    .signal-fill {
      height: 100%;
      background: linear-gradient(90deg, #ff6b6b, #ffd93d, #6bcf7f);
      width: 0%;
    }
    .btn {
      padding: 10px 20px;
      background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
      color: white;
      border: none;
      border-radius: 6px;
      font-weight: 600;
      cursor: pointer;
      margin-top: 15px;
    }
    .btn:hover { opacity: 0.9; }
  </style>
</head>
<body>
  <div class="container">
    <div class="card">
      <h1>📊 Sensor Status</h1>
      <p class="subtitle">Real-time device information</p>

      <div class="section-title">Device Info</div>
      <div class="status-item">
        <span class="status-label">Name</span>
        <span class="status-value" id="deviceName">Loading...</span>
      </div>
      <div class="status-item">
        <span class="status-label">Uptime</span>
        <span class="status-value" id="uptime">Loading...</span>
      </div>

      <div class="section-title">Network</div>
      <div class="status-item">
        <span class="status-label">SSID</span>
        <span class="status-value" id="ssid">Loading...</span>
      </div>
      <div class="status-item">
        <span class="status-label">IP Address</span>
        <span class="status-value" id="ipAddress">Loading...</span>
      </div>
      <div class="status-item">
        <span class="status-label">MAC Address</span>
        <span class="status-value" style="font-size: 11px;" id="macAddress">Loading...</span>
      </div>
      <div class="status-item">
        <span class="status-label">Signal Strength</span>
        <span class="status-value">
          <span id="rssi">—</span> dBm
          <div class="signal-bar">
            <div class="signal-fill" id="signalFill"></div>
          </div>
        </span>
      </div>

      <div class="section-title">MQTT</div>
      <div class="status-item">
        <span class="status-label">Broker</span>
        <span class="status-value" id="mqttBroker">Loading...</span>
      </div>
      <div class="status-item">
        <span class="status-label">Status</span>
        <span class="status-value" id="mqttStatus">Loading...</span>
      </div>

      <button class="btn" onclick="location.reload()">🔄 Refresh</button>
    </div>
  </div>

  <script>
    async function loadStatus() {
      try {
        const res = await fetch('/api/status');
        const data = await res.json();

        document.getElementById('deviceName').textContent = data.device_name;
        document.getElementById('uptime').textContent = formatUptime(data.uptime);
        document.getElementById('ssid').textContent = data.ssid || '—';
        document.getElementById('ipAddress').textContent = data.ip || '—';
        document.getElementById('macAddress').textContent = data.mac || '—';
        document.getElementById('mqttBroker').textContent = data.mqtt_broker || '—';

        if (data.rssi) {
          document.getElementById('rssi').textContent = data.rssi;
          let quality = Math.max(0, Math.min(100, (data.rssi + 100) * 2));
          document.getElementById('signalFill').style.width = quality + '%';
        }

        const mqttBadge = data.mqtt_connected
          ? '<span class="badge badge-success">✓ Connected</span>'
          : '<span class="badge badge-warning">⏳ Connecting...</span>';
        document.getElementById('mqttStatus').innerHTML = mqttBadge;

      } catch (e) {
        console.error('Failed to load status:', e);
      }
    }

    function formatUptime(seconds) {
      const days = Math.floor(seconds / 86400);
      const hours = Math.floor((seconds % 86400) / 3600);
      const mins = Math.floor((seconds % 3600) / 60);
      if (days > 0) return days + 'd ' + hours + 'h';
      if (hours > 0) return hours + 'h ' + mins + 'm';
      return mins + 'm';
    }

    window.onload = loadStatus;
    setInterval(loadStatus, 5000);
  </script>
</body>
</html>
    )HTML";
    server.send(200, "text/html", html);
  }

  void handleStatusAPI() {
    JsonDocument doc;
    doc["device_name"] = deviceName;
    doc["uptime"] = millis() / 1000;
    doc["ssid"] = WiFi.SSID();
    doc["ip"] = WiFi.localIP().toString();
    doc["rssi"] = WiFi.RSSI();
    doc["mac"] = WiFi.macAddress();
    doc["mqtt_broker"] = mqttBroker;
    doc["mqtt_connected"] = mqttConnectedPtr ? *mqttConnectedPtr : false;

    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
  }
};

#endif // STATUS_H