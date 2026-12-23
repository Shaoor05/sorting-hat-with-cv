#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>

const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* serverUrl = "http://YOUR_PC_LOCAL_IP:3000/trigger";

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

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected");
  Serial.print("NodeMCU IP: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  duration = pulseIn(echoPin, HIGH, 30000);
  distance = duration * 0.034 / 2;

  Serial.print("Distance: ");
  Serial.print(distance);
  Serial.println(" cm");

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

void sendTrigger() {
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClient client;
    HTTPClient http;
    Serial.print("Sending POST to ");
    Serial.println(serverUrl);
    http.begin(client, serverUrl);
    http.addHeader("Content-Type", "application/json");
    int httpResponseCode = http.POST("{\"status\":\"triggered\"}");
    Serial.print("HTTP Response: ");
    Serial.println(httpResponseCode);
    if (httpResponseCode < 0) {
      Serial.print("HTTP Error: ");
      Serial.println(http.errorToString(httpResponseCode));
    }
    http.end();
  } else {
    Serial.println("WiFi disconnected, cannot send trigger!");
  }
}

void flickerLEDs(int durationMs) {
  unsigned long startTime = millis();
  while (millis() - startTime < durationMs) {
    for (int i = 0; i < 6; i++) {
      digitalWrite(flickerLedPins[i], random(2)); 
    }
    delay(random(50, 150)); 
  }
  
  for (int i = 0; i < 6; i++) {
    digitalWrite(flickerLedPins[i], LOW);
  }
}