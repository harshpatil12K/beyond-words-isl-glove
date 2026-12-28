/*
 * flex_single_test.ino — Test flex sensors ONE AT A TIME (no breadboard)
 *
 * Wire one flex sensor + one 10kΩ resistor directly to the ESP32.
 * Open Serial Monitor at 115200 baud. Type a number (1–5) to pick
 * which finger's pin to read, or just leave it on the default (1 = Thumb).
 *
 * Commands (type in Serial Monitor, press Enter):
 *   1–5  Pick finger: 1=Thumb 2=Index 3=Middle 4=Ring 5=Pinky
 *   a    Read ALL connected pins at once
 *   f    Calibrate FLAT (hand open) for the selected finger
 *   b    Calibrate BENT (finger curled) for the selected finger
 *   c    Print calibration values as C code
 *   h    Show help
 *
 * Board: ESP32 Dev Module, 115200 baud
 */

// ─── Pin & name tables (same names for reuse later) ───────────────────
const int   FLEX_PIN[5] = {36, 39, 34, 35, 32};
const char* NAME[5]     = {"Thumb", "Index", "Middle", "Ring", "Pinky"};

// ─── Calibration defaults ─────────────────────────────────────────────
int FLAT[5] = {1200, 1200, 1200, 1200, 1200};
int BENT[5] = { 430,  430,  430,  430,  430};

// ─── Settings ─────────────────────────────────────────────────────────
const int SAMPLES        = 16;
const int PRINT_INTERVAL = 400;  // ms between prints
const int BAR_WIDTH      = 30;   // characters for the visual bar

// ─── State ────────────────────────────────────────────────────────────
int  selected   = 0;        // which finger (0–4), default Thumb
bool showAll    = false;     // true = read all 5 pins
unsigned long lastPrint = 0;

// ─── Read one pin, averaged ───────────────────────────────────────────
int readSmooth(int pin) {
  long sum = 0;
  for (int i = 0; i < SAMPLES; i++) sum += analogRead(pin);
  return (int)(sum / SAMPLES);
}

// ─── Convert raw to voltage ───────────────────────────────────────────
float toVolts(int raw) {
  return raw * 3.3 / 4095.0;
}

// ─── Bend percent (0=flat, 100=bent) ──────────────────────────────────
int bendPercent(int raw, int flat, int bent) {
  if (flat == bent) return 0;
  int pct = map(raw, flat, bent, 0, 100);
  return constrain(pct, 0, 100);
}

// ─── Print a visual bar ──────────────────────────────────────────────
void printBar(int pct) {
  int filled = pct * BAR_WIDTH / 100;
  Serial.print("[");
  for (int i = 0; i < BAR_WIDTH; i++)
    Serial.print(i < filled ? "#" : ".");
  Serial.print("]");
}

// ─── Health check for one reading ─────────────────────────────────────
void checkHealth(int raw, int idx) {
  if (raw < 50)
    Serial.printf("  !! %s reads ~0: sensor or 3V3 wire is not connected.\n", NAME[idx]);
  else if (raw > 4050)
    Serial.printf("  !! %s reads ~4095: 10k resistor missing or sensor shorted.\n", NAME[idx]);
}

// ─── Print one finger's data ──────────────────────────────────────────
void printFinger(int idx) {
  int raw = readSmooth(FLEX_PIN[idx]);
  int pct = bendPercent(raw, FLAT[idx], BENT[idx]);
  float v = toVolts(raw);

  Serial.printf("%-6s  GPIO%-2d  raw %4d  %4.2fV  bend %3d%%  ",
                NAME[idx], FLEX_PIN[idx], raw, v, pct);
  printBar(pct);
  Serial.println();
  checkHealth(raw, idx);
}

// ─── Calibrate one finger ─────────────────────────────────────────────
void calibrate(int idx, int* target, const char* label) {
  Serial.printf("\n-- %s calibration for %s --\n", label, NAME[idx]);
  Serial.println("Hold steady...");

  long sum = 0;
  int count = 0;
  for (int t = 2; t >= 1; t--) {
    Serial.printf("  %d...\n", t);
    unsigned long start = millis();
    while (millis() - start < 1000) {
      sum += analogRead(FLEX_PIN[idx]);
      count++;
      delay(5);
    }
  }

  target[idx] = (int)(sum / count);
  Serial.printf("Done! %s %s = %d  (%.2f V)\n\n", NAME[idx], label, target[idx], toVolts(target[idx]));

  // Warn if flat and bent are too close
  int gap = abs(FLAT[idx] - BENT[idx]);
  if (gap < 300)
    Serial.printf("  !! Gap is only %d counts — bend harder or check wiring.\n\n", gap);
}

// ─── Print calibration as C code ──────────────────────────────────────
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

// ─── Help ─────────────────────────────────────────────────────────────
void printHelp() {
  Serial.println();
  Serial.println("===== Flex Sensor Single Test =====");
  Serial.println("Commands:");
  Serial.println("  1  Select Thumb   (GPIO 36)");
  Serial.println("  2  Select Index   (GPIO 39)");
  Serial.println("  3  Select Middle  (GPIO 34)");
  Serial.println("  4  Select Ring    (GPIO 35)");
  Serial.println("  5  Select Pinky   (GPIO 32)");
  Serial.println("  a  Show ALL pins at once");
  Serial.println("  f  Calibrate FLAT for selected finger");
  Serial.println("  b  Calibrate BENT for selected finger");
  Serial.println("  c  Print calibration as C code");
  Serial.println("  h  Show this help");
  Serial.println("====================================");
  Serial.printf("Currently selected: %s (GPIO %d)\n\n", NAME[selected], FLEX_PIN[selected]);
}

// ─── Arduino setup ────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);

  analogSetAttenuation(ADC_11db);
  for (int i = 0; i < 5; i++) pinMode(FLEX_PIN[i], INPUT);

  printHelp();
  Serial.println(">>> Connect ONE flex sensor circuit and type its number (1-5).");
  Serial.println(">>> Or type 'a' to see all pins at once.\n");
}

// ─── Arduino loop ─────────────────────────────────────────────────────
void loop() {
  // Handle commands
  if (Serial.available()) {
    char cmd = Serial.read();
    switch (cmd) {
      case '1': case '2': case '3': case '4': case '5':
        selected = cmd - '1';
        showAll = false;
        Serial.printf("\n>>> Selected: %s (GPIO %d)\n\n", NAME[selected], FLEX_PIN[selected]);
        break;
      case 'a': case 'A':
        showAll = true;
        Serial.println("\n>>> Showing ALL pins\n");
        break;
      case 'f': case 'F':
        calibrate(selected, FLAT, "FLAT");
        break;
      case 'b': case 'B':
        calibrate(selected, BENT, "BENT");
        break;
      case 'c': case 'C':
        printCalCode();
        break;
      case 'h': case 'H':
        printHelp();
        break;
    }
  }

  // Periodic reading
  if (millis() - lastPrint < PRINT_INTERVAL) return;
  lastPrint = millis();

  if (showAll) {
    Serial.println("────────────────────────────────────────────────────────────────");
    for (int i = 0; i < 5; i++) printFinger(i);
  } else {
    printFinger(selected);
  }
}
