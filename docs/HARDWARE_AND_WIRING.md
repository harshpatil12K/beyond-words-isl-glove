# Hardware, Wiring, Glove Mounting & Calibration Guide

## 1. Bill of Materials (Physical 4-Finger Prototype)

| Qty | Component | Notes |
| :---: | :--- | :--- |
| 1 | **30-pin ESP32 DevKit** | `ESP-WROOM-32`, CP2102 USB-to-UART chip, `EN` & `BOOT` buttons, micro-USB |
| 4 | **Flex Sensors** | Mounted on Thumb, Index, Middle, and Ring fingers |
| 4 | **10 kΩ Resistors** | Used as pull-down resistors in voltage dividers |
| 1 | **Right-hand Work Glove** | *PerfectoSafe* yellow knit back with orange rubber-dipped palm |
| 1 | **Cardboard / EVA Foam Baseplate** | Insulates bottom header pins and supports ESP32 on the wrist cuff |
| 1 set | **Jumper Wires, Solder, Electrical Tape** | Direct point-to-point soldering (**no breadboard** used on the glove) |
| 1 | **Micro-USB Cable + Power Source** | Laptop USB or portable power bank |

---

## 2. Arduino IDE & Board Setup

- **IDE:** Arduino IDE `2.3.11`
- **Board Package:** ESP32 Arduino Core `v3.1.1` (built-in `BLEDevice` — **no external libraries**, **no C++ classes** in user sketches)
- **Board Selection:** `ESP32 Dev Module`
- **Serial Monitor & Upload Speed:** `115200 baud`
- **USB Driver (Windows):** Silicon Labs CP210x (`COM3` on development laptop)

---

## 3. Voltage Divider & ADC1 Pinout (BLE Safe)

Each flex sensor is wired as a voltage divider between `3V3` and `GND`:

```text
3V3 (ESP32) ──▶ [ Flex Sensor ] ──┬──▶ ESP32 ADC1 Pin (GPIO 36, 39, 34, or 35)
                                  │
                               [10 kΩ]
                                  │
                                 GND
```

### Physical Pin Mapping Table

| Finger | Array Index | ESP32 GPIO | Pin Label | Status | Notes |
| :--- | :---: | :---: | :---: | :--- | :--- |
| **Thumb** | `0` (`T`) | `GPIO 36` | `VP` | Connected | Top-left header |
| **Index** | `1` (`I`) | `GPIO 39` | `VN` | Connected | Top-left header |
| **Middle** | `2` (`M`) | `GPIO 34` | `D34` | Connected | Top-left header |
| **Ring** | `3` (`R`) | `GPIO 35` | `D35` | Connected | Top-left header |
| **Pinky** | `4` (`P`) | `GPIO 32` | `D32` | Reserved | Spare ADC1 pin for 5-finger upgrade |
| *(Spare)* | — | `GPIO 33` | `D33` | Unused | Extra ADC1 pin |

> **Important Hardware Rule — Avoid ADC2:**  
> Never move flex sensors onto **ADC2** pins such as `GPIO 26 (D26)` when using Bluetooth Low Energy. On ESP32, the ADC2 hardware block shares resources with the radio and stops returning valid analog readings once BLE is active. Always stay on **ADC1** (`GPIO 32–39`).

---

## 4. No-Breadboard Soldering & Glove Mounting

Because there is no breadboard on the wearable glove, sensors and `10 kΩ` resistors are soldered directly onto jumper wires and insulated with electrical tape before plugging straight into the ESP32 female/male header pins.

![Glove Mounting Guide](../assets/glove-mounting-guide.jpg)

### Mounting Checklist
1. **Yellow Knit Back:** Mount all sensors along the stretchy yellow knit back of the glove (not on the rubber orange palm).
2. **Knuckle Anchors (Fixed):** Secure the bottom base of each flex sensor firmly near the knuckle using thread, zip-ties, or hot glue/tape.
3. **Fingertip Loops (Loose):** Use loose rings/loops near the fingertip so the sensor tip can **slide freely** as the finger bends. Tightly taping the tip causes sensors to buckle or crack.
4. **Wire Slack (`~1–2 cm`):** Leave an S-curve of wire slack over the back of the hand so making a fist never pulls on solder joints.
5. **ESP32 Wrist Baseplate:**
   - Seat the ESP32 onto cardboard or EVA foam so header pins cannot poke the wrist or short against skin/sweat.
   - **PCB Antenna pointing UP** (toward the fingers) for unobstructed BLE signal.
   - **Micro-USB port pointing DOWN** (toward the elbow) for clean cable routing to a power bank or laptop.

---

## 5. Calibration History & Observed Sensor Quirks

### ADC Sampling Strategy
To eliminate channel-switching noise and cross-talk on ESP32 ADC1:
- `analogReadResolution(12)` (`0–4095`) and `analogSetAttenuation(ADC_11db)` (`0–3.3 V` range).
- **Discard the 1st `analogRead()`** after switching to a pin, wait `50 µs` (`delayMicroseconds(50)`), then average **16 readings**.
- **Brownout Protection:** `WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);` in `setup()` prevents false brownout resets when the BLE radio powers up over USB cables.

### Calibration Progression Log

1. **Early 3-Finger Bench Test (Before Mounting):**
   - `FLAT[5] = {649, 609, 552, 0, 46}`
   - `BENT[5] = {395, 0, 57, 0, 34}`
2. **First 3-Finger Mounted Test:**
   - `FLAT[5] = {623, 0, 292, 0, 17}` (Middle rested around `205–230` on the glove; Index briefly showed inverted tension before re-seating/re-calibrating).
   - `BENT[5] = {498, 190, 37, 0, 15}`
3. **Final 4-Finger Production Calibration (in `firmware/beyond_words_ble/beyond_words_ble.ino`):**
   - `FLAT[4] = {615, 597, 402, 222}` *(Thumb, Index, Middle, Ring)*
   - `BENT[4] = {186,  42,   0, 125}`
   - Midpoint threshold used for classification: `threshold = (FLAT[i] + BENT[i]) / 2` -> `isBent = (raw < threshold)`

### Critical Middle-Finger Quirk
When the **Middle finger (`GPIO 34`)** bends past a certain angle, its raw ADC reading drops all the way to **`0`** (observed `~402` flat dropping to `0` / `28` / `37` when bent).  
- During **sign matching** (`beyond_words_ble.ino`), `raw < 201` (including `0`) **always means BENT** — do **not** treat `0` on Middle as an unplugged wire error!
- In the diagnostic calibration tool (`flex_five_test.ino`), readings `< 50` print `--` as an unplugged check; keep that in mind when calibrating Middle.
