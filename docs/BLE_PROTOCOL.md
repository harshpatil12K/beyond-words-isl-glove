# BLE Communication & Web Bluetooth Specification

## 1. GATT Profile

Both the ESP32 sketch ([beyond_words_ble.ino](../firmware/beyond_words_ble/beyond_words_ble.ino)) and the web app ([app.js](../web-app/app.js)) must share these exact BLE identifiers:

| Setting | Value |
| :--- | :--- |
| **BLE Device Name** | `ISL-BeyondWords` |
| **Web App Scan Filter** | `namePrefix: "ISL"` |
| **Service UUID** | `12345678-1234-5678-1234-56789abcdef0` |
| **Characteristic UUID** | `12345678-1234-5678-1234-56789abcdef1` |
| **Characteristic Properties** | `PROPERTY_READ \| PROPERTY_NOTIFY` (with `BLE2902` CCCD descriptor) |

---

## 2. Payload Format (`T-I-M-R`)

The ESP32 transmits a **4-character ASCII string** over BLE Notify whenever a hand pose is held steady for `400 ms` (`HOLD_MS = 400`) and differs from the previously sent key (`lastSentKey`):

- Character `0` -> **Thumb** (`1` = Bent, `0` = Flat)
- Character `1` -> **Index** (`1` = Bent, `0` = Flat)
- Character `2` -> **Middle** (`1` = Bent, `0` = Flat)
- Character `3` -> **Ring** (`1` = Bent, `0` = Flat)

### Example Flow
1. User bends **Thumb** + **Middle** and holds for `>= 400 ms`.
2. ESP32 builds `"1010"` and sends `"1010"` via `pCharacteristic->notify()`.
3. Web app receives `"1010"`, looks it up in `signs` (either default `"No, thank you"` or user's customized phrase saved in `localStorage`), shows `#speechPopup`, and calls `window.speechSynthesis.speak(...)`.
4. User opens hand back to rest (`"0000"`). ESP32 resets `lastSentKey = "0000"` silently without triggering speech, making the glove ready for the next sign (even repeating the same sign again).

*(Fallback: If the BLE string doesn't match a 4-bit key—for example, if firmware later sends a full phrase string directly—`app.js` falls back to speaking the raw text received.)*

---

## 3. Browser Compatibility Rules

- **Supported out-of-the-box:** **Google Chrome on Android** (and Chrome/Edge on Windows/macOS laptops with Bluetooth).
- **Not supported natively:** iOS Safari (on iPhone/iPad, a third-party Web BLE browser like *Bluefy* is required).
- **HTTPS Requirement:** Web Bluetooth **only** runs on `https://` URLs (such as Netlify or GitHub Pages) or `http://localhost` for local testing. Opening `index.html` via `file://` or plain `http://192.168.x.x` will disable `navigator.bluetooth`.
- **Pairing Tip:** Never pair `ISL-BeyondWords` inside your Android phone's system Bluetooth settings menu. Open the web page in Chrome and tap **Connect** inside the app instead.
