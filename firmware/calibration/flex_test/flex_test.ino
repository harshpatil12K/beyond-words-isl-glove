/*
 * flex_test.ino — Flex-sensor test & calibration for the ISL glove
 *
 * Hardware:  ESP32 DevKit 30-pin, 5 flex sensors in voltage dividers
 *            3V3 → flex sensor → ADC pin → 10 kΩ → GND
 *
 * Commands (type a letter in the Serial Monitor, then press Enter):
 *   m  → Monitor mode (default): human-readable lines
 *   p  → Plot mode: CSV of bend percents for the Serial Plotter
 *   f  → Calibrate FLAT (hand open) — averages for 2 seconds
 *   b  → Calibrate BENT (make a fist) — averages for 2 seconds
 *   c  → Print calibration as copy-paste C code
 *   h  → Show this help menu
 *
 * Board setting in Arduino IDE: "ESP32 Dev Module", 115200 baud
 */

// ─── Pin & name tables ────────────────────────────────────────────────
const int   FLEX_PIN[5] = {36, 39, 34, 35, 32};         // ADC1 only
const char* NAME[5]     = {"Thumb", "Index", "Middle", "Ring", "Pinky"};

// ─── Calibration values (overwritten by 'f' and 'b' commands) ─────────
int FLAT[5] = {1200, 1200, 1200, 1200, 1200};  // raw ADC when flat
int BENT[5] = { 430,  430,  430,  430,  430};  // raw ADC when bent

// ─── Settings ──────────────────────────────────────────────────────────
const int   SAMPLES         = 16;    // per-reading average
const int   CAL_TIME_MS     = 2000;  // calibration capture window
const int   PRINT_INTERVAL  = 300;   // ms between monitor/plot prints
const int   NOISE_THRESHOLD = 120;   // max swing before "noisy" warning
const int   MIN_CAL_RANGE   = 300;   // minimum FLAT−BENT gap

// ─── State ─────────────────────────────────────────────────────────────
enum Mode { MONITOR, PLOT };
Mode mode = MONITOR;

unsigned long lastPrint = 0;

// ─── Helpers ───────────────────────────────────────────────────────────

// Read one pin, averaged over SAMPLES readings.
int readSmooth(int pin) {
  long sum = 0;
  for (int i = 0; i < SAMPLES; i++) {
    sum += analogRead(pin);
  }
  return (int)(sum / SAMPLES);
}

// Convert a raw reading to bend percent (0 = flat, 100 = fully bent).
int bendPercent(int raw, int flat, int bent) {
  // raw goes DOWN as the finger bends, so map flat→0 and bent→100.
  if (flat == bent) return 0;                     // avoid divide-by-zero
  int pct = map(raw, flat, bent, 0, 100);
  return constrain(pct, 0, 100);
}

// Convert a 12-bit raw value to volts (3.3 V full scale at 11 dB).
float rawToVolts(int raw) {
  return raw * 3.3 / 4095.0;
}

// ─── Health checks ─────────────────────────────────────────────────────
void healthCheck(int raw, int idx) {
  if (raw < 50)
    Serial.printf("  ⚠  %s reads near 0 — check if the sensor or 3V3 wire is disconnected.\n", NAME[idx]);
  if (raw > 4050)
    Serial.printf("  ⚠  %s reads near 4095 — sensor may be shorted or 10 kΩ resistor is missing.\n", NAME[idx]);
}

void checkNoise(int pin, int idx) {
  int lo = 4095, hi = 0;
  for (int i = 0; i < SAMPLES; i++) {
    int v = analogRead(pin);
    if (v < lo) lo = v;
    if (v > hi) hi = v;
  }
  if (hi - lo > NOISE_THRESHOLD)
    Serial.printf("  ⚠  %s is noisy (swing %d) — check wiring and keep your hand still.\n", NAME[idx], hi - lo);
}

void checkCalRange() {
  for (int i = 0; i < 5; i++) {
    int gap = abs(FLAT[i] - BENT[i]);
    if (gap < MIN_CAL_RANGE)
      Serial.printf("  ⚠  %s: FLAT and BENT are only %d counts apart. "
                     "Bend harder or check the sensor.\n", NAME[i], gap);
  }
}

// ─── Calibration ───────────────────────────────────────────────────────
void calibrate(int target[]) {
  long sums[5] = {0};
  int  count   = 0;

  Serial.println("Hold your hand steady...");
  for (int t = 2; t >= 1; t--) {
    Serial.printf("  %d...\n", t);
    unsigned long start = millis();
    while (millis() - start < 1000) {
      for (int i = 0; i < 5; i++)
        sums[i] += analogRead(FLEX_PIN[i]);
      count++;
      delay(5);
    }
  }

  for (int i = 0; i < 5; i++)
    target[i] = (int)(sums[i] / count);

  Serial.println("Captured values:");
  for (int i = 0; i < 5; i++)
    Serial.printf("  %-6s = %d  (%.2f V)\n", NAME[i], target[i], rawToVolts(target[i]));
}

// ─── Print calibration as C code ───────────────────────────────────────
void printCalCode() {
  Serial.println("\n// --- Copy-paste into your sketch ---");
  Serial.printf("const int FLEX_PIN[5] = {%d, %d, %d, %d, %d};\n",
                FLEX_PIN[0], FLEX_PIN[1], FLEX_PIN[2], FLEX_PIN[3], FLEX_PIN[4]);
  Serial.printf("int FLAT[5] = {%d, %d, %d, %d, %d};\n",
                FLAT[0], FLAT[1], FLAT[2], FLAT[3], FLAT[4]);
  Serial.printf("int BENT[5] = {%d, %d, %d, %d, %d};\n",
                BENT[0], BENT[1], BENT[2], BENT[3], BENT[4]);
  Serial.println("// -----------------------------------\n");
}

// ─── Help menu ─────────────────────────────────────────────────────────
void printHelp() {
  Serial.println("\n=== ISL Glove — Flex Sensor Test ===");
  Serial.println("Commands (type letter + Enter):");
  Serial.println("  m  Monitor mode (readable, default)");
  Serial.println("  p  Plot mode    (CSV for Serial Plotter)");
  Serial.println("  f  Calibrate FLAT  (hand open)");
  Serial.println("  b  Calibrate BENT  (make a fist)");
  Serial.println("  c  Print calibration as C code");
  Serial.println("  h  Show this help");
  Serial.println("====================================\n");
}

// ─── Arduino setup & loop ──────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  while (!Serial) { delay(10); }   // wait for USB serial

  analogSetAttenuation(ADC_11db);   // full 0–3.3 V range
  for (int i = 0; i < 5; i++)
    pinMode(FLEX_PIN[i], INPUT);

  printHelp();
}

void loop() {
  // ── Handle serial commands ──
  if (Serial.available()) {
    char cmd = Serial.read();
    switch (cmd) {
      case 'm': mode = MONITOR; Serial.println("→ Monitor mode");        break;
      case 'p': mode = PLOT;    Serial.println("→ Plot mode");           break;
      case 'f':
        Serial.println("\n── FLAT calibration: open your hand flat ──");
        calibrate(FLAT);
        checkCalRange();
        break;
      case 'b':
        Serial.println("\n── BENT calibration: make a tight fist ──");
        calibrate(BENT);
        checkCalRange();
        break;
      case 'c': printCalCode();   break;
      case 'h': printHelp();      break;
    }
  }

  // ── Periodic readings ──
  if (millis() - lastPrint < PRINT_INTERVAL) return;
  lastPrint = millis();

  int raw[5], pct[5];
  for (int i = 0; i < 5; i++) {
    raw[i] = readSmooth(FLEX_PIN[i]);
    pct[i] = bendPercent(raw[i], FLAT[i], BENT[i]);
  }

  if (mode == MONITOR) {
    Serial.println("──────────────────────────────────────");
    for (int i = 0; i < 5; i++) {
      Serial.printf("%-6s  raw %4d  %4.2f V  bend %3d%%\n",
                     NAME[i], raw[i], rawToVolts(raw[i]), pct[i]);
      healthCheck(raw[i], i);
      checkNoise(FLEX_PIN[i], i);
    }
  } else {
    // Plot mode: CSV line — Thumb,Index,Middle,Ring,Pinky
    Serial.printf("%d,%d,%d,%d,%d\n", pct[0], pct[1], pct[2], pct[3], pct[4]);
  }
}
