
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "config.h"

// ==============================
// CONFIGURATION
// ==============================

constexpr int SCREEN_WIDTH = 240;
constexpr int SCREEN_HEIGHT = 320;

constexpr int JOYSTICK_DEADZONE = 300;
constexpr int PRESSED_LEVEL = LOW;

constexpr unsigned long DEBOUNCE_MS = 30;
constexpr uint32_t FRAME_TIME_MS = 16;

// Ecran TFT
Adafruit_ST7789 tft(
    &SPI,
    PIN_TFT_CS,
    PIN_TFT_DC,
    PIN_TFT_RESET
);

// ==============================
// JOYSTICK
// ==============================

int joystickCenterX = 2048;
int joystickCenterY = 2048;

void calibrateJoystick() {
    long sumX = 0;
    long sumY = 0;

    Serial.println("Calibration du joystick...");
    Serial.println("Ne touchez pas au joystick !");

    for (int i = 0; i < 16; i++) {
        sumX += analogRead(PIN_JOYSTICK_X);
        sumY += analogRead(PIN_JOYSTICK_Y);
        delay(2);
    }

    joystickCenterX = sumX / 16;
    joystickCenterY = sumY / 16;

    Serial.printf("Centre X : %d\n", joystickCenterX);
    Serial.printf("Centre Y : %d\n", joystickCenterY);
}

float normalizeJoystick(int raw, int center) {
    int offset = raw - center;

    if (abs(offset) < JOYSTICK_DEADZONE) {
        return 0.0f;
    }

    int range = (offset > 0) ? (4095 - center) : center;

    if (range <= 0) return 0.0f;

    return constrain(
        (float)offset / range,
        -1.0f,
        1.0f
    );
}

// ==============================
// BOUTON AVEC ANTI-REBOND
// ==============================

struct Button {
    int pin;
    int stableLevel;
    int lastRead;
    unsigned long lastChangeMs;
};

Button button = {
    PIN_BUTTON,
    HIGH,
    HIGH,
    0
};

bool justPressed(Button& b) {
    int level = digitalRead(b.pin);

    if (level != b.lastRead) {
        b.lastRead = level;
        b.lastChangeMs = millis();
    }

    if (millis() - b.lastChangeMs > DEBOUNCE_MS
        && level != b.stableLevel) {

        b.stableLevel = level;

        return level == PRESSED_LEVEL;
    }

    return false;
}

// ==============================
// BUZZER
// ==============================

void playBuzzer() {
    tone(PIN_BUZZER, 880, 100);
}

// ==============================
// POSITION DU POINT
// ==============================

float dotX = 120;
float dotY = 160;

int drawnX = 120;
int drawnY = 160;

constexpr int DOT_SIZE = 6;

void drawInitialScreen() {
    tft.fillScreen(ST77XX_BLACK);

    tft.setTextSize(2);
    tft.setTextColor(ST77XX_WHITE);

    tft.setCursor(35, 10);
    tft.println("TEST CARTE");

    tft.drawFastHLine(
        0, 40, SCREEN_WIDTH, ST77XX_WHITE
    );

    tft.setTextSize(1);
    tft.setCursor(10, 290);
    tft.println("Joystick : deplacez le point");

    tft.setCursor(10, 305);
    tft.println("Bouton : bip sonore");

    tft.fillCircle(
        drawnX,
        drawnY,
        DOT_SIZE,
        ST77XX_WHITE
    );
}

// ==============================
// INITIALISATION
// ==============================

void setup() {
    Serial.begin(115200);

    // Bouton poussoir
    pinMode(PIN_BUTTON, INPUT_PULLUP);

    // Bouton du joystick
    pinMode(PIN_JOYSTICK_SELECT, INPUT_PULLUP);

    // Buzzer
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, LOW);

    // ADC 12 bits
    analogReadResolution(12);

    // Calibration
    calibrateJoystick();

    // Initialisation SPI
    SPI.begin(
        PIN_TFT_SCK,
        -1,
        PIN_TFT_MOSI,
        PIN_TFT_CS
    );

    // Initialisation ecran
    tft.init(240, 320, SPI_MODE3);
    tft.setRotation(2);

    drawInitialScreen();

    Serial.println("========================");
    Serial.println("TEST DES 4 COMPOSANTS");
    Serial.println("========================");
    Serial.println("Joystick : OK");
    Serial.println("Bouton : pret");
    Serial.println("Buzzer : pret");
    Serial.println("Ecran : initialise");
}

// ==============================
// BOUCLE PRINCIPALE
// ==============================

void loop() {

    static uint32_t lastFrameMs = 0;
    static uint32_t lastSerialMs = 0;

    uint32_t nowMs = millis();

    // Cadencement a 16 ms
    if (nowMs - lastFrameMs < FRAME_TIME_MS) {
        return;
    }

    lastFrameMs = nowMs;

    // 1. LECTURE DU JOYSTICK

    int rawX = analogRead(PIN_JOYSTICK_X);
    int rawY = analogRead(PIN_JOYSTICK_Y);

    float x = normalizeJoystick(rawX, joystickCenterX);
    float y = normalizeJoystick(rawY, joystickCenterY);

    bool joystickPressed =
        digitalRead(PIN_JOYSTICK_SELECT) == LOW;

    // 2. DETECTION DU BOUTON

    bool beep = justPressed(button);

    if (beep) {
        playBuzzer();
        Serial.println("Bouton : APPUI DETECTE !");
    }

    // 3. DEPLACEMENT DU POINT

    dotX += x * 4.0f;
    dotY += y * 4.0f;

    dotX = constrain(
        dotX, 0.0f, (float)(SCREEN_WIDTH - DOT_SIZE)
    );

    dotY = constrain(
        dotY, 45.0f, (float)(SCREEN_HEIGHT - DOT_SIZE - 25)
    );

    // 4. AFFICHAGE SUR L'ECRAN

    int newX = (int)dotX;
    int newY = (int)dotY;

    if (newX != drawnX || newY != drawnY) {

        // Effacer ancienne position
        tft.fillCircle(
            drawnX,
            drawnY,
            DOT_SIZE,
            ST77XX_BLACK
        );

        drawnX = newX;
        drawnY = newY;

        // Dessiner nouvelle position
        tft.fillCircle(
            drawnX,
            drawnY,
            DOT_SIZE,
            ST77XX_WHITE
        );
    }

    // 5. MONITEUR SERIE

    if (nowMs - lastSerialMs >= 100) {
        lastSerialMs = nowMs;

        Serial.printf(
            "X=%d Y=%d | NX=%.2f NY=%.2f | SW=%d | BUTTON=%d\n",
            rawX,
            rawY,
            x,
            y,
            joystickPressed,
            digitalRead(PIN_BUTTON)
        );
    }
}