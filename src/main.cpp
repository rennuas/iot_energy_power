#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Stepper.h>

// ==============================
// WiFi & MQTT CONFIG
// ==============================
const char* ssid       = "Dharma Legenda";
const char* password   = "Dharma1000*";

const char* mqttServer = "a42a0cedeea647cb99d5cb2023cbb3f4.s1.eu.hivemq.cloud"; // perbaiki typo sebelumnya "locahost"
const uint16_t mqttPort = 8883;
const char* mqttUser   = "iotenergy";
const char* mqttPass   = "Pns12345";

WiFiClientSecure espClient;
PubSubClient client(espClient);

// ==============================
// STEPPER MOTOR CONFIG (28BYJ-48 + ULN2003)
// ==============================
// 28BYJ-48 biasanya memiliki 2048 steps per revolution (Half-Step mode)
const int STEPS_PER_REV = 2048; 
const int IN1 = 26;
const int IN2 = 27;
const int IN3 = 32; 
const int IN4 = 33; 

// Perhatian: Urutan pin pada motor 28BYJ-48 seringkali IN1, IN3, IN2, IN4
// Pastikan urutan pin ini benar untuk motor Anda. Jika tidak, motor akan bergetar/tidak berputar.
Stepper myStepper(STEPS_PER_REV, IN1, IN3, IN2, IN4); 

// Variabel Kontrol Motor
int motorSpeedRPM = 10; // Kecepatan awal 5 RPM
bool motorIsRunning = false;
long lastMotorStep = 0;
const long MOTOR_STEP_INTERVAL = 10; // Interval untuk langkah motor (ms)

// ==============================
// LED STRIP PINS
// ==============================
// Urutan pin: 15, 2, 4, 5, 18, 19, 21, 22, 23, 13, 12, 14, 27, 26, 25, 33, 32, 35, 34
const uint8_t relayPins[4] = { 
  13, 14, 15, 25
};

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");

  // Ambil payload sebagai string
  String msg;
  for (int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  Serial.println(msg);

  // Parsing JSON
  StaticJsonDocument<512> doc;
  DeserializationError error = deserializeJson(doc, msg);

  if (error) {
    Serial.print("JSON Parsing failed: ");
    Serial.println(error.c_str());
    client.publish("iot_energy/status/engine", "{\"commandId\":0,\"status\":\"failed\"}");
    return;
  }

  String commandId = doc["commandId"];
  bool success = true;
  if(strcmp(topic, "iot_energy/trigger/engine") == 0){
    int engineId  = doc["cmd"];

    if(engineId == 4){
      motorIsRunning = true;
    }else{
      motorIsRunning = false;
    }
    
    for (size_t i = 0; i < 4; i++)
    {
      if(i == engineId - 1){
        digitalWrite(relayPins[i], HIGH);
      }else {
        digitalWrite(relayPins[i], LOW);
      } 
    }
    

  }

  if(strcmp(topic, "iot_energy/trigger/engine/shutdown") == 0){
    motorIsRunning = false;
    for (size_t i = 0; i < 4; i++)
    {
      digitalWrite(relayPins[i], LOW);
    }
  }

  // Publish status
  StaticJsonDocument<200> response;
  response["commandId"] = commandId;
  response["status"] = success ? "success" : "failed";

  char buffer[200];
  serializeJson(response, buffer);

  client.publish("iot_energy/status/engine", buffer);

  Serial.println(success ? "ENGINE ON success" : "ENGINE failed");
}

// ==============================
// WiFi & MQTT Connect
// ==============================
void ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return;

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.print("WiFi connect");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.printf("\nWiFi OK. IP: %s\n", WiFi.localIP().toString().c_str());

  espClient.setInsecure();

}

void ensureMqtt() {
  if (client.connected()) return;

  Serial.printf("MQTT connect -> %s:%u ...\n", mqttServer, mqttPort);

  String clientId = "ESP32_ENGINE_" + String((uint32_t)ESP.getEfuseMac(), HEX);

  client.connect(clientId.c_str(), mqttUser, mqttPass);

  if (!client.connected()) {
    Serial.println("[ERR] MQTT connect gagal");
    return;
  }

  client.subscribe("iot_energy/trigger/engine");
  client.subscribe("iot_energy/trigger/engine/shutdown");

  Serial.println("MQTT connected & subscribed.");
}

// ==============================
// Setup & Loop
// ==============================
void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println("\n=== ESP32 MQTT ENGINE Controller (JSON) ===");

  ensureWifi();

  client.setServer(mqttServer, mqttPort);
  client.setCallback(mqttCallback);

  for (size_t i = 0; i < 4; i++)
  {
    pinMode(relayPins[i], OUTPUT);
    digitalWrite(relayPins[i], LOW);
  }

  myStepper.setSpeed(motorSpeedRPM); 
  
}

void loop() {
  ensureWifi();
  ensureMqtt();
  client.loop();

  if (motorIsRunning){
    myStepper.step(1);
  }
}
  