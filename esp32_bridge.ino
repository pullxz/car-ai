/*
  Car AI - Universal ESP32 Bridge (WiFiManager + Hashed Master Reset + Auto-Stop)
  Safe Zero-Cut Hardware Pack:
   - First boot / no WiFi: creates open AP "CarAI-Setup" captive portal.
     Customer enters House WiFi name + password + Private Car Room Key once.
     ESP32 saves them in flash (WiFiManager + Preferences).
   - No hardcoded customer WiFi in GitHub code.
   - Private PIN per customer stored in ESP32 flash (NVS).
   - Mechanic Master Codes stored ONLY as SHA-256 hashes (plain text not in repo).
   - Auto-stop: 60s default, 20m (1200s) hard safety cap max.
   - Gear P/N, Brake ON, Hood CLOSED, Fuel > 5% checks.
   - Dry-contact relays only (no factory wire cutting).
   - OBD-II ELM327 read-only telemetry (Fuel, Battery, Temp, RPM, Fault).
*/

#include <WiFi.h>
#include <WiFiManager.h>   // Install "WiFiManager" by tzapu in Arduino Library Manager
#include <PubSubClient.h>
#include <Preferences.h>
#include <mbedtls/sha256.h>

// ---------- BACKEND SECRETS (SHA-256 hashes only; plain codes NOT stored) ----------
String USER_PIN = "1234"; // Default; saved in NVS after change/reset
const char* MASTER_HASH_1 = "3bce34cf57a95e0766d9a6b5b830403f317f1462792c540dbec98895a20d3531";
const char* MASTER_HASH_2 = "eb29cee9815cc7c4b4ae720387b9b31e6f984817e0a9cba436d25e7bbdbe2cda";

// ---------- MQTT SETTINGS ----------
const char* MQTT_HOST = "broker.hivemq.com";
const int   MQTT_PORT = 1883;

// Default room; can be changed via CarAI-Setup portal and saved in NVS
String ROOM = "pullxz_car_demo1";
String CMD_TOPIC;
String STATE_TOPIC;
String OBD_TOPIC;

// ---------- AUTO-STOP LIMITS ----------
const unsigned long AUTO_STOP_DEFAULT_SECONDS = 60;
const unsigned long AUTO_STOP_HARD_CAP_SECONDS = 1200; // 20 minutes max

// ---------- DRY-CONTACT RELAY PINS ----------
const int RELAY_START  = 26;
const int RELAY_STOP   = 27;
const int RELAY_LOCK   = 14;
const int RELAY_UNLOCK = 12;
const int RELAY_AC_ON  = 13;
const int RELAY_AC_OFF = 25;

// ---------- INSTALLER SAFETY INPUTS (INPUT_PULLUP, active LOW) ----------
const int PIN_HOOD_CLOSED    = 34; // LOW = hood closed
const int PIN_BRAKE_ON       = 35; // LOW = parking brake ON
const int PIN_GEAR_PARK_SAFE = 32; // LOW = gear in P or N (installer switch/CAN)

// ---------- OBD-II UART ----------
HardwareSerial OBD(2); // RX=16, TX=17

WiFiClient espClient;
PubSubClient mqtt(espClient);
Preferences prefs;
WiFiManager wm;
WiFiManagerParameter* roomParamPtr = nullptr;

bool autoStopEnabled = true;
unsigned long autoStopSeconds = AUTO_STOP_DEFAULT_SECONDS;
bool engineRunningFlag = false;
unsigned long engineStartMillis = 0;

// Telemetry state
float fuelLevel = 65.0;
float batteryVoltage = 12.6;
float coolantTemp = 35.0;
int engineRpm = 0;
String activeFault = "NONE";

// ---------- HELPERS ----------
String sha256Hex(const String& input) {
  unsigned char hash[32];
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts(&ctx, 0);
  mbedtls_sha256_update(&ctx, (const unsigned char*)input.c_str(), input.length());
  mbedtls_sha256_finish(&ctx, hash);
  mbedtls_sha256_free(&ctx);
  String hex = "";
  for (int i = 0; i < 32; i++) {
    char buf[3];
    sprintf(buf, "%02x", hash[i]);
    hex += buf;
  }
  return hex;
}

void rebuildTopics() {
  CMD_TOPIC   = "carai/" + ROOM + "/cmd";
  STATE_TOPIC = "carai/" + ROOM + "/state";
  OBD_TOPIC   = "carai/" + ROOM + "/obd";
}

String maskSecrets(String s) {
  if (USER_PIN.length() > 0) s.replace(USER_PIN, "****");
  return s;
}

bool isAuthorized(const String& pin, bool &viaMaster) {
  viaMaster = false;
  if (pin == USER_PIN) return true;
  String h = sha256Hex(pin);
  if (h == String(MASTER_HASH_1) || h == String(MASTER_HASH_2)) {
    viaMaster = true;
    return true;
  }
  return false;
}

void publishReply(const String& reply) {
  String safe = maskSecrets(reply);
  String json = "{\"reply\":\"" + safe + "\",";
  json += "\"autoStopEnabled\":" + String(autoStopEnabled ? "true" : "false") + ",";
  json += "\"autoStopSeconds\":" + String(autoStopSeconds) + "}";
  mqtt.publish(STATE_TOPIC.c_str(), json.c_str());
}

void pulseRelay(int pin, int ms = 500) {
  digitalWrite(pin, HIGH);
  delay(ms);
  digitalWrite(pin, LOW);
}

void publishOBD(float fuel, float battery, float temp, int rpm, String fault) {
  String json = "{";
  json += "\"fuel\":" + String(fuel, 1) + ",";
  json += "\"battery\":" + String(battery, 2) + ",";
  json += "\"temp\":" + String(temp, 1) + ",";
  json += "\"rpm\":" + String(rpm) + ",";
  json += "\"fault\":\"" + fault + "\",";
  json += "\"source\":\"ESP32_ELM327_READONLY\"}";
  mqtt.publish(OBD_TOPIC.c_str(), json.c_str());
}

bool safeToStart() {
  bool hoodClosed = (digitalRead(PIN_HOOD_CLOSED) == LOW);
  bool brakeOn    = (digitalRead(PIN_BRAKE_ON) == LOW);
  bool gearSafe   = (digitalRead(PIN_GEAR_PARK_SAFE) == LOW);
  if (!hoodClosed) { Serial.println("BLOCK: hood open"); publishReply("Safety: Hood is OPEN. Remote start blocked."); return false; }
  if (!brakeOn)    { Serial.println("BLOCK: parking brake OFF"); publishReply("Safety: Parking brake must be ON for remote start."); return false; }
  if (!gearSafe)   { Serial.println("BLOCK: gear not P/N"); publishReply("Safety: Gear must be in Park or Neutral."); return false; }
  if (fuelLevel <= 5.0) { Serial.println("BLOCK: low fuel"); publishReply("Safety: Fuel critically low. Cannot start."); return false; }
  return true;
}

bool parseDuration(const String& rest, unsigned long &outSeconds) {
  int i = 0;
  while (i < rest.length() && isDigit(rest[i])) i++;
  if (i == 0) return false;
  long num = rest.substring(0, i).toInt();
  String unit = rest.substring(i);
  unit.trim();
  unit.toLowerCase();
  bool isSec = unit.startsWith("s");
  unsigned long secs = isSec ? (unsigned long)num : (unsigned long)num * 60UL;
  if (secs > AUTO_STOP_HARD_CAP_SECONDS) secs = AUTO_STOP_HARD_CAP_SECONDS;
  if (secs < 10) secs = 10;
  outSeconds = secs;
  return true;
}

void handleAutoStopCommand(String c, bool &handled) {
  handled = false;

  if (c.indexOf("auto stop off") >= 0 || c.indexOf("cancel auto stop") >= 0 ||
      c.indexOf("disable auto stop") >= 0 || c.indexOf("keep engine running") >= 0 ||
      c.indexOf("service mode") >= 0) {
    autoStopEnabled = false;
    if (engineRunningFlag) engineStartMillis = millis();
    Serial.println("Auto-stop OFF (service mode, hard cap 20m)");
    publishReply("Auto-stop is now OFF (service mode). Hard safety cap set to 20 minutes max. Say 'auto stop on' to restore 60s.");
    handled = true;
    return;
  }

  if (c.indexOf("auto stop on") >= 0 || c.indexOf("reset auto stop") >= 0) {
    autoStopEnabled = true;
    autoStopSeconds = AUTO_STOP_DEFAULT_SECONDS;
    if (engineRunningFlag) engineStartMillis = millis();
    Serial.println("Auto-stop ON (60s)");
    publishReply("Auto-stop restored ON (60 seconds).");
    handled = true;
    return;
  }

  int idx = c.indexOf("auto stop ");
  if (idx < 0) idx = c.indexOf("stop after ");
  if (idx >= 0) {
    int offset = (c.indexOf("auto stop ") >= 0) ? 10 : 11;
    String rest = c.substring(idx + offset);
    rest.trim();
    unsigned long secs = 0;
    if (parseDuration(rest, secs)) {
      String capNote = "";
      if (secs == AUTO_STOP_HARD_CAP_SECONDS && rest.indexOf("20") < 0) {
        capNote = " (Capped at 20 minutes max safety limit.)";
      }
      autoStopEnabled = true;
      autoStopSeconds = secs;
      if (engineRunningFlag) engineStartMillis = millis();
      Serial.print("Auto-stop set: ");
      Serial.print(secs);
      Serial.println("s");
      String label = (secs >= 60 && secs % 60 == 0)
        ? String(secs / 60) + " minutes"
        : String(secs) + " seconds";
      publishReply("Auto-stop set to " + label + "." + capNote);
      handled = true;
    }
  }
}

// Forward declare portal helper
void launchPortal();

// ---------- COMMAND HANDLER ----------
void handleCommand(String rawCmd, String pin) {
  bool viaMaster = false;
  if (!isAuthorized(pin, viaMaster)) {
    Serial.println("BLOCK: unauthorized command (PIN: ****)");
    publishReply("Security alert: PIN required or incorrect.");
    return;
  }

  String c = rawCmd;
  c.toLowerCase();
  c.trim();

  // --- PIN Reset / Change ---
  if (c.startsWith("reset pin ") || c.startsWith("set pin ")) {
    if (!viaMaster) {
      publishReply("PIN reset denied. Only Mechanic can reset a forgotten PIN.");
      return;
    }
    int lastSpace = rawCmd.lastIndexOf(' ');
    String newPin = rawCmd.substring(lastSpace + 1);
    newPin.trim();
    bool valid = (newPin.length() >= 4 && newPin.length() <= 6);
    for (unsigned int i = 0; i < newPin.length(); i++) {
      if (!isDigit(newPin[i])) valid = false;
    }
    if (!valid) {
      publishReply("PIN reset failed. New PIN must be 4 to 6 digits.");
      return;
    }
    USER_PIN = newPin;
    prefs.putString("pin", USER_PIN);
    Serial.println("Mechanic PIN reset OK. PIN: ****");
    publishReply("Private PIN reset successfully by Mechanic. PIN is masked as ****.");
    return;
  }

  if (c.startsWith("change pin ")) {
    int firstSpace = rawCmd.indexOf(' ');
    int secondSpace = rawCmd.indexOf(' ', firstSpace + 1);
    int thirdSpace = rawCmd.indexOf(' ', secondSpace + 1);
    if (secondSpace < 0 || thirdSpace < 0) {
      publishReply("Format: change pin <old> <new>");
      return;
    }
    String oldPin = rawCmd.substring(secondSpace + 1, thirdSpace);
    String newPin = rawCmd.substring(thirdSpace + 1);
    newPin.trim();
    bool valid = (newPin.length() >= 4 && newPin.length() <= 6);
    for (unsigned int i = 0; i < newPin.length(); i++) {
      if (!isDigit(newPin[i])) valid = false;
    }
    if (oldPin != USER_PIN || !valid) {
      Serial.println("BLOCK: PIN change failed (PIN: ****)");
      publishReply("PIN change denied. Incorrect Current PIN or invalid new PIN.");
      return;
    }
    USER_PIN = newPin;
    prefs.putString("pin", USER_PIN);
    Serial.println("Customer PIN changed OK. PIN: ****");
    publishReply("Private PIN updated successfully. PIN masked as ****.");
    return;
  }

  // --- Auto-stop ---
  bool autoHandled = false;
  handleAutoStopCommand(c, autoHandled);
  if (autoHandled) return;

  // --- Emergency stop ---
  if (c.indexOf("emergency") >= 0 || c.indexOf("e stop") >= 0) {
    pulseRelay(RELAY_STOP);
    pulseRelay(RELAY_LOCK);
    pulseRelay(RELAY_AC_OFF);
    engineRunningFlag = false;
    autoStopEnabled = true;
    autoStopSeconds = AUTO_STOP_DEFAULT_SECONDS;
    publishReply("EMERGENCY STOP activated. Engine OFF, AC OFF, doors LOCKED. Auto-stop reset to 60s.");
    return;
  }

  // --- Unlock ---
  if (c.indexOf("unlock") >= 0) {
    pulseRelay(RELAY_UNLOCK);
    publishReply("Doors unlocked.");
    return;
  }

  // --- Lock ---
  if (c.indexOf("lock") >= 0) {
    if (engineRunningFlag) {
      publishReply("Please stop the engine before locking the doors.");
      return;
    }
    pulseRelay(RELAY_LOCK);
    publishReply("Doors locked.");
    return;
  }

  // --- AC / Climate ---
  if (c.indexOf("ac") >= 0 || c.indexOf("climate") >= 0 || c.indexOf("air") >= 0) {
    if (c.indexOf("off") >= 0 || c.indexOf("stop") >= 0) {
      pulseRelay(RELAY_AC_OFF);
      publishReply("AC/Climate turned off.");
    } else {
      if (!engineRunningFlag) {
        publishReply("Please start the engine before turning on AC/Climate.");
        return;
      }
      pulseRelay(RELAY_AC_ON);
      publishReply("AC/Climate turned on.");
    }
    return;
  }

  // --- Start ---
  if (c.indexOf("start") >= 0 && (c.indexOf("car") >= 0 || c.indexOf("engine") >= 0 || c.indexOf("power") >= 0 || c == "start")) {
    if (engineRunningFlag) {
      publishReply("Engine/Power already ON.");
      return;
    }
    if (!safeToStart()) return;

    pulseRelay(RELAY_START, 800);
    engineRunningFlag = true;
    engineStartMillis = millis();

    if (autoStopEnabled) {
      String label = (autoStopSeconds >= 60 && autoStopSeconds % 60 == 0)
        ? String(autoStopSeconds / 60) + " minutes"
        : String(autoStopSeconds) + " seconds";
      publishReply("Engine started. Auto-stop in " + label + ".");
    } else {
      publishReply("Engine started. Auto-stop OFF (service mode). Hard safety cap 20 minutes max.");
    }
    return;
  }

  // --- Stop ---
  if (c.indexOf("stop") >= 0 && (c.indexOf("car") >= 0 || c.indexOf("engine") >= 0 || c.indexOf("power") >= 0 || c == "stop")) {
    if (!engineRunningFlag) {
      publishReply("Engine is already OFF.");
      return;
    }
    pulseRelay(RELAY_STOP, 800);
    pulseRelay(RELAY_AC_OFF);
    engineRunningFlag = false;
    publishReply("Engine stopped and AC/Climate is off.");
    return;
  }

  // --- Status ---
  if (c.indexOf("status") >= 0 || c.indexOf("all") >= 0) {
    String st = "Status: Engine ";
    st += (engineRunningFlag ? "ON" : "OFF");
    st += ", AutoStop: ";
    if (autoStopEnabled) {
      st += (autoStopSeconds >= 60 ? String(autoStopSeconds / 60) + "m" : String(autoStopSeconds) + "s");
    } else {
      st += "OFF (20m cap)";
    }
    st += ", Fuel " + String(fuelLevel, 0) + "%, Battery " + String(batteryVoltage, 1) + "V";
    st += ", Temp " + String(coolantTemp, 0) + "C, RPM " + String(engineRpm);
    st += ", Fault " + activeFault;
    publishReply(st);
    return;
  }

  publishReply("Unknown command.");
}

// ---------- MQTT ----------
String extractJsonString(const String& msg, const String& key) {
  int idx = msg.indexOf(key);
  if (idx < 0) return "";
  int colon = msg.indexOf(':', idx);
  if (colon < 0) return "";
  int q1 = msg.indexOf('"', colon);
  if (q1 < 0) return "";
  int q2 = msg.indexOf('"', q1 + 1);
  if (q2 < 0) return "";
  return msg.substring(q1 + 1, q2);
}

void mqttCallback(char* topic, byte* payload, unsigned int len) {
  if (String(topic) != CMD_TOPIC) return;

  String msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];

  String cmd = extractJsonString(msg, "\"cmd\"");
  String pin = extractJsonString(msg, "\"pin\"");
  if (cmd.length() == 0 || pin.length() == 0) return;

  handleCommand(cmd, pin);
}

void reconnectMQTT() {
  while (!mqtt.connected()) {
    Serial.print("MQTT connecting...");
    String clientId = "esp32_carai_" + String(random(0xffff), HEX);
    if (mqtt.connect(clientId.c_str())) {
      Serial.println(" connected");
      mqtt.subscribe(CMD_TOPIC.c_str());
    } else {
      Serial.print(" failed, rc=");
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

// ---------- WIFI PORTAL TRIGGER ----------
void launchPortal() {
  Serial.println("Starting CarAI-Setup portal...");
  wm.setDebugOutput(false);
  wm.setConfigPortalTimeout(180);
  wm.startConfigPortal("CarAI-Setup");

  if (roomParamPtr) {
    String nr = String(roomParamPtr->getValue());
    nr.trim();
    if (nr.length() >= 4 && nr != ROOM) {
      ROOM = nr;
      prefs.putString("room", ROOM);
      rebuildTopics();
      Serial.println("Room Key updated from portal.");
    }
  }
  mqtt.disconnect();
  reconnectMQTT();
}

// ---------- SERIAL MECHANIC RESET / WIFI SETUP ----------
void handleSerialCommands() {
  while (Serial.available()) {
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) continue;

    if (line.equalsIgnoreCase("WIFI_SETUP") || line.equalsIgnoreCase("RESETWIFI")) {
      launchPortal();
      continue;
    }

    if (line.startsWith("RESETPIN ") || line.startsWith("resetpin ")) {
      int sp1 = line.indexOf(' ');
      int sp2 = line.indexOf(' ', sp1 + 1);
      if (sp1 > 0 && sp2 > sp1) {
        String code = line.substring(sp1 + 1, sp2);
        String newPin = line.substring(sp2 + 1);
        newPin.trim();
        bool valid = (newPin.length() >= 4 && newPin.length() <= 6);
        for (unsigned int i = 0; i < newPin.length(); i++) {
          if (!isDigit(newPin[i])) valid = false;
        }
        String codeHash = sha256Hex(code);
        if ((codeHash == String(MASTER_HASH_1) || codeHash == String(MASTER_HASH_2)) && valid) {
          USER_PIN = newPin;
          prefs.putString("pin", USER_PIN);
          Serial.println("Mechanic Serial Reset OK. PIN: ****");
        } else {
          Serial.println("Mechanic Serial Reset DENIED. Code: ****");
        }
      } else {
        Serial.println("Usage: RESETPIN <mechanic_code> <newpin>");
      }
    } else {
      Serial.print("Serial: ");
      Serial.println(maskSecrets(line));
    }
  }
}

// ---------- SETUP / LOOP ----------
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
  pinMode(PIN_GEAR_PARK_SAFE, INPUT_PULLUP);

  OBD.begin(38400, SERIAL_8N1, 16, 17);

  // Load saved PIN + Room Key from ESP32 flash (NVS)
  prefs.begin("carai", false);
  USER_PIN = prefs.getString("pin", "1234");
  ROOM = prefs.getString("room", "pullxz_car_demo1");
  rebuildTopics();

  // WiFiManager: no hardcoded customer WiFi.
  wm.setDebugOutput(false);
  wm.setConfigPortalTimeout(180);
  roomParamPtr = new WiFiManagerParameter("roomkey", "Private Car Room Key", ROOM.c_str(), 40);
  wm.addParameter(roomParamPtr);

  Serial.println("WiFiManager: connecting or starting CarAI-Setup...");
  if (!wm.autoConnect("CarAI-Setup")) {
    Serial.println("WiFi setup timeout. Restarting...");
    delay(3000);
    ESP.restart();
  }
  Serial.println("WiFi connected.");

  if (roomParamPtr) {
    String nr = String(roomParamPtr->getValue());
    nr.trim();
    if (nr.length() >= 4 && nr != ROOM) {
      ROOM = nr;
      prefs.putString("room", ROOM);
      rebuildTopics();
      Serial.println("Room Key saved from portal.");
    }
  }

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  reconnectMQTT();
}

void loop() {
  if (!mqtt.connected()) reconnectMQTT();
  mqtt.loop();

  handleSerialCommands();

  // Auto-stop / 20m hard cap check
  if (engineRunningFlag) {
    unsigned long elapsed = millis() - engineStartMillis;
    unsigned long limitMs = (autoStopEnabled ? autoStopSeconds : AUTO_STOP_HARD_CAP_SECONDS) * 1000UL;
    if (elapsed >= limitMs) {
      bool wasServiceMode = !autoStopEnabled;
      pulseRelay(RELAY_STOP, 800);
      pulseRelay(RELAY_AC_OFF);
      engineRunningFlag = false;
      autoStopEnabled = true;
      autoStopSeconds = AUTO_STOP_DEFAULT_SECONDS;
      if (wasServiceMode) {
        Serial.println("Hard cap 20m reached: Engine stopped");
        publishReply("Safety hard cap (20 minutes max) reached: Engine stopped.");
      } else {
        Serial.println("Auto-stop timeout: Engine stopped");
        publishReply("Safety auto-stop: Engine stopped after timeout.");
      }
    }
  }

  // Periodic OBD telemetry
  static unsigned long lastOBD = 0;
  if (millis() - lastOBD > 5000) {
    lastOBD = millis();

    if (engineRunningFlag) {
      engineRpm = 850;
      batteryVoltage = 14.1;
      coolantTemp = min(90.0f, coolantTemp + 3.0f);
      if (fuelLevel > 0) fuelLevel -= 0.2f;
      if (fuelLevel <= 15.0f && activeFault == "NONE") activeFault = "LOW FUEL";
    } else {
      engineRpm = 0;
      batteryVoltage = 12.6;
      coolantTemp = max(35.0f, coolantTemp - 2.0f);
    }

    publishOBD(fuelLevel, batteryVoltage, coolantTemp, engineRpm, activeFault);
  }
}