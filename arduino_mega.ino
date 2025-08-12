#include <Adafruit_NeoPixel.h>

#define X_STEP_PIN 2
#define X_DIR_PIN 5
#define Y_STEP_PIN 3
#define Y_DIR_PIN 6
#define ENABLE_PIN 8

#define X_LIMIT_SWITCH_PIN 10
#define Y_LIMIT_SWITCH_PIN 11

#define SENSOR1_PIN A13  // Range 1
#define SENSOR2_PIN A14  // Range 2 
#define SENSOR3_PIN A15  // Range 3

// NeoPixel LED Matrix Setup
#define LED_PIN 47        // LED data pin
#define WIDTH 14          // Number of columns
#define HEIGHT 8          // Number of rows
#define NUM_LEDS WIDTH * HEIGHT
Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

#define mosfetpin 29      // Mosfetpin 
// DFPlayer Mini Setup
#define DFPLAYER_SERIAL Serial2 
enum GameMode { EASY, MEDIUM, HARD };

GameMode currentMode = EASY;

struct GameModeSettings {
  int motorSpeed;
  String pattern;
  int acceleration;
  int targetSpeed;
};

GameModeSettings currentSettings;
bool motorsEnabled = false;
String currentGameMode = "easy";
bool gameActive = false;
bool gameStarted = false;
bool gamePaused = false;
bool gameModeChosen = false;  // Track if game mode has been chosen

bool xDirection = HIGH;
bool yDirection = HIGH;

bool xSwitchPrev = false;
bool ySwitchPrev = false;

// Non-blocking scroll text variables
bool scrollingActive = false;
unsigned long scrollStartTime = 0;
int scrollOffset = 0;
String scrollMessage = "";
uint32_t scrollColor = 0;
int scrollDelayMs = 90;
unsigned long lastScrollUpdate = 0;

unsigned long lastHit = 0;
unsigned long lastRandomToggle = 0;
unsigned long lastStep = 0;
unsigned long lastXStep = 0;  // For smooth X-axis stepping in EASY mode
unsigned long lastYStep = 0;  // For smooth Y-axis stepping in MEDIUM mode
const unsigned long randomInterval = 2000;
unsigned long stepInterval = 100;
unsigned long xStepInterval = 500;  // Microseconds for smooth X-axis movement in EASY mode
unsigned long yStepInterval = 500;  // Microseconds for smooth Y-axis movement in MEDIUM mode

// SENSOR CALIBRATION VARIABLES - ADDED
bool calibrationMode = false;
int calibrationSamples = 100;  // Number of samples to take for calibration
int currentSample = 0;
unsigned long calibrationStartTime = 0;
const unsigned long calibrationDuration = 5000; // 5 seconds calibration

// Individual sensor thresholds (MUST be calibrated first!)
int sensor1Threshold = 0;  // Will be set during calibration 
int sensor2Threshold = 0;  // Will be set during calibration
int sensor3Threshold = 0;  // Will be set during calibration
bool sensorsCalibrated = false;  // Track if sensors have been calibrated

// Calibration data storage
long sensor1Sum = 0;
long sensor2Sum = 0;
long sensor3Sum = 0;
int sensor1Average = 0;
int sensor2Average = 0;
int sensor3Average = 0;

 // Threshold for hit detection
const unsigned long hitCooldown = 50; // ms cooldown between hits
bool shotReceived = false;  // Flag to track if SHOT was received from NodeMCU


unsigned long lastScoreUpdate = 0;
const unsigned long scoreUpdateInterval = 50;  // Update score every 500 ms

// Game state variables
int gameScore = 0;
bool showingCountdown = false;
unsigned long scoreDisplayEnd = 0;
bool scoreShowing = false;
bool countdownActive = false;  // Track if countdown is active
int countdownNumber = 0;       // Current countdown number
unsigned long countdownStart = 0;  // When countdown started

// Pause symbol matrix (1 = LED ON, 0 = LED OFF)
const uint8_t pauseSymbol[HEIGHT][WIDTH] = {
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 
  {0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0}, 
  {0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0}, 
  {0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0}, 
  {0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0}, 
  {0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0}, 
  {0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0}, 
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}  
};


// HIT Matrix Pattern
byte hitMatrix[HEIGHT][WIDTH] = {
  {1, 0, 0, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1, 1},
  {1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0},
  {1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0},
  {1, 1, 1, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0},
  {1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0},
  {1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0},
  {1, 0, 0, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1, 1},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
};

// Hit display timing
const unsigned long hitDisplayDuration = 500; // ms to show the HIT display
unsigned long hitDisplayEnd = 0;
bool hitShowing = false;

// Font and display functions
const uint8_t font5x7[][5] PROGMEM = {
  // space (32)
  {0x00,0x00,0x00,0x00,0x00}, // 32
  // '!' (33)
  {0x00,0x00,0x5F,0x00,0x00},
  // '"' (34)
  {0x00,0x07,0x00,0x07,0x00},
  // '#' (35)
  {0x14,0x7F,0x14,0x7F,0x14},
  // '$' (36)
  {0x24,0x2A,0x7F,0x2A,0x12},
  // '%' (37)
  {0x23,0x13,0x08,0x64,0x62},
  // '&' (38)
  {0x36,0x49,0x55,0x22,0x50},
  // ''' (39)
  {0x00,0x05,0x03,0x00,0x00},
  // '(' (40)
  {0x00,0x1C,0x22,0x41,0x00},
  // ')' (41)
  {0x00,0x41,0x22,0x1C,0x00},
  // '*' (42)
  {0x14,0x08,0x3E,0x08,0x14},
  // '+' (43)
  {0x08,0x08,0x3E,0x08,0x08},
  // ',' (44)
  {0x00,0x50,0x30,0x00,0x00},
  // '-' (45)
  {0x08,0x08,0x08,0x08,0x08},
  // '.' (46)
  {0x00,0x60,0x60,0x00,0x00},
  // '/' (47)
  {0x20,0x10,0x08,0x04,0x02},
  // '0' (48)
  {0x3E,0x51,0x49,0x45,0x3E},
  // '1' (49)
  {0x00,0x42,0x7F,0x40,0x00},
  // '2' (50)
  {0x42,0x61,0x51,0x49,0x46},
  // '3' (51)
  {0x21,0x41,0x45,0x4B,0x31},
  // '4' (52)
  {0x18,0x14,0x12,0x7F,0x10},
  // '5' (53)
  {0x27,0x45,0x45,0x45,0x39},
  // '6' (54)
  {0x3C,0x4A,0x49,0x49,0x30},
  // '7' (55)
  {0x01,0x71,0x09,0x05,0x03},
  // '8' (56)
  {0x36,0x49,0x49,0x49,0x36},
  // '9' (57)
  {0x06,0x49,0x49,0x29,0x1E},
  // ':' (58)
  {0x00,0x36,0x36,0x00,0x00},
  // ';' (59)
  {0x00,0x56,0x36,0x00,0x00},
  // '<' (60)
  {0x08,0x14,0x22,0x41,0x00},
  // '=' (61)
  {0x14,0x14,0x14,0x14,0x14},
  // '>' (62)
  {0x00,0x41,0x22,0x14,0x08},
  // '?' (63)
  {0x02,0x01,0x51,0x09,0x06},
  // '@' (64)
  {0x32,0x49,0x79,0x41,0x3E},
  // 'A' (65)
  {0x7E,0x11,0x11,0x11,0x7E},
  // 'B' (66)
  {0x7F,0x49,0x49,0x49,0x36},
  // 'C' (67)
  {0x3E,0x41,0x41,0x41,0x22},
  // 'D' (68)
  {0x7F,0x41,0x41,0x22,0x1C},
  // 'E' (69)
  {0x7F,0x49,0x49,0x49,0x41},
  // 'F' (70)
  {0x7F,0x09,0x09,0x09,0x01},
  // 'G' (71)
  {0x3E,0x41,0x49,0x49,0x7A},
  // 'H' (72)
  {0x7F,0x08,0x08,0x08,0x7F},
  // 'I' (73)
  {0x00,0x41,0x7F,0x41,0x00},
  // 'J' (74)
  {0x20,0x40,0x41,0x3F,0x01},
  // 'K' (75)
  {0x7F,0x08,0x14,0x22,0x41},
  // 'L' (76)
  {0x7F,0x40,0x40,0x40,0x40},
  // 'M' (77)
  {0x7F,0x02,0x0C,0x02,0x7F},
  // 'N' (78)
  {0x7F,0x04,0x08,0x10,0x7F},
  // 'O' (79)
  {0x3E,0x41,0x41,0x41,0x3E},
  // 'P' (80)
  {0x7F,0x09,0x09,0x09,0x06},
  // 'Q' (81)
  {0x3E,0x41,0x51,0x21,0x5E},
  // 'R' (82)
  {0x7F,0x09,0x19,0x29,0x46},
  // 'S' (83)
  {0x46,0x49,0x49,0x49,0x31},
  // 'T' (84)
  {0x01,0x01,0x7F,0x01,0x01},
  // 'U' (85)
  {0x3F,0x40,0x40,0x40,0x3F},
  // 'V' (86)
  {0x1F,0x20,0x40,0x20,0x1F},
  // 'W' (87)
  {0x7F,0x20,0x18,0x20,0x7F},
  // 'X' (88)
  {0x63,0x14,0x08,0x14,0x63},
  // 'Y' (89)
  {0x07,0x08,0x70,0x08,0x07},
  // 'Z' (90)
  {0x61,0x51,0x49,0x45,0x43}
};

// POWER-UP RED SPARKS FUNCTION - ADDED
void randomRedSparks(int duration_ms) {
  unsigned long start = millis();
  while (millis() - start < duration_ms) {
    int led = random(NUM_LEDS);
    strip.setPixelColor(led, strip.Color(255, 0, 0));  // Red spark
    strip.show();
    delay(20);
    strip.setPixelColor(led, 0);  // Turn off spark
  }
}

// SENSOR CALIBRATION FUNCTIONS - ADDED
void startSensorCalibration() {
  calibrationMode = true;
  currentSample = 0;
  sensor1Sum = 0;
  sensor2Sum = 0;
  sensor3Sum = 0;
  calibrationStartTime = millis();
  
  // Read sensors multiple times to check if they're working
  Serial.println("🔍 Testing sensor readings before calibration:");
  for(int i = 0; i < 5; i++) {
    int testSensor1 = analogRead(SENSOR1_PIN);
    int testSensor2 = analogRead(SENSOR2_PIN);
    int testSensor3 = analogRead(SENSOR3_PIN);
    Serial.println("  Test " + String(i+1) + ": S1=" + String(testSensor1) + ", S2=" + String(testSensor2) + ", S3=" + String(testSensor3));
    delay(200);
  }
  
  Serial.println("🎯 Auto-calibrating sensors to ambient light values...");
  Serial.println("📋 Calibrating to existing light conditions...");
  Serial.println("⏱ Calibration will run for 5 seconds");
  
  // NO LED DISPLAY during auto-calibration - keep it clear
}

void updateSensorCalibration() {
  if (!calibrationMode) return;
  
  // Force taking 100 readings regardless of time
  if (currentSample < calibrationSamples) {
    int sensor1Value = analogRead(SENSOR1_PIN);
    int sensor2Value = analogRead(SENSOR2_PIN);
    int sensor3Value = analogRead(SENSOR3_PIN);
    
    sensor1Sum += sensor1Value;
    sensor2Sum += sensor2Value;
    sensor3Sum += sensor3Value;
    currentSample++;
    
    // Print progress every 25 samples with actual values
    if (currentSample % 25 == 0) {
      Serial.println("📊 Auto-calibration progress: " + String(currentSample) + "/" + String(calibrationSamples) + " samples");
      Serial.println("    Current readings: S1=" + String(sensor1Value) + ", S2=" + String(sensor2Value) + ", S3=" + String(sensor3Value));
    }
    
    delay(50); // Small delay between samples
  } else {
    // Finished taking 100 samples
    finishSensorCalibration();
  }
}

void finishSensorCalibration() {
  calibrationMode = false;
  
  // Calculate averages from the 100 samples
  sensor1Average = sensor1Sum / calibrationSamples;
  sensor2Average = sensor2Sum / calibrationSamples;
  sensor3Average = sensor3Sum / calibrationSamples;
  
  Serial.println("📊 Calibration completed with " + String(calibrationSamples) + " samples");
  Serial.println("📊 Total sums: S1=" + String(sensor1Sum) + ", S2=" + String(sensor2Sum) + ", S3=" + String(sensor3Sum));
  
  // Set thresholds 
  sensor1Threshold = sensor1Average + 20;
  sensor2Threshold = sensor2Average + 20;
  sensor3Threshold = sensor3Average + 15;
  
  // Mark sensors as calibrated
  sensorsCalibrated = true;
  
  // Print calibration results
  Serial.println("✅ Auto-calibration completed!");
  Serial.println("📈 Ambient Light Calibration Results:");
  Serial.println("  Sensor 1 (A13): Ambient=" + String(sensor1Average) + " → Threshold=" + String(sensor1Threshold));
  Serial.println("  Sensor 2 (A14): Ambient=" + String(sensor2Average) + " → Threshold=" + String(sensor2Threshold));
  Serial.println("  Sensor 3 (A15): Ambient=" + String(sensor3Average) + " → Threshold=" + String(sensor3Threshold));
  Serial.println("🎮 Sensors ready - Game can now be started!");
  
  // NO LED DISPLAY MESSAGE - keep display clear for game
}

int getLedIndex(int row, int col) {
  if (row % 2 == 0) {
    return row * WIDTH + (WIDTH - 1 - col);
  } else {
    return row * WIDTH + col;
  }
}


// Non-blocking scroll text functions
void startScrollText(const char* msg, uint32_t color, int delayMs) {
  scrollingActive = true;
  scrollStartTime = millis();
  scrollOffset = 0;
  scrollMessage = String(msg);
  scrollColor = color;
  scrollDelayMs = delayMs;
  lastScrollUpdate = millis();
  
  Serial.println("🔄 Started non-blocking scroll text: " + scrollMessage);
}

void updateScrollText() {
  if (!scrollingActive) return;
  
  // Check if it's time to update the scroll
  if (millis() - lastScrollUpdate < scrollDelayMs) {
    return;
  }
  
  lastScrollUpdate = millis();
  
  int charWidth = 5;
  int space = 1;
  int fullCharWidth = charWidth + space;
  int messageCols = scrollMessage.length() * fullCharWidth;
  int totalScroll = messageCols + WIDTH;
  
  // Check if scrolling is complete
  if (scrollOffset >= totalScroll) {
    scrollingActive = false;
    strip.clear();
    strip.show();
    Serial.println("✅ Scroll text completed");
    return;
  }
  
  // Allow interruption for important game states (pause, countdown, game active)
  if (scrollMessage == "SMART SHOOTING GALLERY " && 
      (Serial.available() || Serial1.available() || gamePaused || countdownActive || gameActive)) {
    scrollingActive = false;
    return;
  }
  
  // Render the current frame
  strip.clear();
  for (int x = 0; x < WIDTH; x++) {
    int virtualCol = scrollOffset - (WIDTH - 1 - x);
    if (virtualCol < 0) continue;
    
    int charPos = virtualCol / fullCharWidth;
    int colInChar = virtualCol % fullCharWidth;
    
    if (colInChar < charWidth) {
      if (charPos < scrollMessage.length()) {
        char c = scrollMessage[charPos];
        if (c >= 32 && c <= 90) {
          uint8_t fontCol = pgm_read_byte_near(font5x7[c - 32] + colInChar);
          for (int row = 0; row < HEIGHT; row++) {
            if (fontCol & (1 << row)) {
              int idx = getLedIndex(row, x);
              strip.setPixelColor(idx, scrollColor);
            }
          }
        }
      }
    }
  }
  strip.show();
  scrollOffset++;
}

//scrolltext function (kept for backward compatibility but now calls non-blocking version)
void scrollText(const char* msg, uint32_t color, int delayMs) {
  int charWidth = 5;
  int space = 1;
  int fullCharWidth = charWidth + space;
  int messageCols = strlen(msg) * fullCharWidth;
  int totalScroll = messageCols + WIDTH;

  for (int offset = 0; offset < totalScroll; offset++) {
    strip.clear();
    for (int x = 0; x < WIDTH; x++) {
      int virtualCol = offset - (WIDTH - 1 - x);
      if (virtualCol < 0) continue;
      int charPos = virtualCol / fullCharWidth;
      int colInChar = virtualCol % fullCharWidth;
      if (colInChar < charWidth) {
        if (msg[charPos] != '\0') {
          char c = msg[charPos];
          if (c >= 32 && c <= 90) {
            uint8_t fontCol = pgm_read_byte_near(font5x7[c - 32] + colInChar);
            for (int row = 0; row < HEIGHT; row++) {
              if (fontCol & (1 << row)) {
                int idx = getLedIndex(row, x);
                strip.setPixelColor(idx, color);
              }
            }
          }
        }
      }
    }
    strip.show();
    delay(delayMs);
    
    // Allow interruption for important game states (pause, countdown, game active)
    if (strcmp(msg, "SMART SHOOTING GALLERY ") == 0 && 
        (Serial.available() || Serial1.available() || gamePaused || countdownActive || gameActive)) {
      break;
    }
  }
}
//Dispaly hit 
void showHit() {
  for (int row = 0; row < HEIGHT; row++) {
    for (int col = 0; col < WIDTH; col++) {
      int index = getLedIndex(row, col);
      if (hitMatrix[row][col] == 1) {
        strip.setPixelColor(index, strip.Color(0, 255, 0));  
      } else {
        strip.setPixelColor(index, strip.Color(0, 0, 0));
      }
    }
  }
  strip.show();
}

// Static score display function - no scrolling
void showScore(int score, uint32_t color) {
  strip.clear();
  
  // Convert score to string
  char scoreText[8];
  snprintf(scoreText, sizeof(scoreText), "%d", score);
  
  // Display score statically in center
  int startX = (WIDTH - strlen(scoreText) * 6) / 2; // Center the text
  if (startX < 0) startX = 0;
  
  for (int charIndex = 0; charIndex < strlen(scoreText); charIndex++) {
    char c = scoreText[charIndex];
    if (c >= '0' && c <= '9') {
      uint8_t* fontData = (uint8_t*)font5x7[c - 32];
      
      for (int col = 0; col < 5; col++) {
        int x = startX + charIndex * 6 + col;
        if (x >= WIDTH) break;
        
        uint8_t fontCol = pgm_read_byte_near(fontData + col);
        for (int row = 0; row < HEIGHT; row++) {
          if (fontCol & (1 << row)) {
            int idx = getLedIndex(row, x);
            strip.setPixelColor(idx, color);
          }
        }
      }
    }
  }
  
  strip.show();
}

void showPause() {
  strip.clear();
  
  // Use the pause symbol matrix pattern
  for (int row = 0; row < HEIGHT; row++) {
    for (int col = 0; col < WIDTH; col++) {
      int ledIndex = getLedIndex(row, col);
      if (pauseSymbol[row][col] == 1) {
        strip.setPixelColor(ledIndex, strip.Color(255, 255, 0)); // Yellow color
      } else {
        strip.setPixelColor(ledIndex, 0); // Turn off
      }
    }
  }
  
  strip.show();
}

// Countdown display function
void showCountdown(int number) {
  strip.clear();
  
  // Convert number to string
  char countText[2];
  snprintf(countText, sizeof(countText), "%d", number);
  
  // Display countdown number large and centered
  int startX = (WIDTH - 5) / 2; // Center single digit (5 pixels wide)
  
  if (number >= 1 && number <= 9) {
    uint8_t* fontData = (uint8_t*)font5x7[countText[0] - 32];
    
    for (int col = 0; col < 5; col++) {
      int x = startX + col;
      if (x >= WIDTH) break;
      
      uint8_t fontCol = pgm_read_byte_near(fontData + col);
      for (int row = 0; row < HEIGHT; row++) {
        if (fontCol & (1 << row)) {
          int idx = getLedIndex(row, x);
          // Use different colors for different numbers
          if (number == 5) {
            strip.setPixelColor(idx, strip.Color(0, 0, 255)); // Magenta for 5
          } else if (number == 4) {
            strip.setPixelColor(idx, strip.Color(0, 0, 255)); // Red for 4
          } else if (number == 3) {
            strip.setPixelColor(idx, strip.Color(0, 0, 255)); // Orange for 3
          } else if (number == 2) {
            strip.setPixelColor(idx, strip.Color(0, 0, 255)); // Yellow for 2
          } else if (number == 1) {
            strip.setPixelColor(idx, strip.Color(0, 0, 255)); // Green for 1
          }
        }
      }
    }
  }
  
  strip.show();
}

//DFPlayer Mini Functions
void sendSoftReset() {
  uint8_t resetCmd[] = {
    0x7E, 0xFF, 0x06, 0x0C, 0x00,
    0x00, 0x00, 0xFF, 0xF2, 0xEF
  };
  DFPLAYER_SERIAL.write(resetCmd, sizeof(resetCmd));
}

void sendSetVolume(uint8_t volume) {
  if (volume > 30) volume = 15;
  uint8_t volumeCmd[10] = {
    0x7E, 0xFF, 0x06, 0x06, 0x00,
    0x00, volume, 0x00, 0x00, 0xEF
  };
  
  uint16_t checksum = 0 - (volumeCmd[1] + volumeCmd[2] + volumeCmd[3] + volumeCmd[4] + volumeCmd[5] + volumeCmd[6]);
  volumeCmd[7] = (checksum >> 8) & 0xFF;
  volumeCmd[8] = checksum & 0xFF;
  DFPLAYER_SERIAL.write(volumeCmd, sizeof(volumeCmd));
}

void sendPlayTrack(uint16_t track) {
  uint8_t highByte = (track >> 8) & 0xFF;
  uint8_t lowByte = track & 0xFF;
  uint8_t playCmd[10] = {
    0x7E, 0xFF, 0x06, 0x03, 0x00,
    highByte, lowByte, 0x00, 0x00, 0xEF
  };
  uint16_t checksum = 0 - (playCmd[1] + playCmd[2] + playCmd[3] + playCmd[4] + playCmd[5] + playCmd[6]);
  playCmd[7] = (checksum >> 8) & 0xFF;
  playCmd[8] = checksum & 0xFF;
  DFPLAYER_SERIAL.write(playCmd, sizeof(playCmd));
}

void setup() {
  Serial.begin(9600);
  Serial1.begin(9600);
  Serial.println("🚀 Starting Arduino Mega Motor Control...");

  pinMode(X_STEP_PIN, OUTPUT);
  pinMode(X_DIR_PIN, OUTPUT);
  pinMode(Y_STEP_PIN, OUTPUT);
  pinMode(Y_DIR_PIN, OUTPUT);
  pinMode(ENABLE_PIN, OUTPUT);
  digitalWrite(ENABLE_PIN, HIGH); // Start with motors disabled
  pinMode(mosfetpin,OUTPUT);//mosfet pin
  digitalWrite(X_DIR_PIN, xDirection);
  digitalWrite(Y_DIR_PIN, yDirection);

  pinMode(X_LIMIT_SWITCH_PIN, INPUT_PULLUP);
  pinMode(Y_LIMIT_SWITCH_PIN, INPUT_PULLUP);
  pinMode(SENSOR1_PIN, INPUT);
  pinMode(SENSOR2_PIN, INPUT);
  pinMode(SENSOR3_PIN, INPUT);

  // Test sensor readings immediately after pin setup
  Serial.println("🔧 Testing sensor connections...");
  delay(100); // Small delay after pin setup
  int testRead1 = analogRead(SENSOR1_PIN);
  int testRead2 = analogRead(SENSOR2_PIN);
  int testRead3 = analogRead(SENSOR3_PIN);
  Serial.println("📊 Immediate sensor test: S1=" + String(testRead1) + ", S2=" + String(testRead2) + ", S3=" + String(testRead3));

  // Initialize NeoPixel LED matrix
  strip.begin();
  strip.setBrightness(100);
  strip.show(); // Initialize all LEDs to off
  
  // Initialize DFPlayer Mini FIRST - MOVED HERE
  Serial.println("🎵 Initializing DFPlayer Mini...");
  DFPLAYER_SERIAL.begin(9600);
  delay(1000);        // Longer delay for initialization
  
  Serial.println("🔄 Sending soft reset to DFPlayer...");
  sendSoftReset();    // Soft reset DFPlayer Mini
  delay(2000);        // Wait longer for reset to complete
  
  Serial.println("🔊 Setting volume to 25...");
  sendSetVolume(25);  // Higher volume (25 out of max 30)
  delay(1000);        // Longer delay after volume setting
  
  // POWER-UP RED SPARKS EFFECT WITH SOUND - NOW WORKS
  Serial.println("🔴 Machine Power Up - Red Sparks Effect with Sound");
  Serial.println("🎵 Sending play command for track 1...");
  sendPlayTrack(11);   // Play startup sound (track 1) during red sparks
  delay(500);         // Give command time to process
  Serial.println("🔴 Starting red sparks...");
  randomRedSparks(10000); // 12 seconds of red sparks
  strip.clear();
  strip.show();
  
  // Start scrolling text on power up
  scrollText("SMART SHOOTING GALLERY ", strip.Color(0, 255, 0), 90);

  randomSeed(analogRead(A0));

  setGameModeSettings("easy", 30, "linear", 10, 1500);

  Serial.println("✅ Arduino Mega Motor Control Ready");
  Serial.println("💡 Starting automatic sensor calibration...");
  
  // Wait a moment for sensors to stabilize before calibration
  delay(1000);
  
  // AUTO-START CALIBRATION ON POWER UP
  startSensorCalibration();
  
  // WAIT FOR CALIBRATION TO COMPLETE BEFORE CONTINUING - FIXED
  Serial.println("⏳ Waiting for sensor calibration to complete...");
  while (calibrationMode) {
    updateSensorCalibration();
    delay(50);
  }
  
  Serial.println("📋 Available commands: ENABLE_MOTORS, DISABLE_MOTORS, STATUS, TEST_MOTORS, CALIBRATE_SENSORS, SHOW_SENSOR_VALUES");
  Serial.println("🎮 System ready - Game can now be started!");
}

void processCommand(String command) {
  Serial.println("📥 Received: " + command);

  if (command == "ENABLE_MOTORS") {
    if (!gamePaused) {  // Only enable if not paused
      enableMotors();
      gameActive = true;
      Serial.println("🚀 Motors enabled via command");
    } else {
      Serial.println("⏸ Cannot enable motors - Game is paused");
    }
  }
  else if (command == "DISABLE_MOTORS") {
    disableMotors();
    gameActive = false;
    Serial.println("🛑 Motors disabled via command");
  }

  else if(command == "PLAY_AGAIN"){
    // Check if sensors are calibrated first
    if (!sensorsCalibrated) {
      Serial.println("⚠ CANNOT START GAME - Sensors not calibrated!");
      Serial.println("🎯 Please use CALIBRATE_SENSORS command first before starting the game.");
      return;
    }
    
    // Stop any active scrolling
scrollingActive = false;
    gamePaused = false;
    gameScore = 0;
    gameActive = false;

    strip.clear();
    strip.show();
    Serial.println("🎮 Game start requested - Starting countdown...");
    Serial.println("🎮 Game Status: Started=" + String(gameStarted) + ", Paused=" + String(gamePaused) + ", Active=" + String(gameActive));
  }
  else if (command == "GAME_START") {
    // Check if sensors are calibrated first
    if (!sensorsCalibrated) {
      Serial.println("⚠ CANNOT START GAME - Sensors not calibrated!");
      Serial.println("🎯 Please use CALIBRATE_SENSORS command first before starting the game.");
      return;
    }
    
    gameStarted = true;
    gamePaused = false;  // Clear any previous pause state
    gameModeChosen = true;
    gameScore = 0;
    // Stop any active scrolling
scrollingActive = false;
     strip.clear();
    strip.show();
    // Start countdown
    countdownActive = true;
    gameActive = false;
    countdownStart = millis();
    countdownNumber = 5;
    showCountdown(5);
    sendPlayTrack(5);
    
    Serial.println("🎮 Game start requested - Starting countdown...");
    Serial.println("🎮 Game Status: Started=" + String(gameStarted) + ", Paused=" + String(gamePaused) + ", Active=" + String(gameActive));
  }
  else if (command == "GAME_STOP") {
    gameActive = false;
    gameStarted = false;
    gamePaused = false;
    countdownActive = false;
    gameModeChosen = false;
    
    scrollingActive = false;
    strip.clear();
    strip.show();
    // Play sound track (non-blocking)
    sendPlayTrack(6); 
    
    // Start non-blocking scroll text
    startScrollText("GAME OVER ", strip.Color(255, 0, 0), 90);
    disableMotors(); 
    hitShowing = false;
    
    Serial.println("⏹ Game stopped - Final Score: " + String(gameScore));
    Serial.println("🎮 Game Status: Started=" + String(gameStarted) + ", Paused=" + String(gamePaused) + ", Active=" + String(gameActive));
  }
  else if (command == "GAME_PAUSE") {
    Serial.println("Game Started: "+String(gameStarted));
    if (gameStarted || gameActive || countdownActive) {
      gamePaused = true;
      // Immediately disable motors
      if (motorsEnabled) {
        digitalWrite(ENABLE_PIN, HIGH);
        motorsEnabled = false;
        Serial.println("⏸ Motors disabled due to pause");
      }
      
      showPause();
      Serial.println("⏸ Game paused");
      Serial.println("🎮 Game Status: Started=" + String(gameStarted) + ", Paused=" + String(gamePaused) + ", Active=" + String(gameActive));
    } else {
      Serial.println("⚠ Cannot pause - No active game to pause");
    }
  }
  else if (command == "GAME_RESUME") {
    if (gamePaused) {
      gamePaused = false;
      
      // Handle different resume scenarios
      if (gameStarted && !gameActive && !countdownActive) {
       
        Serial.println("▶ Game resumed");
      } 
      else if (gameActive) {
        // Resume active game
        enableMotors();  // Re-enable motors
        showScore(gameScore, strip.Color(255, 255, 0));
        lastScoreUpdate = millis();
        Serial.println("▶ Motors re-enabled");
      }
      
      Serial.println("▶ Game resumed");
      Serial.println("🎮 Game Status: Started=" + String(gameStarted) + ", Paused=" + String(gamePaused) + ", Active=" + String(gameActive));
    } else {
      Serial.println("⚠ Cannot resume - Game is not paused");
    }
  }
  else if (command == "GAME_RESET") {
    resetGame();
    gameStarted = false;
    gamePaused = false;
    countdownActive = false;
    gameModeChosen = false;
    gameScore = 0;
    hitShowing = false;
    
    // Clear display
    strip.clear();
    strip.show();
    
    Serial.println("🔄 Game reset - Score reset to 0");
    Serial.println("🎮 Game Status: Started=" + String(gameStarted) + ", Paused=" + String(gamePaused) + ", Active=" + String(gameActive));
  }
  else if (command.startsWith("MODE:easy")) {
    setGameModeSettings("easy", 30, "linear", 10, 1500);
    gameModeChosen = true;
    Serial.println("✅ Switched to EASY mode");
  }
  else if (command.startsWith("MODE:medium")) {
    setGameModeSettings("medium", 50, "wave", 20, 1200);
    gameModeChosen = true;
    Serial.println("✅ Switched to MEDIUM mode");
  }
  else if (command.startsWith("MODE:hard")) {
    setGameModeSettings("hard", 80, "random", 30, 800);
    gameModeChosen = true;
    Serial.println("✅ Switched to HARD mode");
  }
  else if (command == "STATUS") {
    Serial.println("📊 System Status:");
    Serial.println("  Motors Enabled: " + String(motorsEnabled));
    Serial.println("  Game Started: " + String(gameStarted));
    Serial.println("  Game Active: " + String(gameActive));
    Serial.println("  Game Paused: " + String(gamePaused));
    Serial.println("  Countdown Active: " + String(countdownActive));
    Serial.println("  Current Mode: " + currentGameMode);
    Serial.println("  Motor Speed: " + String(currentSettings.motorSpeed));
    Serial.println("  Pattern: " + currentSettings.pattern);
    Serial.println("  Step Interval: " + String(stepInterval) + " ms");
    Serial.println("  Enable Pin State: " + String(digitalRead(ENABLE_PIN) == LOW ? "ENABLED" : "DISABLED"));
    Serial.println("  Current Score: " + String(gameScore));
    if (sensorsCalibrated) {
      Serial.println("  Sensor Thresholds - S1: " + String(sensor1Threshold) + ", S2: " + String(sensor2Threshold) + ", S3: " + String(sensor3Threshold));
      Serial.println("  ✅ Sensors calibrated and ready");
    } else {
      Serial.println("  ⚠ Sensors NOT calibrated - Use CALIBRATE_SENSORS command first!");
    }
  }
  else if (command == "TEST_MOTORS") {
    if (!gamePaused) {  // Only allow motor test if not paused
      Serial.println("🧪 Testing motors...");
      bool wasEnabled = motorsEnabled;
      bool wasActive = gameActive;
      
      motorsEnabled = true;
      gameActive = true;
      digitalWrite(ENABLE_PIN, LOW);
      
      Serial.println("Testing X motor (50 steps)...");
      for (int i = 0; i < 50; i++) {
        stepMotor(X_STEP_PIN, 500);
        delay(20);
      }
      
      Serial.println("Testing Y motor (50 steps)...");
      for (int i = 0; i < 50; i++) {
        stepMotor(Y_STEP_PIN, 500);
        delay(20);
      }
      
      motorsEnabled = wasEnabled;
      gameActive = wasActive;
      if (!motorsEnabled) digitalWrite(ENABLE_PIN, HIGH);
      
      Serial.println("✅ Motor test complete");
    } else {
      Serial.println("⏸ Cannot test motors - Game is paused");
    }
  }
  else if (command.startsWith("HELLO_FROM_NODEMCU")) {
    Serial.println("👋 Hello received from NodeMCU - Communication working!");
  }
  else if (command.startsWith("ECHO:")) {
    Serial.println("📨 Echo received: " + command.substring(5));
  }
  else if (command == "CALIBRATE_SENSORS") {
    if (!gameActive && !gamePaused) {
      startSensorCalibration();
    } else {
      Serial.println("⚠ Cannot calibrate - Stop the game first");
    }
  }
  else if (command == "SHOW_SENSOR_VALUES") {
    int sensor1Value = analogRead(SENSOR1_PIN);
    int sensor2Value = analogRead(SENSOR2_PIN);
    int sensor3Value = analogRead(SENSOR3_PIN);
    
    Serial.println("📊 Current Sensor Readings:");
    if (sensorsCalibrated) {
      Serial.println("  Sensor 1 (A13): " + String(sensor1Value) + " (Threshold: " + String(sensor1Threshold) + ")");
      Serial.println("  Sensor 2 (A14): " + String(sensor2Value) + " (Threshold: " + String(sensor2Threshold) + ")");
      Serial.println("  Sensor 3 (A15): " + String(sensor3Value) + " (Threshold: " + String(sensor3Threshold) + ")");
      Serial.println("  ✅ Sensors are calibrated and ready!");
    } else {
      Serial.println("  Sensor 1 (A13): " + String(sensor1Value) + " (Threshold: NOT SET)");
      Serial.println("  Sensor 2 (A14): " + String(sensor2Value) + " (Threshold: NOT SET)");
      Serial.println("  Sensor 3 (A15): " + String(sensor3Value) + " (Threshold: NOT SET)");
      Serial.println("  ⚠ Sensors NOT calibrated! Use CALIBRATE_SENSORS command first.");
    }
  }
  else if (command == "SHOT") {
    if (!sensorsCalibrated) {
      Serial.println("🎯 SHOT received but sensors not calibrated - Cannot detect hits!");
      Serial.println("⚠ Use CALIBRATE_SENSORS command first.");
      shotReceived = false;
      return;
    }
    
    if (!gamePaused && gameActive && !countdownActive) {
      Serial.println("🎯 SHOT received from NodeMCU - Ready to detect hits");
      shotReceived = true;
    } else {
      Serial.println("🎯 SHOT received but game is paused or not active - Ignoring");
      shotReceived = false;
    }
  }
  else {
    Serial.println("❓ Unknown command format: " + command);
  }
}

void setGameModeSettings(String gameMode, int motorSpeed, String pattern, int acceleration, int targetSpeed) {
  currentGameMode = gameMode;
  currentSettings.motorSpeed = motorSpeed;
  currentSettings.pattern = pattern;
  currentSettings.acceleration = acceleration;
  currentSettings.targetSpeed = targetSpeed;

  // Map motorSpeed to different intervals for each mode
  if (gameMode == "easy") {
    xStepInterval = 500;  // Microseconds - fast movement
  }
  else if (gameMode == "medium") {
    xStepInterval = 500;  // Microseconds - fast movement
    yStepInterval = 500;  // Microseconds - fast movement
  }
  else if (gameMode == "hard") {
    xStepInterval = 500;  // Microseconds - fast movement
    yStepInterval = 500;  // Microseconds - fast movement
  }

  lastRandomToggle = millis();
  lastStep = millis();
  lastXStep = micros();  // Initialize X-axis timing
  lastYStep = micros();  // Initialize Y-axis timing

  if (pattern == "random") {
    xDirection = random(0, 2) ? HIGH : LOW;
    yDirection = random(0, 2) ? HIGH : LOW;
    digitalWrite(X_DIR_PIN, xDirection);
    digitalWrite(Y_DIR_PIN, yDirection);
  }

  Serial.println("🎯 Game mode configured:");
  Serial.println("  Mode: " + gameMode);
  Serial.println("  Motor speed: " + String(motorSpeed));
  
  if (gameMode == "easy") {
    Serial.println("  X-axis step interval: " + String(xStepInterval) + "us (Fast movement)");
  }
  else if (gameMode == "medium") {
    Serial.println("  X-axis step interval: " + String(xStepInterval) + "us (Fast movement)");
    Serial.println("  Y-axis step interval: " + String(yStepInterval) + "us (Fast movement)");
  }
  else if (gameMode == "hard") {
    Serial.println("  X-axis step interval: " + String(xStepInterval) + "us (Fast movement)");
    Serial.println("  Y-axis step interval: " + String(yStepInterval) + "us (Fast movement)");
  }
  
  Serial.println("  Pattern: " + pattern);
  Serial.println("  Acceleration: " + String(acceleration));
  Serial.println("  Target speed: " + String(targetSpeed));
}

void enableMotors() {
  motorsEnabled = true;
  digitalWrite(ENABLE_PIN, LOW);  // LOW = enabled for most stepper drivers
  Serial.println("🚀 Motors enabled - Enable pin set to LOW");
}

void disableMotors() {
  motorsEnabled = false;
  digitalWrite(ENABLE_PIN, HIGH);  // HIGH = disabled
  Serial.println("🛑 Motors disabled - Enable pin set to HIGH");
}

void resetGame() {
  gameActive = false;
  motorsEnabled = false;
  digitalWrite(ENABLE_PIN, HIGH);

  xDirection = HIGH;
  yDirection = HIGH;
  digitalWrite(X_DIR_PIN, xDirection);
  digitalWrite(Y_DIR_PIN, yDirection);

  lastRandomToggle = millis();
  lastStep = millis();
  lastXStep = micros();
  lastYStep = micros();
  shotReceived = false;  // Reset shot flag on game reset
  strip.clear();
  strip.show();
  Serial.println("🔄 Game reset");
}

void updateMotorMovement() {
  if (currentSettings.pattern == "linear") {
    updateLinearMovement();  // EASY mode
  } else if (currentSettings.pattern == "wave") {
    updateWaveMovement();    // MEDIUM mode
  } else if (currentSettings.pattern == "random") {
    updateRandomMovement();  // HARD mode
  }
}

void updateRandomMovement() {
  // Random direction change every 2 seconds
  if (millis() - lastRandomToggle > randomInterval) {
    xDirection = random(0, 2) ? HIGH : LOW;
    yDirection = random(0, 2) ? HIGH : LOW;
    digitalWrite(X_DIR_PIN, xDirection);
    digitalWrite(Y_DIR_PIN, yDirection);
    lastRandomToggle = millis();
    Serial.println("🎲 HARD: Random direction change");
  }

  // X-axis movement using microsecond timing
  if (micros() - lastXStep >= xStepInterval) {
    lastXStep = micros();
    checkLimitSwitchToggle(X_LIMIT_SWITCH_PIN, xSwitchPrev, xDirection, X_DIR_PIN);
    
    // Fast step pulse for X-axis
    digitalWrite(X_STEP_PIN, HIGH);
    delayMicroseconds(2);
    digitalWrite(X_STEP_PIN, LOW);
  }
  
  // Y-axis movement using microsecond timing
  if (micros() - lastYStep >= yStepInterval) {
    lastYStep = micros();
    checkLimitSwitchToggle(Y_LIMIT_SWITCH_PIN, ySwitchPrev, yDirection, Y_DIR_PIN);
    
    // Fast step pulse for Y-axis
    digitalWrite(Y_STEP_PIN, HIGH);
    delayMicroseconds(2);
    digitalWrite(Y_STEP_PIN, LOW);
    
    static unsigned long stepCount = 0;
    if (++stepCount % 1000 == 0) {
      Serial.println("🔄 HARD: Fast random movement");
    }
  }
}

void stepMotor(int pin, int speedDelay) {
  digitalWrite(pin, HIGH);
  delayMicroseconds(speedDelay);
  digitalWrite(pin, LOW);
  delayMicroseconds(speedDelay);
}

void updateLinearMovement() {
  // EASY mode - X-axis only movement
  if (micros() - lastXStep >= xStepInterval) {
    lastXStep = micros();
    
    // Check limit switch and reverse direction if needed
    checkLimitSwitchToggle(X_LIMIT_SWITCH_PIN, xSwitchPrev, xDirection, X_DIR_PIN);
    
    // Fast step pulse
    digitalWrite(X_STEP_PIN, HIGH);
    delayMicroseconds(2);  // Short pulse width for fast operation
    digitalWrite(X_STEP_PIN, LOW);
    
    static unsigned long stepCount = 0;
    if (++stepCount % 1000 == 0) {
      Serial.println("🔄 EASY: Fast smooth X-axis movement");
    }
  }
}

void updateWaveMovement() {
  // MEDIUM mode - Both X and Y axis movement
  
  // X-axis movement
  if (micros() - lastXStep >= xStepInterval) {
    lastXStep = micros();
    checkLimitSwitchToggle(X_LIMIT_SWITCH_PIN, xSwitchPrev, xDirection, X_DIR_PIN);
    
    // Fast step pulse for X-axis
    digitalWrite(X_STEP_PIN, HIGH);
    delayMicroseconds(2);
    digitalWrite(X_STEP_PIN, LOW);
  }
  
  // Y-axis movement
  if (micros() - lastYStep >= yStepInterval) {
    lastYStep = micros();
    checkLimitSwitchToggle(Y_LIMIT_SWITCH_PIN, ySwitchPrev, yDirection, Y_DIR_PIN);
    
    // Fast step pulse for Y-axis
    digitalWrite(Y_STEP_PIN, HIGH);
    delayMicroseconds(2);
    digitalWrite(Y_STEP_PIN, LOW);
    
    static unsigned long stepCount = 0;
    if (++stepCount % 1500 == 0) {
      Serial.println("🔄 MEDIUM: Fast wave movement");
    }
  }
}

void checkLimitSwitchToggle(int pin, bool &prev, bool &dir, int dirPin) {
  bool pressed = (digitalRead(pin) == LOW);
  if (pressed && !prev) {
    dir = !dir;
    digitalWrite(dirPin, dir);
    prev = true;
    Serial.print("🔄 Limit switch hit on pin ");
    Serial.print(pin);
    Serial.println(" - Direction reversed");
  }
  if (!pressed) prev = false;
}

void loop() {
  // Update sensor calibration if active - PRIORITY FIRST
  if (calibrationMode) {
    updateSensorCalibration();
    // Continue with rest of loop - don't return, let other functions work
  }

  // Read all three sensors
  int sensor1Value = analogRead(SENSOR1_PIN);
  int sensor2Value = analogRead(SENSOR2_PIN);
  int sensor3Value = analogRead(SENSOR3_PIN);

 
  // Hit detection logic - ONLY WORKS AFTER CALIBRATION
  if (shotReceived && !gamePaused && gameActive && !countdownActive && millis() - lastHit > hitCooldown) {
    // Check if sensors are calibrated first
    if (!sensorsCalibrated) {
      Serial.println("⚠ CANNOT DETECT HITS - Sensors not calibrated! Use CALIBRATE_SENSORS command first.");
      shotReceived = false;
      return;
    }
    
    if (sensor1Value > sensor1Threshold) {
      Serial.println("💥 Hit Detected on Sensor 1! Value: " + String(sensor1Value) + " > Threshold: " + String(sensor1Threshold));
      Serial1.println("HIT1");
      gameScore += 10;  // Hit1 = 10 points
      showHit();
      hitDisplayEnd = millis() + hitDisplayDuration;
      hitShowing = true;
      sendPlayTrack(1);  // Play hit sound
      digitalWrite(mosfetpin, HIGH); //12v Led strip
      lastHit = millis();
      shotReceived = false;  // Reset flag after hit detection
    } 
    else if (sensor2Value > sensor2Threshold) {
      Serial.println("💥 Hit Detected on Sensor 2! Value: " + String(sensor2Value) + " > Threshold: " + String(sensor2Threshold));
      Serial1.println("HIT2");
      gameScore += 5;   // Hit2 = 5 points
      showHit();
      hitDisplayEnd = millis() + hitDisplayDuration;
      hitShowing = true;
      sendPlayTrack(1);  // Play hit sound
      digitalWrite(mosfetpin, HIGH); //12v Led strip
      lastHit = millis();
      shotReceived = false;  // Reset flag after hit detection
    } 
    else if (sensor3Value > sensor3Threshold) {
      Serial.println("💥 Hit Detected on Sensor 3! Value: " + String(sensor3Value) + " > Threshold: " + String(sensor3Threshold));
      Serial1.println("HIT3");
      gameScore += 2;   // Hit3 = 2 points
      showHit();
      hitDisplayEnd = millis() + hitDisplayDuration;
      hitShowing = true;
      sendPlayTrack(1);  // Play hit sound
      digitalWrite(mosfetpin, HIGH); //12v Led strip
      lastHit = millis();
      shotReceived = false;  // Reset flag after hit detection
    }
    else {
      // SHOT was fired but no hit detected - this is a MISS
      Serial.println("❌ MISS - Shot fired but no target hit!");
      Serial.println("  Sensor 1: " + String(sensor1Value) + " <= " + String(sensor1Threshold));
      Serial.println("  Sensor 2: " + String(sensor2Value) + " <= " + String(sensor2Threshold));
      Serial.println("  Sensor 3: " + String(sensor3Value) + " <= " + String(sensor3Threshold));
      Serial1.println("MISS");
      // sendPlayTrack(2);  // Play miss sound
      shotReceived = false;  // Reset flag after miss detection
    }
  }

  // Handle commands from Serial (USB) or Serial1 (NodeMCU)
  if (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim();
    processCommand(command);
  }

  if (Serial1.available()) {
    String command = Serial1.readStringUntil('\n');
    command.trim();
    processCommand(command);
  }

// Handle countdown logic (pause can interrupt countdown)
  if (countdownActive && !gamePaused) {
    unsigned long elapsed = millis() - countdownStart;
    
    if (elapsed < 1000) {
      // Show "5" for first second
      if (countdownNumber != 5) {
        countdownNumber = 5;
        showCountdown(5);
        Serial.println("⏰ Countdown: 5");
      }
    } else if (elapsed < 2000) {
      // Show "4" for second second
      if (countdownNumber != 4) {
        countdownNumber = 4;
        showCountdown(4);
        Serial.println("⏰ Countdown: 4");
      }
    } else if (elapsed < 3000) {
      // Show "3" for third second
      if (countdownNumber != 3) {
        countdownNumber = 3;
        showCountdown(3);
        Serial.println("⏰ Countdown: 3");
      }
    } else if (elapsed < 4000) {
      // Show "2" for fourth second
      if (countdownNumber != 2) {
        countdownNumber = 2;
        showCountdown(2);
        Serial.println("⏰ Countdown: 2");
      }
    } else if (elapsed < 5000) {
      // Show "1" for fifth second
      if (countdownNumber != 1) {
        countdownNumber = 1;
        showCountdown(1);
        Serial.println("⏰ Countdown: 1");
      }
    } else if (elapsed < 6000) {
      // Show "FIRE!" for sixth second
      if (countdownNumber != 0) {
        countdownNumber = 0;
        startScrollText("FIRE ", strip.Color(255, 0, 0), 90);
        Serial.println("⏰ FIRE!");
      }
    } else {
      // Wait for FIRE text to finish scrolling before starting game
      if (!scrollingActive) {
        // Countdown finished, start the actual game
        countdownActive = false;
        gameActive = true;
        enableMotors();
        showScore(gameScore, strip.Color(255, 255, 0));
        lastScoreUpdate = millis();
        Serial.println("🎮 Countdown finished - Game started!");
      }
    }
  }
  // Disable motors immediately when game is paused
  if (gamePaused && motorsEnabled) {
    digitalWrite(ENABLE_PIN, HIGH);  // Disable motors during pause
    motorsEnabled = false;  // Update flag
    Serial.println("⏸ Motors paused - Enable pin set to HIGH");
  }
  
  // Re-enable motors when game resumes (only if game was active before pause)
  if (!gamePaused && gameActive && !motorsEnabled && !countdownActive) {
    digitalWrite(ENABLE_PIN, LOW);   // Re-enable motors after pause
    motorsEnabled = true;
    Serial.println("▶ Motors resumed - Enable pin set to LOW");
  }

  // Update motors only if ALL conditions are met
  if (motorsEnabled && gameActive && !gamePaused && !countdownActive) {
    updateMotorMovement();
  }

  // Clear hit display after duration AND turn off MOSFET light - UPDATED
  if (hitShowing && millis() >= hitDisplayEnd) {
    hitShowing = false;
    digitalWrite(mosfetpin, LOW); // Turn OFF 12V LED strip when hit display ends
    Serial.println("💡 MOSFET light turned OFF after hit display");
    
    // Show appropriate display based on game state
    if (gamePaused) {
      showPause();
    } else if (gameActive && !countdownActive && !scrollingActive) {
      showScore(gameScore, strip.Color(255, 255, 0));
    } else {
      // Clear display only if not scrolling
      if (!scrollingActive) {
        strip.clear();
        strip.show();
      }
    }
  }

  // Show score periodically when game is active and not paused and not scrolling
  if (gameActive && !hitShowing && !gamePaused && !countdownActive && !scrollingActive) {
    if (millis() - lastScoreUpdate >= scoreUpdateInterval) {
      lastScoreUpdate = millis();
      showScore(gameScore, strip.Color(255, 255, 0));
    }
  }

  // Show scrolling text only at startup or after game ends
  if (!gameActive && !hitShowing && !gameModeChosen && !countdownActive && !gamePaused) {
    static unsigned long lastScrollTime = 0;
    if (millis() - lastScrollTime > 5000) {
      scrollText("SMART SHOOTING GALLERY ", strip.Color(0, 255, 0), 90);
      lastScrollTime = millis();
    }
  }
  
  //Maintain pause display consistently
  if (gamePaused && !hitShowing) {
    static unsigned long lastPauseRefresh = 0;
    if (millis() - lastPauseRefresh > 500) {  // Refresh pause display every 0.5 seconds
      showPause();
      lastPauseRefresh = millis();
      Serial.println("⏸ Game paused - Displaying pause symbol");
    }
  }

  // Update non-blocking scroll text
  updateScrollText();

  delay(1);
}