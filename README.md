# Car AI - Universal Any-Car Remote System (Business Edition)

**Installer / Mechanic:** Engr Jo-Blvck Auto Care  
**Contact (Call / WhatsApp):** 07035249778  

**Live App:** https://pullxz.github.io/car-ai/  
**OBD Simulator:** https://pullxz.github.io/car-ai/obd-bridge.html  

---

## 1. Project Goal
A universal AI car assistant that remotely controls and monitors any car using voice or text:
- Start/Stop Engine/Power
- Lock/Unlock Doors
- AC/Climate ON/OFF
- Fuel, Battery, Temperature, RPM, Fault status
- Safe & legal: no factory wire cutting, no hacking, PIN security, 60s/20m safety auto-stop, hood/brake/gear safety checks.

Supports:
- **Old cars (1996–2012):** Aftermarket remote starter + central lock module + ELM327 OBD-II read-only.
- **Modern cars / EV / Hybrid:** Built-in connected system/OEM API or CAN/Bluetooth bridge.
- **Zero-Naira Demo:** Single-phone simulator (`Sim: ON`), OBD bridge simulator, multi-car garage.

---

## 2. Business Edition Features
1. **Customer Setup (first time):**
   - Enter Name, Private Car Room Key, and Private PIN (4–6 digits, password box ●●●●).
2. **Returning Customer Setup:**
   - Can change Name and Room Key freely with **Save & Connect** (PIN stays unchanged).
   - Small button **🔐 Change / Reset PIN** opens PIN fields:
     - `Current PIN`
     - `New Private PIN`
     - `Confirm PIN Change`
3. **PIN Privacy:**
   - PIN is masked as `pin ****` in chat, never spoken aloud.
   - Website never displays or mentions any Mechanic/Master Code.
4. **Mechanic Reset (Business Service):**
   - Customer who forgets PIN sees:
     `⚠️ Forgot your PIN? Only Engr Jo-Blvck Auto Care can reset it for you.`
     with button **📞 Get In Touch** revealing **07035249778 - Call / WhatsApp: 07035249778**.
   - Only the installer knows the private reset code used inside `Current PIN` / backend.
5. **Auto-Stop Safety:**
   - Default remote start auto-stop = **60 seconds**.
   - Customer can say `auto stop 10 minutes` (max 20 minutes cap).
   - `cancel auto stop` / `service mode` = 60s off, but **20-minute hard safety cap still applies**.
   - `auto stop on` = restore 60s.
6. **Multi-Car Universal Garage:**
   - Presets: `old`, `obd`, `modern`, `ev`, `hybrid`, `manual`, `simulator`.
   - `save car [name] [year] [petrol/ev/hybrid] [auto/manual] [sim/obd/aftermarket/modern]`
   - `list cars`, `load car [name]`, `delete car [name]`.
7. **Diagnostics:**
   - `status`, `fuel`, `battery`, `temp`, `fault`, `audit`, `payload`, `report`.
   - `simulate fault`, `clear fault`, `emergency stop`.
8. **Out-of-scope AI replies:**
   - Friendly response if user asks unrelated questions: “Sorry, that is beyond my ability. I am a Car AI…”

---

## 3. Hardware Firmware (`esp32_bridge.ino`)
- **WiFiManager captive portal:** No hardcoded customer WiFi in GitHub code.
  - On first boot (or no saved WiFi), ESP32 creates WiFi **`CarAI-Setup`**.
  - Customer connects to `CarAI-Setup`; captive portal opens.
  - Enter House WiFi name + password + Private Car Room Key once.
  - ESP32 saves WiFi and Room Key in flash.
  - Later, connect Serial Monitor and type `WIFI_SETUP` to reopen portal.
- **Private PIN saved in ESP32 flash (NVS):**
  - Default `1234`, changed/reset via authorized command; persists after reboot.
- **Secret Mechanic Reset:**
  - Backend accepts mechanic code for reset/authorization; never printed in Serial/MQTT (masked `****`).
- **Auto-stop:** 60s default, 20m hard cap (1200s); service mode still capped at 20m.
- **Safety inputs:** Hood closed, Parking brake ON, Gear P/N, Fuel > 5%.
- **Dry-contact relays only:** Connect ONLY to aftermarket remote starter / central lock module trigger inputs. No factory wires cut.
- **OBD-II ELM327 read-only telemetry:** Fuel, Battery, Temp, RPM, Faults published every 5s.

---

## 4. How to Deploy to a Customer (Commercial Workflow)
1. **Hardware install (pro auto-electrician):**
   - Mount ESP32 + 6-channel relay module; connect relays ONLY to aftermarket remote starter / spare key-fob dry contacts.
   - Plug ELM327 OBD-II dongle into car's 16-pin port (read-only).
   - Flash `esp32_bridge.ino`.
2. **WiFi + Room setup:**
   - Power ESP32 → connect phone to `CarAI-Setup` → enter House WiFi + Room Key (e.g. `musa_car_2026`) → save.
3. **Customer phone:**
   - Open `https://pullxz.github.io/car-ai/` in Chrome.
   - Tap **⚙️ Setup** (first time): enter Customer Name, same Room Key, Private PIN → Save & Connect.
   - Add to Home Screen for app-like use.
4. **Daily use:**
   - Say `pin <private PIN>` then commands: `start car`, `unlock doors`, `turn on AC`, `status`.
5. **Forgot PIN:**
   - Customer calls **Engr Jo-Blvck Auto Care: 07035249778**.
   - Mechanic taps **🔐 Change / Reset PIN**, enters private mechanic reset code in `Current PIN`, sets new PIN. Service fee applies.

---

## 5. Safety Rules & Limitations
- Never cut factory ECU/immobilizer wires.
- Never bypass immobilizer yourself; use proper aftermarket module installed professionally.
- Remote start requires Automatic gear in P (or Manual with installed neutral safety switch), Parking brake ON, Hood CLOSED.
- OBD-II standard is read-only for old cars; control needs aftermarket starter or modern OEM system.
- Real car testing only with owner/father permission and local laws.
- Keep GitHub repo **Private** or move backend mechanic codes to a private server/hash for real commercial secrecy.

---

## 6. Repository Files
- `index.html` — Universal AI web controller, voice/text, simulator, garage, private PIN setup
- `obd-bridge.html` — OBD-II read-only telemetry simulator
- `esp32_bridge.ino` — ESP32 WiFiManager + relay + ELM327 firmware
- `modern_car_adapter.json` — Modern connected/EV/CAN adapter contract
- `README_ENGINEERING.md` — This engineering guide
- `DEMO_PRESENTATION.md` — Demo script & defense Q&A
