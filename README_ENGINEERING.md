# Car AI - Universal Any-Car Remote System

## 1. What this project is
A universal AI car assistant that can remotely control and monitor any car:
- Voice / text commands: start/stop car, lock/unlock doors, AC on/off, fuel/battery/fault status
- Works with:
  - **Old cars (1996–2012)**: aftermarket remote starter + central lock module + OBD-II read-only dongle
  - **Modern cars (2015+ / EV / Hybrid)**: built-in connected car system / OEM API or Bluetooth-CAN bridge
- **Safe & legal**: no factory wires cut, no engine hacking, no immobilizer bypass by us. Real installation must be done by a qualified auto-electrician.

## 2. Live demo (Zero-Naira Road)
- Main app: https://pullxz.github.io/car-ai/
- OBD-II Simulator: https://pullxz.github.io/car-ai/obd-bridge.html
- Single phone Sim: ON mode works offline/online with virtual car
- Two-device remote: one phone in **CAR UNIT 🚙** mode, one in **Controller** mode over MQTT
- Default PIN: `1234`
- Safety auto-stop: 60 seconds
- Supported adapters: `SIMULATOR`, `OBD_GENERIC`, `AFTERMARKET_OLD_CAR`, `MODERN_CONNECTED`

## 3. Zero-Naira In-Car Borrowed Phone Test (when second phone is available)
1. Borrow mum’s/friend’s phone. Open https://pullxz.github.io/car-ai/
2. Tap top button to switch to **CAR UNIT 🚙**.
3. Place that phone inside a parked car cabin (engine OFF, gear P, parking brake ON) — purely as a cabin remote-link test.
4. From your own phone (Controller, Sim: OFF, PIN 1234), send commands.
5. Result: proves house-to-actual-car-cabin internet link with zero wires and zero money.

## 4. Real Road - Old Car Installation (professional only)
Parts needed later (low-cost / aftermarket):
- ELM327 OBD-II dongle (read-only telemetry: fuel, battery, temp, RPM, fault codes)
- Aftermarket remote starter module + central lock interface (pro-installed, no factory wire cutting; uses proper harness/T-harness and immobilizer interface if required)
- ESP32 dev board + 6-channel relay module (dry-contact outputs ONLY to aftermarket remote starter / spare fob dry contacts)
- Optional hood switch + parking brake signal inputs for extra safety

Firmware: `esp32_bridge.ino`
Wiring rule: ESP32 relays connect ONLY to the aftermarket module’s trigger inputs, never directly to factory wiring.

## 5. Real Road - Modern Connected Car (no aftermarket starter)
If the car already has built-in remote start / connected app:
- Use owner-authorized OEM API or Bluetooth/CAN bridge
- Config contract: `modern_car_adapter.json`
- No aftermarket starter needed
- EV/Hybrid: labels automatically switch to POWER / BATTERY % / RANGE km

## 6. Safety interlocks implemented
- PIN required (`1234`)
- Gear must be P (or N) for remote start
- Parking brake must be ON
- Hood must be CLOSED
- Manual transmission blocked unless neutral safety switch is fitted
- 60-second auto-stop timeout
- Emergency stop: Engine OFF + AC OFF + Doors LOCKED + Brake ON
- Audit log of blocked events

## 7. Project phases completed
- Phase 1: HTML voice/text AI demo
- Phase 2: Internet MQTT remote control
- Phase 2.5: PIN, auto-stop, diagnostics, emergency stop
- Phase 2.7: Single-phone simulator + safety interlocks
- Phase 3: OBD-II telemetry bridge + Universal Garage (old/modern/EV/manual presets + saved cars)
- Phase 3.1: Complete hardware code pack (`esp32_bridge.ino`, `modern_car_adapter.json`, this README)

## 8. Limitations & honest notes
- The web app alone cannot physically start a real engine without hardware.
- Standard OBD-II is read-only; control requires aftermarket remote starter (old car) or built-in/OEM connected system (modern car).
- Manual transmission remote start is unsafe without neutral-safety hardware.
- Real car testing must follow local laws and father/owner permission.