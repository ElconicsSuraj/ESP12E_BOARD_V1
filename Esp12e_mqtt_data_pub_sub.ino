#include <ESP8266WiFi.h>
#include <PubSubClient.h>

// ---- WiFi & MQTT Setup ----
const char* ssid = "Elconics";
const char* password = "Elconics@123";
const char* mqtt_server = "test.mosquitto.org";
const int   mqtt_port = 1883;

WiFiClient espClient;
PubSubClient client(espClient);

// ---- MQTT Topics ----
const char* uplinkTopic   = "esp12e/uplink";
const char* downlinkTopic = "esp12e/downlink";

// ---- Sleep Time (kept in RTC user memory) ----
uint32_t sleepTimeSec = 1 * 60; // default 15 min (900s)

// ---- RTC helpers (ESP8266) ----
void saveSleepTimeToRTC() {
  uint32_t data[2];
  data[0] = sleepTimeSec;
  data[1] = 0xA5A5A5A5; // validity marker
  ESP.rtcUserMemoryWrite(0, data, sizeof(data));
}

void loadSleepTimeFromRTC() {
  uint32_t data[2];
  if (ESP.rtcUserMemoryRead(0, data, sizeof(data))) {
    if (data[0] > 0 && data[0] < 365UL * 24 * 3600) {
      sleepTimeSec = data[0];
      Serial.print("Loaded sleepTimeSec from RTC: ");
      Serial.println(sleepTimeSec);
    }
  }
}

// ---- Function to generate random data ----
int getRandomValue() {
  return random(10, 100);
}

// ---- MQTT callback ----
void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  Serial.print("Message arrived ["); Serial.print(topic); Serial.print("] "); Serial.println(msg);

  if (String(topic) == downlinkTopic) {
    unsigned long newTime = msg.toInt(); // expects seconds
    if (newTime > 0 && newTime < 365UL * 24 * 3600) {
      sleepTimeSec = (uint32_t)newTime;
      Serial.print("Updated deep sleep time: ");
      Serial.println(sleepTimeSec);
      saveSleepTimeToRTC();
    }
  }
}

// ---- MQTT reconnect ----
void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    String clientId = "ESP12E-" + String(ESP.getChipId(), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("connected");
      client.subscribe(downlinkTopic);
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(50);
  randomSeed(analogRead(A0));

  loadSleepTimeFromRTC();

  // Connect WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  unsigned long tstart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - tstart < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected");

    client.setServer(mqtt_server, mqtt_port);
    client.setCallback(callback);
    reconnect();

    // Publish example random payload
    int value = getRandomValue();
    String payload = String("{\"random\":") + value + "}";
    client.publish(uplinkTopic, payload.c_str());
    Serial.print("Published: ");
    Serial.println(payload);

    // Give broker a short window to send a downlink (5s)
    unsigned long start = millis();
    while (millis() - start < 5000) {
      client.loop();
      delay(100);
    }
  } else {
    Serial.println("\nWiFi connect FAILED");
  }

  // ---- Enter Deep Sleep ----
  Serial.print("Going to deep sleep for ");
  Serial.print(sleepTimeSec);
  Serial.println(" seconds");
  ESP.deepSleep((uint64_t)sleepTimeSec * 1000000ULL);
}

void loop() {
  // not used
}
