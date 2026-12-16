# Car AI - Universal Any-Car Remote System
**Final Demo Script & Engineering Presentation Sheet**
**Student:** Mechanical Engineering Student, Nigeria  
**Live App:** https://pullxz.github.io/car-ai/  
**OBD Simulator:** https://pullxz.github.io/car-ai/obd-bridge.html  

---

## 1. Project Goal (Say this in 15 seconds)
"I built an AI car assistant that can remotely control and monitor any car using voice or text — start/stop engine, lock/unlock doors, turn AC on/off, and read fuel, battery, temperature, RPM, and fault codes. It uses zero wire cutting, PIN security, and safety interlocks. It supports both old cars with aftermarket starter + OBD-II, and modern connected/EV cars."

---

## 2. 2-Minute Live Demo Script (One Phone, Sim: ON)

1. Open https://pullxz.github.io/car-ai/ in Chrome.
2. Point to top strip: Car name, Gear, Brake, Transmission, Adapter, PIN: LOCKED.
3. Say/type: `start car` → **BLOCKED by PIN**. Shows security.
4. Type: `pin 1234` → **PIN: OK ✅**
5. Type: `start car` → **BLOCKED** because Doors LOCKED.
6. Type: `unlock doors` → `start car` → **Engine ON**, RPM 850, Battery 14.1V, 60s auto-stop warning.
7. Type: `turn on AC` → AC ON.
8. Type: `open hood` → blocked while engine ON.
9. Type: `stop car` → Engine OFF, AC OFF.
10. Type: `open hood` → then `unlock doors`, `start car` → **BLOCKED: Hood OPEN**.
11. Type: `close hood` → `start car` → works again.
12. Type: `release brake` → `stop car` → `start car` → **BLOCKED: Brake OFF**.
13. Type: `apply brake` → `start car` → works.
14. Type: `emergency stop` → Engine OFF, AC OFF, Doors LOCKED, Brake ON.
15. Type: `audit` → shows blocked events and history.
16. Type: `payload` → shows JSON hardware command for ESP32/aftermarket or OEM API.
17. Type: `preset ev` → labels change to POWER, BATTERY %, PACK °C, RANGE km.
18. Type: `preset old` / `preset modern` → adapter changes.
19. Type: `save car Corolla 2010 petrol auto obd` → `list cars` → `load car Corolla`.
20. Open https://pullxz.github.io/car-ai/obd-bridge.html → tap **Rev 2500 RPM** / **P0300 MISFIRE** → return to app: Bridge changes to **OBD_BRIDGE**, RPM/Temp/Fault update live.

---

## 3. Architecture (Simple Diagram)

```text
[Phone Controller: Voice/Text AI]
        │  MQTT over Internet (HTTPS/WSS)
        ▼
[Car Unit Phone OR ESP32 Bridge]
        │
        ├── Old Car ──► Aftermarket Remote Starter (dry-contact relays) + ELM327 OBD-II (read-only)
        └── Modern Car ─► Built-in Connected OEM API / Bluetooth-CAN Bridge
