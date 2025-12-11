// network.h - WiFi + Ethernet (W5500) with proper link-local auto IP
#ifndef NETWORK_H
#define NETWORK_H

#include <WiFi.h>
#include <ESPmDNS.h>
#include <SPI.h>
#include <Ethernet.h>

class ConnectivityManager {
public:
  enum ConnectType {
    NONE,
    WIFI,
    ETHERNET
  };

private:
  ConnectType connectedVia;
  unsigned long lastWifiAttempt;
  unsigned long lastEthAttempt;
  bool mdnsStarted;

  const unsigned long WIFI_RETRY_INTERVAL = 30000;
  const unsigned long ETH_RETRY_INTERVAL = 30000;

public:
  ConnectivityManager()
    : connectedVia(NONE),
      lastWifiAttempt(0),
      lastEthAttempt(0),
      mdnsStarted(false) {}

  void begin(const char* ssid, const char* password) {
    Serial.println("[Network] Initializing dual connectivity...");
    Serial.flush();

    startEthernet();

    if (ssid && strlen(ssid) > 0) {
      startWiFi(ssid, password);
    } else {
      Serial.println("[Network] No WiFi credentials provided");
    }
  }

  void update() {
    if (isConnected()) {
      if (!mdnsStarted) {
        startMDNS();
      }
    } else {
      unsigned long now = millis();

      if (connectedVia != ETHERNET && (now - lastEthAttempt) > ETH_RETRY_INTERVAL) {
        lastEthAttempt = now;
        Serial.println("[Network] Checking Ethernet...");
        if (Ethernet.linkStatus() == LinkON) {
          connectedVia = ETHERNET;
          Serial.println("[Network] ✓ Ethernet connected!");
          Serial.print("[Network] IP: ");
          Serial.println(Ethernet.localIP());
          Serial.flush();
        }
      }

      if (connectedVia != WIFI && (now - lastWifiAttempt) > WIFI_RETRY_INTERVAL) {
        lastWifiAttempt = now;
        Serial.println("[Network] Checking WiFi...");
        if (WiFi.status() == WL_CONNECTED) {
          connectedVia = WIFI;
          Serial.println("[Network] ✓ WiFi connected!");
          Serial.print("[Network] IP: ");
          Serial.println(WiFi.localIP());
          Serial.flush();
        }
      }
    }
  }

  bool isConnected() {
    if (connectedVia == WIFI) {
      return WiFi.status() == WL_CONNECTED;
    } else if (connectedVia == ETHERNET) {
      return Ethernet.linkStatus() == LinkON;
    }
    return false;
  }

  ConnectType getConnectionType() {
    return connectedVia;
  }

  String getConnectionTypeString() {
    switch (connectedVia) {
      case WIFI: return "WiFi";
      case ETHERNET: return "Ethernet";
      default: return "None";
    }
  }

  IPAddress getLocalIP() {
    if (connectedVia == WIFI) {
      return WiFi.localIP();
    } else if (connectedVia == ETHERNET) {
      return Ethernet.localIP();
    }
    return IPAddress(0, 0, 0, 0);
  }

  String getMACAddress() {
    if (connectedVia == WIFI) {
      return WiFi.macAddress();
    } else if (connectedVia == ETHERNET) {
      uint8_t mac[6];
      Ethernet.MACAddress(mac);
      char macStr[18];
      sprintf(macStr, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
      return String(macStr);
    }
    return "";
  }

  int getRSSI() {
    if (connectedVia == WIFI) {
      return WiFi.RSSI();
    }
    return 0;
  }

  String getSSID() {
    if (connectedVia == WIFI) {
      return WiFi.SSID();
    }
    return "";
  }

private:
  void startWiFi(const char* ssid, const char* password) {
    Serial.print("[WiFi] Connecting to ");
    Serial.println(ssid);
    Serial.flush();

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
      delay(500);
      Serial.print(".");
      attempts++;
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
      connectedVia = WIFI;
      Serial.print("[WiFi] ✓ Connected! IP: ");
      Serial.println(WiFi.localIP());
      Serial.flush();
    } else {
      Serial.println("[WiFi] Connection timeout, will retry later");
      Serial.flush();
    }
  }

  void startEthernet() {
    Serial.println("[ETH] Initializing W5500...");
    Serial.flush();

    // Waveshare ESP32-S3-POE-ETH W5500 pins
    const int ETH_MOSI = 11;
    const int ETH_MISO = 12;
    const int ETH_CLK = 13;
    const int ETH_CS = 14;
    const int ETH_RST = 9;

    // Generate unique MAC from chip ID
    uint8_t mac[6];
    generateUniqueMac(mac);

    Serial.print("[ETH] MAC: ");
    for (int i = 0; i < 6; i++) {
      Serial.print(mac[i], HEX);
      if (i < 5) Serial.print(":");
    }
    Serial.println();
    Serial.flush();

    Serial.print("[ETH] SPI pins - MOSI: ");
    Serial.print(ETH_MOSI);
    Serial.print(", MISO: ");
    Serial.print(ETH_MISO);
    Serial.print(", CLK: ");
    Serial.print(ETH_CLK);
    Serial.print(", CS: ");
    Serial.println(ETH_CS);
    Serial.flush();

    // Reset W5500
    pinMode(ETH_RST, OUTPUT);
    digitalWrite(ETH_RST, LOW);
    delay(100);
    digitalWrite(ETH_RST, HIGH);
    delay(500);
    Serial.println("[ETH] W5500 reset done");
    Serial.flush();

    // Initialize SPI
    SPI.begin(ETH_CLK, ETH_MISO, ETH_MOSI, ETH_CS);
    Serial.println("[ETH] SPI initialized");
    Serial.flush();

    // Initialize W5500
    Ethernet.init(ETH_CS);
    Serial.println("[ETH] W5500 init() done");
    Serial.flush();

    delay(500);

    // Try DHCP first (5 second timeout)
    Serial.println("[ETH] Attempting DHCP (5s timeout)...");
    Ethernet.begin(mac);

    unsigned long startTime = millis();
    while ((millis() - startTime) < 5000) {
      if (Ethernet.localIP() != IPAddress(0, 0, 0, 0)) {
        Serial.println("[ETH] ✓ DHCP successful!");
        connectedVia = ETHERNET;
        Serial.print("[ETH] IP: ");
        Serial.println(Ethernet.localIP());
        Serial.flush();
        return;
      }
      delay(100);
    }

    // DHCP failed - use link-local (169.254.x.x) based on MAC
    Serial.println("[ETH] DHCP timeout, using link-local auto IP...");
    IPAddress linkLocalIP = generateLinkLocalIP(mac);

    Serial.print("[ETH] Generated unique IP: ");
    Serial.println(linkLocalIP);
    Serial.flush();

    Ethernet.begin(mac, linkLocalIP);
    delay(1000);

    connectedVia = ETHERNET;
    Serial.print("[ETH] ✓ Ethernet ready! IP: ");
    Serial.println(Ethernet.localIP());
    Serial.flush();
  }

  void generateUniqueMac(uint8_t* mac) {
    // Use locally administered bit + derive from chip ID
    mac[0] = 0x02;  // Locally administered
    mac[1] = 0xAA;  // Arbitrary

    uint32_t chipId = 0;
    for (int i = 0; i < 17; i = i + 8) {
      chipId |= ((ESP.getEfuseMac() >> (40 - i)) & 0xff) << i;
    }

    mac[2] = (chipId >> 16) & 0xFF;
    mac[3] = (chipId >> 8) & 0xFF;
    mac[4] = chipId & 0xFF;
    mac[5] = (chipId >> 24) & 0xFF;
  }

  IPAddress generateLinkLocalIP(const uint8_t* mac) {
    // Generate unique 169.254.x.x from MAC address octets
    uint8_t third = mac[4];
    uint8_t fourth = mac[5];

    // Avoid 0.0 and 255.255
    if (third == 0) third = 1;
    if (fourth == 0) fourth = 1;

    return IPAddress(169, 254, third, fourth);
  }

  void startMDNS() {
    Serial.println("[mDNS] Starting...");
    Serial.flush();

    if (!MDNS.begin("esp32-thermal")) {
      Serial.println("[mDNS] Failed to start");
      Serial.flush();
      return;
    }

    MDNS.addService("http", "tcp", 80);
    MDNS.addServiceTxt("http", "tcp", "connection", getConnectionTypeString().c_str());

    Serial.print("[mDNS] ✓ http://esp32-thermal.local (");
    Serial.print(getConnectionTypeString());
    Serial.println(")");
    Serial.flush();

    mdnsStarted = true;
  }
};

#endif // NETWORK_H