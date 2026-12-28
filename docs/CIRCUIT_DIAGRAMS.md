# Circuit Diagrams (Physical Prototype & Wokwi Simulation)

This project contains **two documented circuit configurations**:
1. **Physical 4-Finger BLE Prototype** (what is currently mounted on the glove and connected to the Android phone app).
2. **Wokwi Virtual Simulator (`DTIL P2`)** at https://wokwi.com/projects/479998504176048129 (5 potentiometers + MPU6050 IMU for virtual firmware testing).

---

## 1. Physical 4-Finger BLE Glove Circuit

**Firmware:** `firmware/beyond_words_ble/beyond_words_ble.ino`

```text
                       ESP32 DevKit (30-Pin, ADC1 Only)
                      ┌────────────────────────────────┐
   3.3V Rail ─────────┤ 3V3                        GND ├───────── Common GND
                      │                                │
  [Thumb Flex] ───────┼─▶ GPIO 36 (VP)   ┌──[10 kΩ]────┤
  [Index Flex] ───────┼─▶ GPIO 39 (VN)   ├──[10 kΩ]────┤
  [Middle Flex] ──────┼─▶ GPIO 34 (D34)  ├──[10 kΩ]────┤
  [Ring Flex] ────────┼─▶ GPIO 35 (D35)  └──[10 kΩ]────┤
  (Pinky Spare) ──────┼─  GPIO 32 (D32)                │
                      └────────────────────────────────┘
```

Each flex sensor has one leg tied to `3V3`, and its second leg joined at a soldered & taped node with one leg of a `10 kΩ` resistor (other leg to `GND`) and the signal wire going to the ESP32 ADC1 pin.

---

## 2. Wokwi Online Simulator Circuit (`DTIL P2`)

- **Simulator Link:** https://wokwi.com/projects/479998504176048129
- **Wokwi Files:** [simulation/wokwi/diagram.json](../simulation/wokwi/diagram.json) & [simulation/wokwi/sketch.ino](../simulation/wokwi/sketch.ino)

![Wokwi DTIL P2 Circuit Diagram](../assets/wokwi-circuit-screenshot.png)

### Exact Wokwi Wiring (from `diagram.json`)

| Wokwi Part ID | Type | Power (`VCC` / `GND`) | Signal / Bus Connections |
| :--- | :--- | :--- | :--- |
| `esp` | `board-esp32-devkit-c-v4` | — | USB Serial at `115200` baud |
| `thumb` | `wokwi-potentiometer` | `VCC -> esp:3V3`, `GND -> esp:GND.1` | `SIG -> esp:32` (`GPIO 32`) |
| `index` | `wokwi-potentiometer` | `VCC -> esp:3V3`, `GND -> esp:GND.1` | `SIG -> esp:33` (`GPIO 33`) |
| `middle` | `wokwi-potentiometer` | `VCC -> esp:3V3`, `GND -> esp:GND.1` | `SIG -> esp:34` (`GPIO 34`) |
| `ring` | `wokwi-potentiometer` | `VCC -> esp:3V3`, `GND -> esp:GND.1` | `SIG -> esp:35` (`GPIO 35`) |
| `pinky` | `wokwi-potentiometer` | `VCC -> esp:3V3`, `GND -> esp:GND.1` | `SIG -> esp:VP` (`GPIO 36`) |
| `mpu` | `wokwi-mpu6050` | `VCC -> esp:3V3`, `GND -> esp:GND.1` | `SDA -> esp:21`, `SCL -> esp:22` |

```text
                    Wokwi Virtual Circuit (DTIL P2)
                    ┌─────────────────────────────┐
   5x 3.3V Pots     │      ESP32 DevKit C v4      │
  ┌────────────┐    │                             │
  │ Pot 1 Thumb├────┼─▶ GPIO 32                   │
  │ Pot 2 Index├────┼─▶ GPIO 33       I2C GPIO 21 ├────▶ MPU6050 SDA
  │ Pot 3 Mid  ├────┼─▶ GPIO 34       I2C GPIO 22 ├────▶ MPU6050 SCL
  │ Pot 4 Ring ├────┼─▶ GPIO 35                   │      (Addr 0x68)
  │ Pot 5 Pinky├────┼─▶ VP (GPIO 36)              │
  └────────────┘    └─────────────────────────────┘
```

---

## 3. Pin Comparison: Physical Glove vs. Wokwi Simulation

Keep this table handy so you never mix up pin assignments between the virtual simulation and the soldered glove:

| Finger | Physical BLE Glove (`beyond_words_ble.ino`) | Wokwi Virtual Test (`sketch.ino`) |
| :--- | :---: | :---: |
| **Thumb** | `GPIO 36 (VP)` | `GPIO 32` |
| **Index** | `GPIO 39 (VN)` | `GPIO 33` |
| **Middle** | `GPIO 34` | `GPIO 34` |
| **Ring** | `GPIO 35` | `GPIO 35` |
| **Pinky** | `GPIO 32` *(reserved, not mounted)* | `GPIO 36 (VP)` |
| **MPU6050 IMU** | *Skipped in 4-finger BLE prototype* | `SDA = GPIO 21`, `SCL = GPIO 22` (`0x68`) |
