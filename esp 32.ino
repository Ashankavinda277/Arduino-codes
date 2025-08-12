

#include <WiFi.h>
#include <WebSocketsClient.h>

// WiFi credentials
const char* ssid = "Asiri Harichndra📱";
const char* password = "asiri12345";

// NodeMCU WebSocket server (glove connects here)
const char* nodeMCU_ws_host = "172.20.10.2"; // NodeMCU IP
const uint16_t nodeMCU_ws_port = 81;
WebSocketsClient webSocket;

// Pins
const int pressurePin = 34;
const int laserPin = 25;
const int motorPin = 5;

// Settings
const int pressureThreshold = 2750;  // adjust after calibration
const int hysteresis = 30;           // to avoid chatter
const unsigned long pulseTime = 50;   // pulse duration in ms
const unsigned long shotCooldown = 500; // minimal time between shots

// State variables
bool shotFiredForThisPress = false;
bool pulsing = false;
unsigned long pulseStart = 0;
unsigned long lastShotTime = 0;

void webSocketEvent(WStype_t type, uint8_t * payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      Serial.println("🔗 Connected to NodeMCU WebSocket server");
      break;
    case WStype_DISCONNECTED:
      Serial.println("❌ Disconnected from NodeMCU WebSocket server");
      break;
    case WStype_TEXT: {
      String msg = "";
      for (size_t i = 0; i < length; i++) msg += (char)payload[i];
      msg.trim();
      Serial.println("From NodeMCU: " + msg);
      // future: handle ACKs like "HIT_ACK" or "MISS" here if you add those
      break;
    }
    case WStype_ERROR:
      Serial.println("🛑 WebSocket error");
      break;
    default:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(laserPin, OUTPUT);
  pinMode(motorPin, OUTPUT);
  digitalWrite(laserPin, LOW);
  digitalWrite(motorPin, LOW);

  Serial.println("Starting glove with pressure sensor over WebSocket");

  WiFi.begin(ssid, password);
  Serial.print("Connecting WiFi");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 5000) {
    delay(200);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✅ WiFi connected. IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\n⚠ WiFi not connected; will retry in background.");
  }

  // Setup WebSocket to NodeMCU
  webSocket.begin(nodeMCU_ws_host, nodeMCU_ws_port, "/");
  webSocket.onEvent(webSocketEvent);
  webSocket.setReconnectInterval(3000); // auto reconnect
}

void loop() {
  webSocket.loop();

  int pressureValue = analogRead(pressurePin);
  unsigned long now = millis();

  // Debug print occasionally
  static unsigned long lastDebug = 0;
  if (now - lastDebug > 3000) {
    Serial.print("Pressure: ");
    Serial.println(pressureValue);
    lastDebug = now;
  }

  // Detect press & send shot (with cooldown)
  if (pressureValue >= pressureThreshold && !shotFiredForThisPress && (now - lastShotTime >= shotCooldown)) {
    // Pulse outputs
    digitalWrite(laserPin, HIGH);
    digitalWrite(motorPin, HIGH);
    pulsing = true;
    pulseStart = now;

    // Send SHOT over WebSocket if connected (will queue/reconnect automatically)
    if (webSocket.isConnected()) {
      webSocket.sendTXT("SHOT");
      Serial.println("📤 Sent SHOT via WebSocket to NodeMCU");
    } else {
      Serial.println("⚠ WebSocket not connected; shot event pending until reconnect");
    }

    shotFiredForThisPress = true;
    lastShotTime = now;
  }

  // End pulse
  if (pulsing && (now - pulseStart >= pulseTime)) {
    digitalWrite(laserPin, LOW);
    digitalWrite(motorPin, LOW);
    pulsing = false;
  }

  // Reset after release with hysteresis
  if (pressureValue < pressureThreshold - hysteresis) {
    shotFiredForThisPress = false;
  }

  // small delay to avoid busy loop
  delay(20);
}