# Car AI - Universal Any-Car Remote System
**Final Demo Script & Presentation Sheet (Business Edition)**  
**Installer:** Engr Jo-Blvck Auto Care — 07035249778 (Call / WhatsApp)  
**Live App:** https://pullxz.github.io/car-ai/  
**OBD Sim:** https://pullxz.github.io/car-ai/obd-bridge.html  

---

## 1. 30-Second Project Pitch
"I built a Universal AI Car Remote System for old cars, modern cars, and EVs. Users control their car by voice or text: start/stop, lock/unlock, AC, fuel, battery, and fault status. It uses private PIN security, 60-second default auto-stop with 20-minute max safety cap, and zero wire cutting. Old cars use an aftermarket remote starter + OBD-II dongle; modern cars use built-in connected systems. Built for ₦0 as a complete software + hardware-ready package."

---

## 2. 2-Minute Live Demo Script (One Phone, Sim: ON)
1. Open `https://pullxz.github.io/car-ai/` in Chrome.
2. Tap **⚙️ Setup** (first time) → enter Name `Musa`, Room `musa_car`, Private PIN `2580` → **Save & Connect**.
3. Tap **⚙️ Setup** again → show returning view: only Name, Room, Save & Connect, and **🔐 Change / Reset PIN**. Change Name and Save → works with **no PIN error**.
4. Tap **🔐 Change / Reset PIN** → show `Current PIN`, `New Private PIN`, `Confirm PIN Change`.
   - Show bottom box: `⚠️ Forgot your PIN? Only Engr Jo-Blvck Auto Care can reset it for you.`
   - Tap **📞 Get In Touch** → reveals **07035249778 - Call / WhatsApp: 07035249778**.
   - Do not reveal private mechanic code publicly; just explain: *"Only the mechanic has the private reset code."*
5. In chat, type `pin 2580` → chat shows `pin ****`, badge turns **PIN: OK ✅**.
6. `start car` without unlock → blocked (doors locked).
7. `unlock doors` → `start car` → starts with **AutoStop: ON (60s)**.
8. `auto stop 10 minutes` → status strip updates **AutoStop: ON (10m)**.
9. `auto stop 40 minutes` → caps to **20m** with warning.
10. `cancel auto stop` → **AutoStop: OFF (20m cap)** (service mode).
11. `auto stop on` → restores **ON (60s)**.
12. `open hood` (after stop) → `start car` blocked (hood open).
13. `release brake` → `start car` blocked (brake off).
14. `emergency stop` → Engine OFF, AC OFF, Doors LOCKED, Brake ON, AutoStop reset 60s.
15. `preset ev` → labels switch to POWER, BATTERY %, RANGE km.
16. `save car Corolla 2010 petrol auto obd` → `list cars` → `load car Corolla`.
17. Open `obd-bridge.html` tab → tap **Rev 2500 RPM** / **P0300 MISFIRE** → main app updates live to `OBD_BRIDGE`.

---

## 3. Hardware Setup Explanation (WiFiManager)
- `esp32_bridge.ino` has **no hardcoded WiFi**.
- First power on → creates WiFi **`CarAI-Setup`**.
- Connect phone → captive portal opens → enter House WiFi + password + Private Car Room Key → saved in flash.
- Reboot → auto-connects to House WiFi.
- Serial command `WIFI_SETUP` reopens portal later.
- Relay pulses are dry-contact only to aftermarket remote starter / central lock module. No factory wires cut.

---

## 4. Architecture
```text
[Customer Phone: Voice/Text AI]
        │ MQTT over Internet (WSS)
        ▼
[ESP32 Bridge (Car) + ELM327 OBD-II read-only]
        │
        ├── Old Car ──► Aftermarket Remote Starter relays (dry contact)
        └── Modern Car ─► Built-in OEM API / CAN / Bluetooth bridge