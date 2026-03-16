/*
  Cosmic Oracle - Main v1
  ESP8266

  Current wiring
  --------------------------------
  Printer RX      -> TX (GPIO1)
  VR              -> A0
  Button          -> GPIO5  (D1)
  Coin input      -> GPIO14 (D5)
  DFPlayer TX     -> GPIO4  (D2)  // ESP RX
  DFPlayer RX     -> GPIO12 (D6)  // ESP TX

  Required files
  --------------------------------
  - custom_font.h
  - logo.h

  Notes
  --------------------------------
  - Uses DFPlayer for audio
  - Uses custom_font.h for JP bitmap printing
  - Uses logo.h for top logo
  - Layout is rebuilt with Print_Test_v02.ino as visual reference only
*/

#include <Arduino.h>
#include <SoftwareSerial.h>
#include <DFRobotDFPlayerMini.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <stdio.h>

#include "custom_font.h"
#include "logo.h"

// =====================================================
// PIN CONFIG
// =====================================================
const uint8_t PIN_VR      = A0;
const uint8_t PIN_BUTTON  = 5;   // D1 / GPIO5
const uint8_t PIN_COIN    = 14;  // D5 / GPIO14

const uint8_t PIN_DF_RX   = 4;   // D2 / GPIO4  (ESP receives from DF TX)
const uint8_t PIN_DF_TX   = 12;  // D6 / GPIO12 (ESP sends to DF RX)

// =====================================================
// AUDIO CONFIG
// 変更しやすいように冒頭へ集約
// =====================================================
const bool AUDIO_MASTER_ENABLE        = true;

const bool AUDIO_ENABLE_COIN_START    = true;
const bool AUDIO_ENABLE_SELECT_MONTH  = true;
const bool AUDIO_ENABLE_SELECT_NUMBER = true;
const bool AUDIO_ENABLE_PRINTING      = true;
const bool AUDIO_ENABLE_FINISH        = true;

// DFPlayer file numbers
// 0001.mp3, 0002.mp3 ... を想定
const uint8_t AUDIO_FILE_COIN_START    = 1;
const uint8_t AUDIO_FILE_SELECT_MONTH  = 2;
const uint8_t AUDIO_FILE_SELECT_NUMBER = 3;
const uint8_t AUDIO_FILE_PRINTING      = 4;
const uint8_t AUDIO_FILE_FINISH        = 5;

const uint8_t AUDIO_VOLUME = 22; // 0-30

// 必要なら案内音声の直後に少し待つ
const uint16_t AUDIO_DELAY_COIN_START_MS    = 300;
const uint16_t AUDIO_DELAY_SELECT_MONTH_MS  = 300;
const uint16_t AUDIO_DELAY_SELECT_NUMBER_MS = 300;
const uint16_t AUDIO_DELAY_PRINTING_MS      = 150;
const uint16_t AUDIO_DELAY_FINISH_MS        = 150;

// =====================================================
// DFPlayer
// =====================================================
SoftwareSerial mp3Serial(PIN_DF_RX, PIN_DF_TX); // RX, TX
DFRobotDFPlayerMini dfPlayer;
bool dfReady = false;

// =====================================================
// INPUT TIMING
// =====================================================
const unsigned long BUTTON_DEBOUNCE_MS = 80;
const unsigned long COIN_DEBOUNCE_MS   = 180;

bool lastButtonState = HIGH;
bool lastCoinState   = HIGH;
unsigned long lastButtonTime = 0;
unsigned long lastCoinTime   = 0;

// =====================================================
// SESSION / STATE
// =====================================================
enum MainState : uint8_t {
  ST_IDLE,
  ST_SELECT_MONTH,
  ST_SELECT_NUMBER,
  ST_PRINT_RESULT
};

MainState state = ST_IDLE;

uint8_t selectedMonth = 0;
uint8_t selectedNumber = 0;

bool monthPromptPlayed  = false;
bool numberPromptPlayed = false;

// =====================================================
// ORACLE DATA
// =====================================================
enum GodId : uint8_t {
  ER, NY, GA, OU, TA, HE, MO, MN, DI, XR, AN, HR
};

const char* const GOD_CODE[12] = {
  "ER", "NY", "GA", "OU", "TA", "HE", "MO", "MN", "DI", "XR", "AN", "HR"
};

const char* const GOD_DESC_JP[12] = {
  "あいとひきよせ",
  "よるとしずけさ",
  "だいちとあんてい",
  "そらとひろがり",
  "ふかさとげんてん",
  "ひかりとかいめい",
  "うんめいとさだめ",
  "きおくとおもいで",
  "ただしさとちょうわ",
  "ときとながれ",
  "ひつぜんとめぐり",
  "ちょうわとむすび"
};

const char* const GOD_DESC_EN[12] = {
  "EROS  attraction and desire",
  "NYX   night and silent mystery",
  "GAIA  ground and stability",
  "OURA  sky and expansion",
  "TART  deep power and origin",
  "HEMI  boundary and change",
  "MORO  fate and inevitability",
  "MNEM  memory and hidden past",
  "DIKE  balance and justice",
  "XRON  time and transformation",
  "ANAN  inevitability and destiny",
  "HARM  harmony and union"
};

const uint8_t MATCH_TABLE[12][12] = {
  {88, 82, 74, 77, 63, 68, 91, 72, 70, 66, 79, 86},
  {82, 86, 71, 69, 80, 78, 73, 90, 72, 76, 84, 75},
  {74, 71, 89, 78, 65, 73, 76, 70, 88, 84, 77, 81},
  {77, 69, 78, 87, 67, 79, 74, 68, 75, 80, 72, 85},
  {63, 80, 65, 67, 88, 70, 69, 82, 64, 72, 78, 66},
  {68, 78, 73, 79, 70, 86, 71, 72, 80, 77, 74, 83},
  {91, 73, 76, 74, 69, 71, 88, 75, 78, 84, 82, 79},
  {72, 90, 70, 68, 82, 72, 75, 87, 73, 79, 81, 76},
  {70, 72, 88, 75, 64, 80, 78, 73, 89, 83, 76, 84},
  {66, 76, 84, 80, 72, 77, 84, 79, 83, 90, 78, 82},
  {79, 84, 77, 72, 78, 74, 82, 81, 76, 78, 92, 80},
  {86, 75, 81, 85, 66, 83, 79, 76, 84, 82, 80, 91}
};

const char* const ADVICE_JP[12] = {
  "あいのながれをしんじよ",
  "しずかなこえをききとれ",
  "あしもとをたしかめよ",
  "とおくのしるしをみよ",
  "ふかいところをのぞけ",
  "ひかりのかわりめをみよ",
  "さだめのながれにのれ",
  "きおくのおくをたずねよ",
  "ただしきみちをえらべ",
  "いまのときをつかみとれ",
  "めぐりあわせをうけいれよ",
  "ひびきあうちからをえよ"
};

const char* const ADVICE_EN[12] = {
  "trust the flow of love",
  "listen to the quiet voice",
  "check the ground below you",
  "watch the distant signs",
  "look into the deep place",
  "watch the turning light",
  "ride the flow of fate",
  "seek the depth of memory",
  "choose the rightful path",
  "grasp the present moment",
  "accept the inevitable turn",
  "gain the power of harmony"
};

// =====================================================
// HELPERS - PRINTER
// =====================================================
void printerInit() {
  Serial.write((uint8_t)0x1B);
  Serial.write((uint8_t)'@');
  delay(100);
}

void setAlignLeft() {
  Serial.write((uint8_t)0x1B);
  Serial.write((uint8_t)'a');
  Serial.write((uint8_t)0);
}

void setAlignCenter() {
  Serial.write((uint8_t)0x1B);
  Serial.write((uint8_t)'a');
  Serial.write((uint8_t)1);
}

void setSizeNormal() {
  Serial.write((uint8_t)0x1D);
  Serial.write((uint8_t)'!');
  Serial.write((uint8_t)0x00);
}

void setSize2x() {
  Serial.write((uint8_t)0x1D);
  Serial.write((uint8_t)'!');
  Serial.write((uint8_t)0x11);
}

void feedLines(uint8_t n) {
  for (uint8_t i = 0; i < n; i++) Serial.println();
}

void ruleLine() {
  setAlignCenter();
  setSizeNormal();
  Serial.println(F(">>>>>>>> <<<<<<<<"));
}

void shortRuleLine() {
  setAlignCenter();
  setSizeNormal();
  Serial.println(F(">>>>> <<<<<"));
}

// =====================================================
// HELPERS - UTF8 / CUSTOM FONT
// =====================================================
uint16_t readUtf8Char(const char* s, uint8_t* advance) {
  uint8_t c0 = (uint8_t)s[0];

  if (c0 < 0x80) {
    *advance = 1;
    return c0;
  }

  if ((c0 & 0xE0) == 0xC0) {
    uint8_t c1 = (uint8_t)s[1];
    *advance = 2;
    return ((uint16_t)(c0 & 0x1F) << 6) |
           ((uint16_t)(c1 & 0x3F));
  }

  if ((c0 & 0xF0) == 0xE0) {
    uint8_t c1 = (uint8_t)s[1];
    uint8_t c2 = (uint8_t)s[2];
    *advance = 3;
    return ((uint16_t)(c0 & 0x0F) << 12) |
           ((uint16_t)(c1 & 0x3F) << 6) |
           ((uint16_t)(c2 & 0x3F));
  }

  *advance = 1;
  return '?';
}

int findGlyphIndex(uint16_t codepoint) {
  for (int i = 0; i < CUSTOM_FONT_GLYPH_COUNT; i++) {
    uint16_t cp = pgm_read_word(&customFontCodepoints[i]);
    if (cp == codepoint) return i;
  }
  return -1;
}

void printUtf8TextAsBitmap(const char* text, uint8_t scaleMode = 0, uint8_t spacingDots = 0) {
  const uint8_t glyphW = CUSTOM_FONT_WIDTH;
  const uint8_t glyphH = CUSTOM_FONT_HEIGHT;
  const uint8_t bytesPerGlyphRow = (glyphW + 7) / 8;

  const uint8_t MAX_CHARS = 20;
  uint16_t codepoints[MAX_CHARS];
  uint8_t count = 0;

  for (int i = 0; text[i] != '\0' && count < MAX_CHARS;) {
    uint8_t adv = 0;
    uint16_t cp = readUtf8Char(&text[i], &adv);
    i += adv;
    codepoints[count++] = cp;
  }

  if (count == 0) return;

  uint16_t imgW = count * glyphW + (count - 1) * spacingDots;
  uint16_t imgH = glyphH;
  uint16_t bytesPerRow = (imgW + 7) / 8;

  const uint16_t MAX_BUF = 768;
  uint16_t totalBytes = bytesPerRow * imgH;
  if (totalBytes > MAX_BUF) return;

  uint8_t rowBuf[MAX_BUF];
  memset(rowBuf, 0x00, totalBytes);

  for (uint8_t ci = 0; ci < count; ci++) {
    int glyphIndex = findGlyphIndex(codepoints[ci]);
    if (glyphIndex < 0) {
      glyphIndex = findGlyphIndex(' ');
      if (glyphIndex < 0) continue;
    }

    uint16_t glyphOffset = glyphIndex * CUSTOM_FONT_BYTES_PER_GLYPH;
    uint16_t xStart = ci * (glyphW + spacingDots);

    for (uint8_t y = 0; y < glyphH; y++) {
      for (uint8_t bx = 0; bx < bytesPerGlyphRow; bx++) {
        uint8_t srcByte = pgm_read_byte(&customFontBitmaps[glyphOffset + y * bytesPerGlyphRow + bx]);

        for (uint8_t bit = 0; bit < 8; bit++) {
          if (srcByte & (0x80 >> bit)) {
            uint16_t x = xStart + bx * 8 + bit;
            if (x >= imgW) continue;

            uint16_t dstIndex = y * bytesPerRow + (x / 8);
            rowBuf[dstIndex] |= (0x80 >> (x % 8));
          }
        }
      }
    }
  }

  Serial.write((uint8_t)0x1D);
  Serial.write((uint8_t)'v');
  Serial.write((uint8_t)'0');
  Serial.write((uint8_t)scaleMode);

  Serial.write((uint8_t)(bytesPerRow & 0xFF));
  Serial.write((uint8_t)((bytesPerRow >> 8) & 0xFF));
  Serial.write((uint8_t)(imgH & 0xFF));
  Serial.write((uint8_t)((imgH >> 8) & 0xFF));

  for (uint16_t i = 0; i < totalBytes; i++) {
    Serial.write((uint8_t)rowBuf[i]);
  }

  Serial.println();
  delay(80);
}

void printJpLineLeft(const char* s) {
  setAlignLeft();
  printUtf8TextAsBitmap(s, 3, 0);
}

void printJpLineCenter(const char* s) {
  setAlignCenter();
  printUtf8TextAsBitmap(s, 3, 0);
}

// =====================================================
// HELPERS - LOGO
// =====================================================
void printLogo() {
  const uint16_t bytesPerRow = (download_width + 7) / 8;

  Serial.write((uint8_t)0x1D);
  Serial.write((uint8_t)'v');
  Serial.write((uint8_t)'0');
  Serial.write((uint8_t)0);

  Serial.write((uint8_t)(bytesPerRow & 0xFF));
  Serial.write((uint8_t)((bytesPerRow >> 8) & 0xFF));
  Serial.write((uint8_t)(download_height & 0xFF));
  Serial.write((uint8_t)((download_height >> 8) & 0xFF));

  uint32_t totalBytes = (uint32_t)bytesPerRow * download_height;
  for (uint32_t i = 0; i < totalBytes; i++) {
    Serial.write(pgm_read_byte(&download_data[i]));
  }

  Serial.println();
  delay(150);
}

// =====================================================
// HELPERS - VR
// =====================================================
int readVrAverage(int samples = 8) {
  long sum = 0;
  for (int i = 0; i < samples; i++) {
    sum += analogRead(PIN_VR);
    delay(2);
  }
  return (int)(sum / samples);
}

uint8_t vrTo12(int raw) {
  raw = constrain(raw, 0, 1023);
  int number = (raw * 12) / 1024 + 1;
  return (uint8_t)constrain(number, 1, 12);
}

// =====================================================
// HELPERS - AUDIO
// =====================================================
bool initDfPlayer() {
  mp3Serial.begin(9600);
  delay(500);

  if (!dfPlayer.begin(mp3Serial)) {
    return false;
  }

  delay(200);
  dfPlayer.volume(AUDIO_VOLUME);
  delay(100);
  dfPlayer.stop();
  delay(100);
  return true;
}

void playFileIf(bool enabled, uint8_t fileNo, uint16_t postDelayMs = 0) {
  if (!AUDIO_MASTER_ENABLE) return;
  if (!enabled) return;
  if (!dfReady) return;

  dfPlayer.play(fileNo);
  if (postDelayMs > 0) delay(postDelayMs);
}

// =====================================================
// HELPERS - ORACLE
// =====================================================
uint8_t getGuardianA(uint8_t month, uint8_t intuition) {
  return (month - 1) % 12;
}

uint8_t getGuardianB(uint8_t month, uint8_t intuition) {
  return (intuition - 1) % 12;
}

uint8_t getMatch(uint8_t a, uint8_t b) {
  return MATCH_TABLE[a][b];
}

void buildGodPairText(uint8_t a, uint8_t b, char* out, size_t outSize) {
  snprintf(out, outSize, "%s x %s", GOD_CODE[a], GOD_CODE[b]);
}

// =====================================================
// RESULT PRINT
// =====================================================
void printResultTicket(uint8_t month, uint8_t intuition) {
  uint8_t godA = getGuardianA(month, intuition);
  uint8_t godB = getGuardianB(month, intuition);
  uint8_t match = getMatch(godA, godB);

  char pairBuf[16];
  char matchBuf[12];
  char monthBuf[8];
  char numberBuf[8];
  char luckyNoBuf[8];

  buildGodPairText(godA, godB, pairBuf, sizeof(pairBuf));
  snprintf(matchBuf, sizeof(matchBuf), "%u%%", match);
  snprintf(monthBuf, sizeof(monthBuf), "%02u", month);
  snprintf(numberBuf, sizeof(numberBuf), "%02u", intuition);
  snprintf(luckyNoBuf, sizeof(luckyNoBuf), "%03u", (month - 1) * 12 + intuition);

  printerInit();
  feedLines(3);

  setAlignCenter();
  printLogo();
  Serial.println();

  ruleLine();
  Serial.println();

  setAlignCenter();
  setSize2x();
  Serial.println(F("COSMIC ORACLE"));
  setSizeNormal();
  Serial.println();

  ruleLine();
  Serial.println();
  Serial.println();

  setAlignCenter();
  Serial.println(F("YOUR GUARDIAN IS"));
  Serial.println();

  setSize2x();
  Serial.println(pairBuf);
  setSizeNormal();
  Serial.println();

  printJpLineCenter(GOD_DESC_JP[godA]);
  printJpLineCenter(GOD_DESC_JP[godB]);
  Serial.println();

  setAlignCenter();
  Serial.println(GOD_DESC_EN[godA]);
  Serial.println(GOD_DESC_EN[godB]);
  Serial.println();
  Serial.println();

  // TODAY MATCH
  printJpLineCenter("きょうのまっちんぐど");
  setAlignCenter();
  Serial.println(F("TODAY MATCH"));
  Serial.println();
  setSize2x();
  Serial.println(matchBuf);
  setSizeNormal();
  Serial.println();
  Serial.println();

  // MATCH ITEM (v1では仮固定)
  printJpLineCenter("まっちんぐあいてむ");
  setAlignCenter();
  Serial.println(F("MATCH ITEM"));
  Serial.println();
  setSize2x();
  Serial.println(F("SILVER KEY"));
  setSizeNormal();
  Serial.println();
  Serial.println();

  // MATCH COLOR (v1では仮固定)
  printJpLineCenter("まっちんぐからー");
  setAlignCenter();
  Serial.println(F("MATCH COLOR"));
  Serial.println();
  setSize2x();
  Serial.println(F("MIDNIGHT BLUE"));
  setSizeNormal();
  Serial.println();
  Serial.println();

  // MATCH NUMBER
  printJpLineCenter("まっちんぐなんばー");
  setAlignCenter();
  Serial.println(F("MATCH NUMBER"));
  Serial.println();
  setSize2x();
  Serial.println(luckyNoBuf);
  setSizeNormal();
  Serial.println();
  Serial.println();

  shortRuleLine();
  Serial.println();
  Serial.println();

  // Session summary
  setAlignCenter();
  setSize2x();
  Serial.println(F("SESSION"));
  setSizeNormal();
  Serial.println();

  Serial.print(F("BIRTH MONTH : "));
  Serial.println(monthBuf);
  Serial.print(F("INTUITION   : "));
  Serial.println(numberBuf);
  Serial.println();

  // LOVE
  setAlignCenter();
  setSize2x();
  Serial.println(F("LOVE"));
  setSizeNormal();
  Serial.println(pairBuf);
  Serial.print(F("MATCH "));
  Serial.println(matchBuf);
  Serial.println();
  printJpLineCenter(ADVICE_JP[godA]);
  setAlignCenter();
  Serial.println(ADVICE_EN[godA]);
  Serial.println();

  // FORTUNE
  setAlignCenter();
  setSize2x();
  Serial.println(F("FORTUNE"));
  setSizeNormal();
  Serial.println(pairBuf);
  Serial.print(F("MATCH "));
  Serial.println(matchBuf);
  Serial.println();
  printJpLineCenter(ADVICE_JP[godB]);
  setAlignCenter();
  Serial.println(ADVICE_EN[godB]);
  Serial.println();

  // TODAY
  setAlignCenter();
  setSize2x();
  Serial.println(F("TODAY"));
  setSizeNormal();
  Serial.println(pairBuf);
  Serial.print(F("MATCH "));
  Serial.println(matchBuf);
  Serial.println();
  printJpLineCenter("いまのしるしをみよ");
  setAlignCenter();
  Serial.println(F("watch the sign of now"));
  Serial.println();
  Serial.println();

  // Advice
  setAlignCenter();
  setSize2x();
  Serial.println(F("TODAY'S ADVICE"));
  setSizeNormal();
  Serial.println();

  printJpLineCenter(ADVICE_JP[(godA + godB) % 12]);
  setAlignCenter();
  Serial.println(ADVICE_EN[(godA + godB) % 12]);
  Serial.println();
  Serial.println();
  Serial.println();

  printJpLineCenter("みなにしゅくふくを");
  setAlignCenter();
  Serial.println(F("BLESSINGS UPON ALL"));

  feedLines(6);
}

// =====================================================
// SESSION CONTROL
// =====================================================
void resetSession() {
  selectedMonth = 0;
  selectedNumber = 0;
  monthPromptPlayed = false;
  numberPromptPlayed = false;
}

void startSession() {
  resetSession();
  playFileIf(AUDIO_ENABLE_COIN_START, AUDIO_FILE_COIN_START, AUDIO_DELAY_COIN_START_MS);
  state = ST_SELECT_MONTH;
}

bool isFallingEdge(bool currentState, bool previousState) {
  return (currentState == LOW && previousState == HIGH);
}

// =====================================================
// SETUP
// =====================================================
void setup() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_COIN, INPUT_PULLUP);

  Serial.begin(9600); // printer
  delay(1500);
  printerInit();

  dfReady = initDfPlayer();

  state = ST_IDLE;
  resetSession();
}

// =====================================================
// LOOP
// =====================================================
void loop() {
  unsigned long now = millis();

  bool buttonState = digitalRead(PIN_BUTTON);
  bool coinState   = digitalRead(PIN_COIN);

  // -------------------------
  // IDLE
  // -------------------------
  if (state == ST_IDLE) {
    if (isFallingEdge(coinState, lastCoinState)) {
      if (now - lastCoinTime > COIN_DEBOUNCE_MS) {
        startSession();
        lastCoinTime = now;
      }
    }
  }

  // -------------------------
  // SELECT MONTH
  // -------------------------
  else if (state == ST_SELECT_MONTH) {
    if (!monthPromptPlayed) {
      playFileIf(
        AUDIO_ENABLE_SELECT_MONTH,
        AUDIO_FILE_SELECT_MONTH,
        AUDIO_DELAY_SELECT_MONTH_MS
      );
      monthPromptPlayed = true;
    }

    if (isFallingEdge(buttonState, lastButtonState)) {
      if (now - lastButtonTime > BUTTON_DEBOUNCE_MS) {
        selectedMonth = vrTo12(readVrAverage());
        lastButtonTime = now;
        state = ST_SELECT_NUMBER;
      }
    }
  }

  // -------------------------
  // SELECT NUMBER
  // -------------------------
  else if (state == ST_SELECT_NUMBER) {
    if (!numberPromptPlayed) {
      playFileIf(
        AUDIO_ENABLE_SELECT_NUMBER,
        AUDIO_FILE_SELECT_NUMBER,
        AUDIO_DELAY_SELECT_NUMBER_MS
      );
      numberPromptPlayed = true;
    }

    if (isFallingEdge(buttonState, lastButtonState)) {
      if (now - lastButtonTime > BUTTON_DEBOUNCE_MS) {
        selectedNumber = vrTo12(readVrAverage());
        lastButtonTime = now;
        state = ST_PRINT_RESULT;
      }
    }
  }

  // -------------------------
  // PRINT RESULT
  // -------------------------
  else if (state == ST_PRINT_RESULT) {
    playFileIf(
      AUDIO_ENABLE_PRINTING,
      AUDIO_FILE_PRINTING,
      AUDIO_DELAY_PRINTING_MS
    );

    printResultTicket(selectedMonth, selectedNumber);

    playFileIf(
      AUDIO_ENABLE_FINISH,
      AUDIO_FILE_FINISH,
      AUDIO_DELAY_FINISH_MS
    );

    resetSession();
    state = ST_IDLE;
  }

  lastButtonState = buttonState;
  lastCoinState = coinState;
}