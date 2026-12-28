# Beyond Words — One-Hand ISL Sign-to-Speech Smart Glove

> **"A voice that tells your story."**  
> An ESP32-powered wearable glove that reads finger bends using flex sensors, classifies 15 hand-sign combinations in real time, sends the matched sign wirelessly over Bluetooth Low Energy (BLE), and speaks the phrase out loud through a mobile-friendly Android Chrome web app.

![Beyond Words Hardware Prototype and Live Android Web App](assets/project-prototype-photo.jpg)

---

## Live Project Links

| Resource | Link | Description |
| :--- | :--- | :--- |
| **Live Phone Web App (Netlify)** | https://singular-kheer-3cfa0d.netlify.app | Android Chrome Web Bluetooth + Web Speech TTS app |
| **Wokwi Circuit Simulator (`DTIL P2`)** | https://wokwi.com/projects/479998504176048129 | Online 5-potentiometer + MPU6050 virtual circuit test |

---

## How It Works

```mermaid
flowchart LR
    A["4 Flex Sensors\n(Thumb, Index, Middle, Ring)\n+ 10 kOhm Voltage Dividers"] -->|"ADC1 Pins\nGPIO 36, 39, 34, 35"| B["ESP32 DevKit\n(12-bit ADC, 16x avg,\n400 ms hold debounce)"]
    B -->|"BLE Notify (4-bit key e.g. '1010')\nDevice: ISL-BeyondWords"| C["Android Chrome Web App\n(Web Bluetooth API)"]
    C -->|"Matches custom/default phrase\n+ Popup Card"| D["Web Speech API\n(Spoken Audio Output)"]
```

1. **Sense:** Four flex sensors mounted along the back of the **Thumb, Index, Middle, and Ring** fingers form voltage dividers with `10 kΩ` pull-down resistors connected to **ADC1** pins (`GPIO 36, 39, 34, 35`) on the ESP32.
2. **Filter & Match:** The ESP32 samples each pin 16 times (`12-bit` resolution, `ADC_11db` attenuation), compares each reading against its calibrated midpoint threshold, and forms a 4-bit `T-I-M-R` binary key (e.g., `"1010"` where `1` = Bent, `0` = Flat).
3. **Debounce:** A pose must stay steady for **400 ms** (`HOLD_MS = 400`) so brief finger transitions do not trigger accidental speech. All-flat (`"0000"`) acts as a silent rest state.
4. **Broadcast & Speak:** The ESP32 notifies the Android Chrome web app over **Bluetooth Low Energy (BLE)**. The app displays a live popup banner and speaks the assigned phrase using the browser's built-in **Web Speech API**—and users can customize any sign's phrase directly on their phone using the interactive hand studio and vertical volume-style bend sliders.

---

## Repository Structure

```text
beyond-words-isl-glove/
├── README.md                                  # Project overview, sign table, quick start
├── LICENSE                                    # MIT License
├── .gitignore                                 # Arduino & OS ignore rules
├── assets/
│   ├── project-prototype-photo.jpg            # Real hardware glove + live phone web app
│   ├── glove-mounting-guide.jpg               # Annotated mounting diagram on glove
│   ├── wokwi-circuit-screenshot.png           # Screenshot of Wokwi DTIL P2 simulator
│   └── web-app-screenshot.png                 # Screenshot of live Beyond Words web app
├── docs/
│   ├── HARDWARE_AND_WIRING.md                 # BOM, wiring, mounting, calibration & quirks
│   ├── CIRCUIT_DIAGRAMS.md                    # Physical & Wokwi circuit schematics + pin comparison
│   ├── BLE_PROTOCOL.md                        # GATT UUIDs, payload spec & Web Bluetooth guide
│   └── DEPLOYMENT_AND_GITHUB_GUIDE.md         # Step-by-step guide to post on GitHub & deploy
├── firmware/
│   ├── beyond_words_ble/
│   │   └── beyond_words_ble.ino               # Production 4-finger ESP32 BLE firmware
│   └── calibration/
│       ├── flex_five_test/flex_five_test.ino  # 5-sensor Serial Monitor calibration utility
│       ├── flex_single_test/flex_single_test.ino # Single-finger debug & calibration sketch
│       └── flex_test/flex_test.ino            # Initial flex sensor monitor/plotter sketch
├── simulation/
│   └── wokwi/
│       ├── sketch.ino                         # Wokwi virtual test (5 pots + MPU6050 I2C)
│       ├── diagram.json                       # Wokwi wiring netlist
│       └── wokwi-project.txt                  # Reference link to Wokwi project 479998504176048129
├── web-app/
│   ├── index.html                             # Beyond Words 4-finger Web App UI
│   ├── style.css                              # Warm espresso + amber-gold theme (dark & light)
│   └── app.js                                 # 15 signs, SVG hand kinematics, sliders, TTS, BLE
└── archive/
    └── web-app-v1-3finger/                    # Earlier 3-finger "SignVoice" UI prototype (7 signs)
        ├── index.html
        ├── style.css
        └── app.js
```

---

## Hardware & Pinout (Physical 4-Finger Glove)

- **Microcontroller:** 30-pin ESP32 DevKit (`ESP-WROOM-32`, CP2102 USB-to-UART, micro-USB, COM3, Silicon Labs CP210x driver)
- **Arduino Settings:** Arduino IDE `2.3.11` · Board: `ESP32 Dev Module` · ESP32 Arduino Core `v3.1.1` · Baud: `115200` · **No external libraries, no classes**
- **Construction:** Direct solder-and-tape voltage dividers (no breadboard), ESP32 mounted on a cardboard/EVA foam baseplate on the wrist cuff (PCB antenna toward fingers, micro-USB toward elbow).

| Finger | Bit Index | ESP32 GPIO | Board Label | Status | Calibrated `FLAT` | Calibrated `BENT` | Midpoint Threshold |
| :--- | :---: | :---: | :---: | :--- | :---: | :---: | :---: |
| **Thumb** | `T` (0) | `GPIO 36` | `VP` | Connected | `615` | `186` | `400` |
| **Index** | `I` (1) | `GPIO 39` | `VN` | Connected | `597` | `42` | `319` |
| **Middle** | `M` (2) | `GPIO 34` | `D34` | Connected | `402` | `0` | `201` |
| **Ring** | `R` (3) | `GPIO 35` | `D35` | Connected | `222` | `125` | `173` |
| **Pinky** | — | `GPIO 32` | `D32` | Reserved (future) | — | — | — |

> **Why ADC1 only?** On ESP32, **ADC2 pins (like `GPIO 26`) stop working when Wi-Fi/BLE is enabled**. All active sensors use ADC1 (`32–39`) so BLE and analog reading run smoothly together.  
> **Middle finger note:** The Middle sensor drops all the way to `0` when bent (`raw < threshold` means **BENT**).

For full wiring details, mounting photos, and calibration history, see [docs/HARDWARE_AND_WIRING.md](docs/HARDWARE_AND_WIRING.md) and [docs/CIRCUIT_DIAGRAMS.md](docs/CIRCUIT_DIAGRAMS.md).

---

## Default 15 Sign Mappings (`2^4 - 1 = 15`)

| Key (`T I M R`) | Bent Fingers | Default Spoken Phrase |
| :---: | :--- | :--- |
| `0000` | None (All Flat) | *(Rest state — silent)* |
| `1000` | Thumb | `Hello` |
| `0100` | Index | `Thank you` |
| `0010` | Middle | `I need water` |
| `0001` | Ring | `Excuse me` |
| `1100` | Thumb + Index | `Yes, please` |
| `1010` | Thumb + Middle | `No, thank you` |
| `0110` | Index + Middle | `Help me` |
| `1001` | Thumb + Ring | `Good morning` |
| `0101` | Index + Ring | `I am hungry` |
| `0011` | Middle + Ring | `Please wait` |
| `1110` | Thumb + Index + Middle | `How are you?` |
| `1101` | Thumb + Index + Ring | `I am fine` |
| `1011` | Thumb + Middle + Ring | `Nice to meet you` |
| `0111` | Index + Middle + Ring | `Call my family` |
| `1111` | All 4 Fingers | `I need a doctor` |

*All 15 phrases can be edited and saved right inside the web app's **Customize** studio (`localStorage` key `beyondwords_phrases_v1`).*

---

## Web App Preview

![Beyond Words Web App Screenshot](assets/web-app-screenshot.png)

### Key Features
- **Hero Section:** `"A voice that tells your story"`, animated golden soundwave emblem, quick BLE Connect button, and live 2×2 active phrase preview.
- **Sign Collection:** Search bar (search by phrase, finger name, or 4-bit key), finger-count filter pills (`All (15)`, `1 Finger` to `4 Fingers`), and interactive phrase cards with mini hand SVGs.
- **Customize Studio:** Interactive 4-finger SVG hand model paired with **4 vertical volume-style bars**—pulling any slider down bends that finger on the hand model in real time so users can visually shape a sign, test the voice (`Test Voice`), and assign custom speech (`Use This Sign`).
- **Dark & Light Themes:** Warm espresso & amber-gold dark theme (`#120f0d` / `#d19a47`) with a light-mode toggle in the navbar.

---

## Quick Start

### 1. Flash the ESP32 Firmware
1. Open [firmware/beyond_words_ble/beyond_words_ble.ino](firmware/beyond_words_ble/beyond_words_ble.ino) in **Arduino IDE 2.3.11**.
2. Select **Tools -> Board -> ESP32 Arduino -> ESP32 Dev Module** and your COM port (`COM3` on Windows).
3. Click **Upload**. Open Serial Monitor at **115200 baud** to confirm `Device name: ISL-BeyondWords` is advertising.
4. *(Optional)* If re-calibrating sensors after remounting, upload [firmware/calibration/flex_five_test/flex_five_test.ino](firmware/calibration/flex_five_test/flex_five_test.ino) and run `f` (flat), `b` (bent), and `c` (copy-paste arrays) in Serial Monitor.

### 2. Connect with the Android Phone App
1. Power the ESP32 via USB (laptop or portable power bank).
2. On **Android Chrome**, open **https://singular-kheer-3cfa0d.netlify.app** *(Web Bluetooth requires `https://` or `localhost`)*.
3. **Do NOT pair inside Android Bluetooth Settings**—instead tap **Connect** inside the web app and choose **`ISL-BeyondWords`**.
4. Hold any hand sign steady for ~0.4 seconds to trigger the popup card and spoken audio!

### 3. Try the Online Simulation (No Hardware Needed)
Open the Wokwi virtual test at **https://wokwi.com/projects/479998504176048129** (files mirrored in [simulation/wokwi/](simulation/wokwi/)) and click the green Play button to adjust the 5 virtual finger potentiometers and MPU6050 IMU.

---

## Contributors

- **[@user02122007](https://github.com/user02122007)** — Project Contributor
