#include <WiFi.h>
#include <MQTT.h>
#include <ESP32Servo.h>

constexpr char MQTT_HOST[] = "test.mosquitto.org";
constexpr char TELEMETRY[] = "uide/g3/guaman/solar/s5-7f29/seguidor/telemetria";
constexpr char STATE[] = "uide/g3/guaman/solar/s5-7f29/seguidor/estado";
constexpr int SENSOR_PINS[] = {34, 35, 36, 39}; // oeste, este, oeste, este
constexpr unsigned SAMPLE_MS = 5000;
constexpr unsigned QUEUE_CAPACITY = 24;

struct Sample {
  unsigned seq;
  unsigned ms;
  float movingWatts;
  float fixedWatts;
  int angle;
};

WiFiClient transport;
MQTTClient mqtt(512);
Servo tracker;
Sample backlog[QUEUE_CAPACITY];
unsigned head = 0, count = 0, dropped = 0, sequence = 0;
unsigned nextSample = 0, nextConnect = 0, nextSend = 0, nextMove = 0;
uint32_t bootId;
int angle = 90;

bool due(unsigned now, unsigned target) {
  return static_cast<int32_t>(now - target) >= 0;
}

void takeSample(unsigned now) {
  if (count == QUEUE_CAPACITY) {
    head = (head + 1) % QUEUE_CAPACITY;
    --count;
    ++dropped;
  }
  backlog[(head + count) % QUEUE_CAPACITY] = {
    ++sequence, now, analogRead(32) * (0.80f / 4095),
    analogRead(33) * (0.80f / 4095), angle
  };
  ++count;
}

void moveTracker() {
  // El módulo LDR de Wokwi entrega menos ADC con más luz.
  int west = (analogRead(SENSOR_PINS[0]) + analogRead(SENSOR_PINS[2])) / 2;
  int east = (analogRead(SENSOR_PINS[1]) + analogRead(SENSOR_PINS[3])) / 2;
  int difference = west - east;
  if (abs(difference) >= 250) {
    int nextAngle = constrain(angle + (difference > 0 ? 3 : -3), 30, 150);
    if (nextAngle != angle) {
      angle = nextAngle;
      tracker.write(angle);
    }
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("ESP32 iniciado");
  tracker.attach(18, 500, 2400);
  tracker.write(angle);
  bootId = esp_random();
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin("Wokwi-GUEST", "", 6);
  mqtt.begin(MQTT_HOST, 1883, transport);
  mqtt.setOptions(10, true, 1500);
  mqtt.setWill(STATE, "offline", true, 1);
}

void loop() {
  unsigned now = millis();
  if (due(now, nextMove)) {
    moveTracker();
    nextMove = now + 500;
  }
  if (due(now, nextSample)) {
    takeSample(now);
    nextSample = now + SAMPLE_MS;
  }
  mqtt.loop();
  if (WiFi.status() == WL_CONNECTED && !mqtt.connected() && due(now, nextConnect)) {
    nextConnect = now + 5000;
    char clientId[25];
    snprintf(clientId, sizeof(clientId), "uide-g3-%08lx", static_cast<unsigned long>(bootId));
    Serial.println("Intentando MQTT");
    if (mqtt.connect(clientId)) {
      if (mqtt.publish(STATE, "online", true, 1)) Serial.println("MQTT online");
      else mqtt.disconnect();
    } else {
      Serial.printf("Error MQTT: %d\n", static_cast<int>(mqtt.lastError()));
    }
  }
  if (mqtt.connected() && count && due(now, nextSend)) {
    nextSend = now + 300;
    const Sample &sample = backlog[head];
    char payload[245];
    snprintf(payload, sizeof(payload),
      "{\"node_id\":\"seguidor-01\",\"boot_id\":\"%08lx\",\"seq\":%u,"
      "\"uptime_ms\":%u,\"p_movil_w\":%.3f,\"p_fijo_w\":%.3f,"
      "\"angulo_deg\":%d,\"perdidas_locales\":%u,\"origen\":\"simulado\"}",
      static_cast<unsigned long>(bootId), sample.seq, sample.ms, sample.movingWatts,
      sample.fixedWatts, sample.angle, dropped);
    if (mqtt.publish(TELEMETRY, payload, false, 1)) {
      Serial.println(payload);
      head = (head + 1) % QUEUE_CAPACITY;
      --count;
    }
  }
  delay(10);
}
