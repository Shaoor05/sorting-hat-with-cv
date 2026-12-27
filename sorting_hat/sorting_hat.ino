#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include <EEPROM.h>

// NodeMCU creates its own Wi-Fi network — no external router or hardcoded PC IP needed!
const char* apSsid = "SortingHat";
const char* apPassword = "sorting123"; // Minimum 8 characters

// Auto-discovery finds server.js on any laptop connected to the SortingHat Wi-Fi
const int DISCOVERY_PORT = 3001;
const char* DISCOVERY_MSG = "SORTING_HAT_DISCOVER";
const char* DISCOVERY_REPLY_PREFIX = "SORTING_HAT_HERE:";

// Server IP & port are also stored in EEPROM as fallback/manual override
const int EEPROM_SIZE = 128;
const uint32_t EEPROM_MAGIC = 0x53484154; // "SHAT"

struct Config {
  uint32_t magic;
  char serverIp[40];
  int serverPort;
};

Config config;
ESP8266WebServer configServer(80);
WiFiUDP udp;

const int trigPin = 5;  // D1
const int echoPin = 4;  // D2

// 6 LED pins for flickering: D0, D3, D4, D5, D6, D7
const int flickerLedPins[6] = {16, 0, 2, 14, 12, 13};

// 1 LED pin for solid yellow: D8
const int yellowLedPin = 15;

long duration;
int distance;
bool hatOnHead = false;
const int thresholdDistance = 10; // Centimeters to detect a head
unsigned long lastDistanceLog = 0;

String getServerUrl() {
  return "http://" + String(config.serverIp) + ":" + String(config.serverPort) + "/trigger";
}

bool hasValidServerIp() {
  return strlen(config.serverIp) >= 7;
}

void loadConfig() {
  EEPROM.begin(EEPROM_SIZE);
  EEPROM.get(0, config);
  if (config.magic != EEPROM_MAGIC || config.serverPort <= 0 || config.serverPort > 65535) {
    config.magic = EEPROM_MAGIC;
    config.serverIp[0] = '\0';
    config.serverPort = 3000;
  }
}

void saveConfig(const String& ip, int port) {
  config.magic = EEPROM_MAGIC;
  String cleanIp = ip;
  cleanIp.trim();
  cleanIp.toCharArray(config.serverIp, sizeof(config.serverIp));
  config.serverPort = (port > 0 && port <= 65535) ? port : 3000;
  EEPROM.put(0, config);
  EEPROM.commit();

  Serial.print("Saved Server URL: ");
  Serial.println(getServerUrl());
}

// Broadcast a UDP packet on the SortingHat AP to locate server.js automatically
bool discoverServer(unsigned long timeoutMs = 2500) {
  if (WiFi.softAPgetStationNum() == 0) {
    Serial.println("No laptop connected to 'SortingHat' Wi-Fi yet.");
    return false;
  }

  Serial.println("Searching for Sorting Hat server via UDP broadcast...");
  udp.begin(DISCOVERY_PORT);

  IPAddress apBcast(192, 168, 4, 255);
  IPAddress globalBcast(255, 255, 255, 255);
  IPAddress targets[2] = { apBcast, globalBcast };

  unsigned long start = millis();
  unsigned long lastSend = 0;

  while (millis() - start < timeoutMs) {
    if (millis() - lastSend > 600) {
      lastSend = millis();
      for (int i = 0; i < 2; i++) {
        udp.beginPacket(targets[i], DISCOVERY_PORT);
        udp.write(DISCOVERY_MSG);
        udp.endPacket();
      }
    }

    int packetSize = udp.parsePacket();
    if (packetSize > 0) {
      char buf[64];
      int len = udp.read(buf, sizeof(buf) - 1);
      if (len > 0) buf[len] = '\0';
      String reply = String(buf);
      reply.trim();

      if (reply.startsWith(DISCOVERY_REPLY_PREFIX)) {
        int port = reply.substring(strlen(DISCOVERY_REPLY_PREFIX)).toInt();
        String ip = udp.remoteIP().toString();
        Serial.print("Found server automatically! ");
        saveConfig(ip, port > 0 ? port : 3000);
        udp.stop();
        return true;
      }
    }
    configServer.handleClient();
    delay(20);
  }

  udp.stop();
  Serial.println("Auto-discovery did not find a server.");
  return false;
}

void promptSerialForIp() {
  Serial.println();
  Serial.println("========================================");
  Serial.println("Connect your laptop to Wi-Fi:");
  Serial.print("  SSID: ");
  Serial.println(apSsid);
  Serial.print("  Pass: ");
  Serial.println(apPassword);
  Serial.println("Then run `node server.js` on your laptop.");
  Serial.println("Type `find` here to auto-discover,");
  Serial.println("or open http://192.168.4.1/ in browser.");
  Serial.println("========================================");
}

void handleSerialInput() {
  if (!Serial.available()) return;
  String input = Serial.readStringUntil('\n');
  input.trim();
  if (input.length() == 0) return;

  if (input.equalsIgnoreCase("ip") || input.equalsIgnoreCase("show")) {
    Serial.print("Current Server URL: ");
    Serial.println(hasValidServerIp() ? getServerUrl() : "(not set)");
    return;
  }

  if (input.equalsIgnoreCase("find") || input.equalsIgnoreCase("scan")) {
    discoverServer(3500);
    return;
  }

  if (input.equalsIgnoreCase("reset")) {
    saveConfig("", 3000);
    discoverServer(3000);
    return;
  }

  // Manual override: allow either "192.168.4.2" or "192.168.4.2:3000"
  int colonIdx = input.indexOf(':');
  if (colonIdx > 0) {
    String ip = input.substring(0, colonIdx);
    int port = input.substring(colonIdx + 1).toInt();
    saveConfig(ip, port);
  } else {
    saveConfig(input, config.serverPort);
  }
}

void setupWebServer() {
  configServer.on("/", HTTP_GET, []() {
    String currentIp = String(config.serverIp);
    String currentPort = String(config.serverPort);
    String html = R"rawliteral(<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Sorting Hat Setup</title>
  <style>
    body { font-family: sans-serif; background: #11111e; color: #ececf4; text-align: center; padding: 30px 16px; }
    .card { max-width: 380px; margin: auto; background: #18182a; padding: 24px; border-radius: 14px; border: 1px solid #ffd70055; }
    h2 { color: #ffd700; margin-top: 0; }
    label { display: block; text-align: left; font-size: 0.9rem; margin: 12px 0 4px; color: #b8b8d0; }
    input { width: 100%; box-sizing: border-box; padding: 10px; border-radius: 8px; border: 1px solid #333; background: #0f0f1a; color: #fff; font-size: 1rem; }
    button { width: 100%; margin-top: 12px; padding: 12px; border: none; border-radius: 8px; font-weight: bold; font-size: 1rem; cursor: pointer; }
    .auto { background: #3498db; color: #fff; }
    .save { background: #27ae60; color: #fff; }
    .test { background: #e94560; color: #fff; }
    .url { font-size: 0.85rem; color: #9898b0; word-break: break-all; margin-top: 10px; }
  </style>
</head>
<body>
  <div class="card">
    <h2>Sorting Hat AP Setup</h2>
    <form action="/discover" method="POST">
      <button class="auto" type="submit">Auto-Find Server</button>
    </form>
    <form action="/save" method="POST">
      <label>Or Set Laptop IP Manually</label>
      <input name="ip" value=")rawliteral" + currentIp + R"rawliteral(" placeholder="e.g. 192.168.4.2" required>
      <label>Port</label>
      <input name="port" type="number" value=")rawliteral" + currentPort + R"rawliteral(" required>
      <button class="save" type="submit">Save Server IP</button>
    </form>
    <form action="/test" method="POST">
      <button class="test" type="submit">Send Test Trigger</button>
    </form>
    <p class="url">Current target:<br>)rawliteral" + (hasValidServerIp() ? getServerUrl() : String("(not set)")) + R"rawliteral(</p>
  </div>
</body>
</html>)rawliteral";
    configServer.send(200, "text/html", html);
  });

  configServer.on("/discover", HTTP_POST, []() {
    discoverServer(3500);
    configServer.sendHeader("Location", "/");
    configServer.send(303);
  });

  configServer.on("/save", HTTP_POST, []() {
    String ip = configServer.arg("ip");
    int port = configServer.arg("port").toInt();
    saveConfig(ip, port);
    configServer.sendHeader("Location", "/");
    configServer.send(303);
  });

  configServer.on("/test", HTTP_POST, []() {
    sendTrigger();
    configServer.sendHeader("Location", "/");
    configServer.send(303);
  });

  configServer.begin();
}

void setup() {
  Serial.begin(115200);
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  // Initialize yellow LED
  pinMode(yellowLedPin, OUTPUT);
  digitalWrite(yellowLedPin, LOW);

  // Initialize flickering LED pins
  for (int i = 0; i < 6; i++) {
    pinMode(flickerLedPins[i], OUTPUT);
    digitalWrite(flickerLedPins[i], LOW);
  }

  loadConfig();

  // Start NodeMCU's own Wi-Fi Access Point (always at 192.168.4.1)
  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSsid, apPassword);

  Serial.println();
  Serial.println("========================================");
  Serial.println("Sorting Hat Wi-Fi AP Started!");
  Serial.print("Wi-Fi Name: ");
  Serial.println(apSsid);
  Serial.print("Password:   ");
  Serial.println(apPassword);
  Serial.print("Setup Page: http://");
  Serial.print(WiFi.softAPIP());
  Serial.println("/");
  Serial.println("========================================");

  setupWebServer();
}

void loop() {
  configServer.handleClient();
  handleSerialInput();

  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  duration = pulseIn(echoPin, HIGH, 30000);
  distance = duration * 0.034 / 2;

  // Print distance once per second so Serial Monitor stays easy to read
  if (millis() - lastDistanceLog >= 1000) {
    lastDistanceLog = millis();
    Serial.print("Distance: ");
    Serial.print(distance);
    Serial.print(" cm | Connected devices: ");
    Serial.println(WiFi.softAPgetStationNum());
  }

  if (distance > 0 && distance < thresholdDistance) {
    digitalWrite(yellowLedPin, HIGH); // Keep yellow LED ON

    if (!hatOnHead) {
      hatOnHead = true;
      Serial.println("Hat placed on head! Waiting 2 seconds...");

      // 2-second delay before triggering audio
      delay(2000);

      sendTrigger();

      // Flicker the other 6 LEDs for 30 seconds to match audio
      flickerLEDs(30000);
    }
  } else {
    hatOnHead = false;
    digitalWrite(yellowLedPin, LOW); // Turn OFF yellow LED

    // Ensure flickering LEDs are OFF
    for (int i = 0; i < 6; i++) {
      digitalWrite(flickerLedPins[i], LOW);
    }
  }
  delay(200);
}

int postTriggerOnce() {
  WiFiClient client;
  HTTPClient http;
  String url = getServerUrl();
  Serial.print("Sending POST to ");
  Serial.println(url);
  http.begin(client, url);
  http.addHeader("Content-Type", "application/json");
  int httpResponseCode = http.POST("{\"status\":\"triggered\"}");
  Serial.print("HTTP Response: ");
  Serial.println(httpResponseCode);
  if (httpResponseCode < 0) {
    Serial.print("HTTP Error: ");
    Serial.println(http.errorToString(httpResponseCode));
  }
  http.end();
  return httpResponseCode;
}

void sendTrigger() {
  if (WiFi.softAPgetStationNum() == 0) {
    promptSerialForIp();
    return;
  }

  // If no IP yet, auto-discover the laptop running server.js
  if (!hasValidServerIp()) {
    if (!discoverServer(3000)) {
      promptSerialForIp();
      return;
    }
  }

  int code = postTriggerOnce();

  // If the laptop's IP changed, re-discover and retry once automatically
  if (code < 0) {
    Serial.println("Trigger failed — retrying auto-discovery...");
    if (discoverServer(3000)) {
      postTriggerOnce();
    }
  }
}

void flickerLEDs(int durationMs) {
  unsigned long startTime = millis();
  while (millis() - startTime < (unsigned long)durationMs) {
    configServer.handleClient();
    handleSerialInput();
    for (int i = 0; i < 6; i++) {
      digitalWrite(flickerLedPins[i], random(2));
    }
    delay(random(50, 150));
  }

  for (int i = 0; i < 6; i++) {
    digitalWrite(flickerLedPins[i], LOW);
  }
}
