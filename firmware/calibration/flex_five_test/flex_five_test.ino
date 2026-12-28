/*
 * flex_five_test.ino — Easy-to-read 5-sensor test & calibration for ISL glove
 *
 * Pins (ADC1 only, safe with BLE later):
 *   Thumb=36 (VP), Index=39 (VN), Middle=34, Ring=35, Pinky=32
 *
 * Commands (type a letter in Serial Monitor at 115200 baud + Enter):
 *   s  Compact 1-line view (default — easiest to watch all 5 at once)
 *   d  Detailed view (voltage, visual bar, and health warnings)
 *   p  Plotter mode (CSV for Tools -> Serial Plotter)
 *   f  Calibrate FLAT  (hold all 5 fingers open for 2 seconds)
 *   b  Calibrate BENT  (make a tight fist for 2 seconds)
 *   c  Print calibration values as copy-paste C code
 *   h  Show help menu
 */

#include <ctype.h>

// ─── Pin & name tables (reused in later steps) ────────────────────────
const int   FLEX_PIN[5] = {36, 39, 34, 35, 32};
const char* NAME[5]     = {"Thumb", "Index", "Middle", "Ring", "Pinky"};
const char  SHORT_ID[5] = {'T', 'I', 'M', 'R', 'P'};

// ─── Calibration defaults (updated by 'f' and 'b') ─────────────────────
int FLAT[5] = {1200, 1200, 1200, 1200, 1200};
int BENT[5] = { 430,  430,  430,  430,  430};

// ─── Settings ─────────────────────────────────────────────────────────
const int           SAMPLES         = 16;    // samples averaged per read
const unsigned long PRINT_INTERVAL  = 350;   // ms between screen updates
const int           LOW_RAW_LIMIT   = 50;    // < 50 = disconnected / no 3V3
const int           HIGH_RAW_LIMIT  = 4050;  // > 4050 = shorted / no 10k GND
const int           NOISE_LIMIT     = 150;   // max swing while hand is still
const int           MIN_CAL_GAP     = 300;   // minimum FLAT - BENT range

// ─── Display modes ────────────────────────────────────────────────────
enum ViewMode { COMPACT, DETAILED, PLOT };
ViewMode viewMode = COMPACT;

unsigned long lastPrint = 0;

struct FingerReading {
  int raw;
  int swing;
  int pct;
  float volts;
};

// ─── Read one pin (returns average, swing, volts, and bend %) ─────────
FingerReading readFinger(int idx) {
  long sum = 0;
  int lo = 4095;
  int hi = 0;

  // Discard 1st read after switching ADC channel so mux settles cleanly
  analogRead(FLEX_PIN[idx]);
  delayMicroseconds(50);

  for (int i = 0; i < SAMPLES; i++) {
    int v = analogRead(FLEX_PIN[idx]);
    sum += v;
    if (v < lo) lo = v;
    if (v > hi) hi = v;
    delayMicroseconds(50);
  }

  FingerReading r;
  r.raw   = (int)(sum / SAMPLES);
  r.swing = hi - lo;
  r.volts = r.raw * 3.3f / 4095.0f;

  if (FLAT[idx] == BENT[idx]) {
    r.pct = 0;
  } else {
    int mapped = (int)map(r.raw, FLAT[idx], BENT[idx], 0, 100);
    r.pct = constrain(mapped, 0, 100);
  }
  return r;
}

// ─── Print a 20-char bar for Detailed mode ────────────────────────────
void printBar(int pct) {
  const int width = 20;
  int filled = (pct * width) / 100;
  Serial.print("[");
  for (int i = 0; i < width; i++) {
    Serial.print(i < filled ? '#' : '.');
  }
  Serial.print("]");
}

// ─── Compact 1-line output (easy to scan without scrolling blur) ──────
void printCompact(const FingerReading r[5]) {
  for (int i = 0; i < 5; i++) {
    if (i > 0) Serial.print(" | ");

    if (r[i].raw < LOW_RAW_LIMIT) {
      Serial.printf("%c:  --(%4d)", SHORT_ID[i], r[i].raw);
    } else if (r[i].raw > HIGH_RAW_LIMIT) {
      Serial.printf("%c:  HI(%4d)", SHORT_ID[i], r[i].raw);
    } else {
      Serial.printf("%c:%3d%%(%4d)", SHORT_ID[i], r[i].pct, r[i].raw);
    }
  }
  Serial.println();
}

// ─── Detailed 5-row output with volts, bar, and plain warnings ────────
void printDetailed(const FingerReading r[5]) {
  Serial.println("------------------------------------------------------------");
  for (int i = 0; i < 5; i++) {
    Serial.printf("%-6s GPIO%-2d | raw %4d | %4.2fV | %3d%% ",
                  NAME[i], FLEX_PIN[i], r[i].raw, r[i].volts, r[i].pct);
    printBar(r[i].pct);

    if (r[i].raw < LOW_RAW_LIMIT) {
      Serial.print("  <- check 3V3 / wire");
    } else if (r[i].raw > HIGH_RAW_LIMIT) {
      Serial.print("  <- check 10k GND / short");
    } else if (r[i].swing > NOISE_LIMIT) {
      Serial.printf("  <- noisy (swing %d)", r[i].swing);
    }
    Serial.println();
  }
}

// ─── Calibrate all 5 fingers over 2 seconds ───────────────────────────
void calibrateAll(int target[5], const char* label) {
  long sums[5] = {0, 0, 0, 0, 0};
  int count = 0;

  Serial.printf("\n>>> %s calibration: hold hand steady...\n", label);
  for (int sec = 2; sec >= 1; sec--) {
    Serial.printf("    %d...\n", sec);
    unsigned long start = millis();
    while (millis() - start < 1000) {
      for (int i = 0; i < 5; i++) {
        sums[i] += analogRead(FLEX_PIN[i]);
      }
      count++;
      delay(5);
    }
  }

  if (count == 0) count = 1;  // safety guard against divide-by-zero

  Serial.printf("Saved %s values:\n", label);
  for (int i = 0; i < 5; i++) {
    target[i] = (int)(sums[i] / count);
    Serial.printf("  %-6s = %4d (%.2fV)\n",
                  NAME[i], target[i], target[i] * 3.3f / 4095.0f);
  }

  // Check if FLAT and BENT look healthy
  for (int i = 0; i < 5; i++) {
    int gap = FLAT[i] - BENT[i];
    if (FLAT[i] < LOW_RAW_LIMIT && BENT[i] < LOW_RAW_LIMIT) continue; // unused pin
    if (gap <= 0) {
      Serial.printf("  !! %s: FLAT (%d) <= BENT (%d). Did you swap 'f' and 'b'?\n",
                    NAME[i], FLAT[i], BENT[i]);
    } else if (gap < MIN_CAL_GAP) {
      Serial.printf("  !! %s: gap is only %d counts — bend further or check wiring.\n",
                    NAME[i], gap);
    }
  }
  Serial.println();

  // Clear any extra Enter/newlines pressed during calibration
  while (Serial.available()) Serial.read();
}

// ─── Print calibration as copy-paste C code ───────────────────────────
void printCalCode() {
  Serial.println("\n// --- Copy-paste into your next sketch ---");
  Serial.printf("const int FLEX_PIN[5] = {%d, %d, %d, %d, %d};\n",
                FLEX_PIN[0], FLEX_PIN[1], FLEX_PIN[2], FLEX_PIN[3], FLEX_PIN[4]);
  Serial.printf("int FLAT[5] = {%d, %d, %d, %d, %d};\n",
                FLAT[0], FLAT[1], FLAT[2], FLAT[3], FLAT[4]);
  Serial.printf("int BENT[5] = {%d, %d, %d, %d, %d};\n",
                BENT[0], BENT[1], BENT[2], BENT[3], BENT[4]);
  Serial.println("// ----------------------------------------\n");
}

// ─── Help menu ────────────────────────────────────────────────────────
void printHelp() {
  Serial.println("\n=========== ISL Glove: 5-Sensor Test ===========");
  Serial.println("Commands (type letter + Enter at 115200 baud):");
  Serial.println("  s  Compact 1-line mode (default: T I M R P)");
  Serial.println("  d  Detailed mode (volts, bar, warnings)");
  Serial.println("  p  Plot mode (CSV for Serial Plotter)");
  Serial.println("  f  Calibrate FLAT (hand open, 2 sec)");
  Serial.println("  b  Calibrate BENT (tight fist, 2 sec)");
  Serial.println("  c  Print calibration C code");
  Serial.println("  h  Show this help");
  Serial.println("Note: '--' means raw < 50 (unplugged); 'HI' means > 4050");
  Serial.println("================================================\n");
}

// ─── Setup ────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(300);  // give Serial Monitor a moment to attach on reset

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  for (int i = 0; i < 5; i++) {
    pinMode(FLEX_PIN[i], INPUT);
  }

  printHelp();
}

// ─── Loop ─────────────────────────────────────────────────────────────
void loop() {
  while (Serial.available()) {
    char cmd = (char)tolower((unsigned char)Serial.read());
    switch (cmd) {
      case 's':
        viewMode = COMPACT;
        Serial.println("\n-> Compact 1-line mode (T=Thumb I=Index M=Middle R=Ring P=Pinky)");
        break;
      case 'd':
        viewMode = DETAILED;
        Serial.println("\n-> Detailed mode");
        break;
      case 'p':
        viewMode = PLOT;
        break;
      case 'f':
        calibrateAll(FLAT, "FLAT");
        break;
      case 'b':
        calibrateAll(BENT, "BENT");
        break;
      case 'c':
        printCalCode();
        break;
      case 'h':
        printHelp();
        break;
      default:
        break;  // ignore '\r', '\n', spaces, etc.
    }
  }

  unsigned long now = millis();
  if (now - lastPrint < PRINT_INTERVAL) return;
  lastPrint = now;

  FingerReading readings[5];
  for (int i = 0; i < 5; i++) {
    readings[i] = readFinger(i);
  }

  if (viewMode == COMPACT) {
    printCompact(readings);
  } else if (viewMode == DETAILED) {
    printDetailed(readings);
  } else {
    Serial.printf("%d,%d,%d,%d,%d\n",
                  readings[0].pct, readings[1].pct, readings[2].pct,
                  readings[3].pct, readings[4].pct);
  }
}
