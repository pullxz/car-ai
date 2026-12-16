/*
  Car AI - Universal ESP32 Bridge (Safe Zero-Cut Hardware Pack)
  Targets:
   - Old cars: Aftermarket remote starter dry-contact / spare fob interface + ELM327 OBD-II read-only
   - Any 1996+ car: OBD-II telemetry over ELM327 UART
  Safety:
   - PIN required ("1234")
   - Dry-contact relay pulses only (no factory wire cutting)
   - 60s remote-start auto-stop timeout
   - Hood / Brake / Gear checks expected from remote starter module or installer
*/

#include <WiFi.h>
#include <PubSubClient.h>

// ---------- USER SETTINGS ----------
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

const char* MQTT_HOST = "broker.hivemq.com";
const int   MQTT_PORT = 1883;

const char* ROOM       = "pullxz_car_demo1";
const char* CMD_TOPIC  = "carai/pullxz_car_demo1/cmd";
const char* STATE_TOPIC= "carai/pullxz_car_demo1/state";
const char* OBD_TOPIC  = "carai/pullxz_car_demo1/obd";

const char* SECURITY_PIN = "1234";

// Dry-contact relay pins (connect ONLY to aftermarket remote starter / spare fob module)
const int RELAY_START  = 26;
const int RELAY_STOP   = 27;
const int RELAY_LOCK   = 14;
const int RELAY_UNLOCK = 12;
const int RELAY_AC_ON  = 13;
const int RELAY_AC_OFF = 25;

// Optional installer safety inputs (pull-up, active LOW)
const int PIN_HOOD_CLOSED = 34; // LOW = hood closed (installer switch)
const int PIN_BRAKE_ON    = 35; // LOW = parking brake ON

// OBD-II ELM327 UART (read-only)
HardwareSerial OBD(2); // RX=16, TX=17 on common ESP32 dev boards

WiFiClient espClient;
PubSubClient mqtt(espClient);

unsigned long autoStopMillis = 0;
bool engineRunningFlag = false;

void pulseRelay(int pin, int ms = 500) {
  digitalWrite(pin, HIGH);
  delay(ms);
  digitalWrite(pin, LOW);
}

bool safeToStart() {
  bool hoodClosed = (digitalRead(PIN_HOOD_CLOSED) == LOW);
  bool brakeOn    = (digitalRead(PIN_BRAKE_ON) == LOW);
  if (!hoodClosed) { Serial.println("BLOCK: hood open"); return false; }
  if (!brakeOn)    { Serial.println("BLOCK: parking brake OFF"); return false; }
  return true;
}

void publishOBD(float fuel, float battery, float temp, int rpm, String fault) {
  String json = "{";
  json += "\"fuel\":" + String(fuel, 1) + ",";
  json += "\"battery\":" + String(battery, 2) + ",";
  json += "\"temp\":" + String(temp, 1) + ",";
  json += "\"rpm\":" + String(rpm) + ",";
  json += "\"fault\":\"" + fault + "\",";
  json += "\"source\":\"ESP32_ELM327_READONLY\"}";
  mqtt.publish(OBD_TOPIC, json.c_str());
}

void handleCommand(String rawCmd, String pin) {
  if (pin != SECURITY_PIN) {
    Serial.println("BLOCK: bad PIN");
    return;
  }

  String c = rawCmd;
  c.toLowerCase();

  if (c.indexOf("emergency") >= 0 || c.indexOf("e stop") >= 0) {
    pulseRelay(RELAY_STOP);
    pulseRelay(RELAY_LOCK);
    pulseRelay(RELAY_AC_OFF);
    engineRunningFlag = false;
    autoStopMillis = 0;
    mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware emergency stop: relays pulsed STOP+LOCK+AC_OFF.\"}");
    return;
  }

  if (c.indexOf("unlock") >= 0) {
    pulseRelay(RELAY_UNLOCK);
    mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware: doors UNLOCK relay pulsed.\"}");
    return;
  }

  if (c.indexOf("lock") >= 0) {
    if (engineRunningFlag) {
      mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware BLOCK: stop engine before lock.\"}");
      return;
    }
    pulseRelay(RELAY_LOCK);
    mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware: doors LOCK relay pulsed.\"}");
    return;
  }

  if (c.indexOf("ac") >= 0 || c.indexOf("climate") >= 0) {
    if (c.indexOf("off") >= 0) {
      pulseRelay(RELAY_AC_OFF);
      mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware: AC OFF relay pulsed.\"}");
    } else {
      if (!engineRunningFlag) {
        mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware BLOCK: start engine before AC.\"}");
        return;
      }
      pulseRelay(RELAY_AC_ON);
      mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware: AC ON relay pulsed.\"}");
    }
    return;
  }

  if (c.indexOf("start") >= 0 && (c.indexOf("car") >= 0 || c.indexOf("engine") >= 0 || c == "start")) {
    if (!safeToStart()) {
      mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware BLOCK: hood open or parking brake OFF.\"}");
      return;
    }
    pulseRelay(RELAY_START, 800);
    engineRunningFlag = true;
    autoStopMillis = millis() + 60000UL; // 60s safety auto-stop
    mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware: START relay pulsed. 60s auto-stop armed.\"}");
    return;
  }

  if (c.indexOf("stop") >= 0 && (c.indexOf("car") >= 0 || c.indexOf("engine") >= 0 || c == "stop")) {
    pulseRelay(RELAY_STOP, 800);
    pulseRelay(RELAY_AC_OFF);
    engineRunningFlag = false;
    autoStopMillis = 0;
    mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware: STOP relay pulsed, AC OFF.\"}");
    return;
  }
}

void mqttCallback(char* topic, byte* payload, unsigned int len) {
  if (String(topic) != String(CMD_TOPIC)) return;

  String msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];

  // Very simple JSON extract (for demo; replace with ArduinoJson later)
  int cmdIdx = msg.indexOf("\"cmd\"");
  int pinIdx = msg.indexOf("\"pin\"");
  if (cmdIdx < 0 || pinIdx < 0) return;

  int cStart = msg.indexOf(':', cmdIdx);
  int cQ1 = msg.indexOf('"', cStart);
  int cQ2 = msg.indexOf('"', cQ1 + 1);
  String cmd = (cQ1 >= 0 && cQ2 > cQ1) ? msg.substring(cQ1 + 1, cQ2) : "";

  int pStart = msg.indexOf(':', pinIdx);
  int pQ1 = msg.indexOf('"', pStart);
  int pQ2 = msg.indexOf('"', pQ1 + 1);
  String pin = (pQ1 >= 0 && pQ2 > pQ1) ? msg.substring(pQ1 + 1, pQ2) : "";

  handleCommand(cmd, pin);
}

void reconnectMQTT() {
  while (!mqtt.connected()) {
    Serial.print("MQTT connecting...");
    String clientId = "esp32_carai_" + String(random(0xffff), HEX);
    if (mqtt.connect(clientId.c_str())) {
      Serial.println(" connected");
      mqtt.subscribe(CMD_TOPIC);
    } else {
      Serial.print(" failed, rc=");
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(RELAY_START, OUTPUT);  digitalWrite(RELAY_START, LOW);
  pinMode(RELAY_STOP, OUTPUT);   digitalWrite(RELAY_STOP, LOW);
  pinMode(RELAY_LOCK, OUTPUT);   digitalWrite(RELAY_LOCK, LOW);
  pinMode(RELAY_UNLOCK, OUTPUT); digitalWrite(RELAY_UNLOCK, LOW);
  pinMode(RELAY_AC_ON, OUTPUT);  digitalWrite(RELAY_AC_ON, LOW);
  pinMode(RELAY_AC_OFF, OUTPUT); digitalWrite(RELAY_AC_OFF, LOW);

  pinMode(PIN_HOOD_CLOSED, INPUT_PULLUP);
  pinMode(PIN_BRAKE_ON, INPUT_PULLUP);

  // OBD ELM327 UART (optional during bench test)
  OBD.begin(38400, SERIAL_8N1, 16, 17);

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("WiFi connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println(" WiFi OK");

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  reconnectMQTT();
}

void loop() {
  if (!mqtt.connected()) reconnectMQTT();
  mqtt.loop();

  // Safety auto-stop after 60 seconds
  if (engineRunningFlag && autoStopMillis > 0 && millis() >= autoStopMillis) {
    pulseRelay(RELAY_STOP, 800);
    pulseRelay(RELAY_AC_OFF);
    engineRunningFlag = false;
    autoStopMillis = 0;
    mqtt.publish(STATE_TOPIC, "{\"reply\":\"Hardware safety auto-stop: engine stopped after 60s.\"}");
  }

  // Placeholder: read ELM327 OBD-II telemetry every 5 seconds
  // In real install, request RPM, coolant temp, control module voltage, fuel level.
  static unsigned long lastOBD = 0;
  if (millis() - lastOBD > 5000) {
    lastOBD = millis();

    // Bench-test values until ELM327 parser is connected
    float fuel = 65.0;
    float battery = engineRunningFlag ? 14.1 : 12.6;
    float temp = engineRunningFlag ? 55.0 : 35.0;
    int rpm = engineRunningFlag ? 850 : 0;
    String fault = "NONE";

    publishOBD(fuel, battery, temp, rpm, fault);
  }
}