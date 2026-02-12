#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

// === Настройки программы (дефайны) ===
#define SCREEN_WIDTH         128   // ширина экрана OLED
#define SCREEN_HEIGHT         64   // высота экрана OLED
#define OLED_RESET            -1   // сброс (не используется)
#define I2C_ADDRESS         0x3C   // адрес I2C для дисплея

// Пины кнопок и буззера
#define PIN_BUTTON_START      2   // кнопка старта/отмены
#define PIN_BUTTON_1          3   // кнопка ввода '1'
#define PIN_BUTTON_2          4   // кнопка ввода '2'
#define PIN_BUTTON_3          5   // кнопка ввода '3'
#define PIN_BUZZER            6   // пин буззера

// Пины светодиодов
#define PIN_LED_1             7
#define PIN_LED_2             8
#define PIN_LED_3             9

// Длина пароля
#define PWD_LENGTH           10

// Пароли
const int detCode[PWD_LENGTH]    = {2,1,3,3,2,1,1,3,2,1};  // пароль детонации
const int cancelCode[PWD_LENGTH] = {1,2,3,1,2,2,3,3,1,2};  // пароль отмены

// Таймер и ускорение
#define COUNTDOWN_SECONDS     30L  // обычный обратный отсчёт
#define CANCEL_THRESHOLD       5L  // после этого остатка скорость вернётся к обычной
#define SPEED_MULTIPLIER       3   // кратность ускорения

// Антидребезг
#define DEBOUNCE_DELAY       200L  // мс

// Ошибки детонации и блокировка
#define DET_FAIL_LIMIT        2   // попыток перед блокировкой старта
#define LOCK_DURATION       15000L// мс блокировки старта

// Объявление дисплея
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// Переменные ввода и состояния
int pwdInput[PWD_LENGTH];
int inputIndex = 0;
long remainingSec = 0;
unsigned long lastSecondTick = 0;
unsigned long lastDebounce = 0;
bool accelerated = false;

enum State { WAIT_CODE, CODE_OKAY, COUNTDOWN, CANCEL_INPUT, LOCKED, EXPLODED };
State state = WAIT_CODE;

int detFails = 0;
bool cancelAvailable = true;
unsigned long lockEnd = 0;

// Прототипы функций
void animateReady();
bool readButton(int pin);
int readCodeButton();
void blinkLEDs(int times, unsigned long interval);
void showMessage(const char* l1, const char* l2);
bool checkCode(const int code[]);
unsigned long tickInterval();

void setup() {
  Wire.begin();
  pinMode(PIN_BUTTON_START, INPUT_PULLUP);
  pinMode(PIN_BUTTON_1,     INPUT_PULLUP);
  pinMode(PIN_BUTTON_2,     INPUT_PULLUP);
  pinMode(PIN_BUTTON_3,     INPUT_PULLUP);
  pinMode(PIN_BUZZER,       OUTPUT);
  pinMode(PIN_LED_1, OUTPUT);
  pinMode(PIN_LED_2, OUTPUT);
  pinMode(PIN_LED_3, OUTPUT);

  if (!display.begin(SSD1306_SWITCHCAPVCC, I2C_ADDRESS)) {
    for (;;); // Ошибка инициализации дисплея
  }
  display.clearDisplay();

  animateReady();
  showMessage("Enter Code", "_ _ _ _ _ _ _ _ _ _");
}

void loop() {
  unsigned long now = millis();

  // Обработка блокировки старта
  if (state == LOCKED) {
    if (now >= lockEnd) {
      detFails = 0;
      cancelAvailable = true;
      accelerated = false;
      state = WAIT_CODE;
      showMessage("Enter Code", "_ _ _ _ _ _ _ _ _ _");
    } else {
      int sec = (lockEnd - now) / 1000;
      char buf[16];
      sprintf(buf, "Locked %02d s", sec);
      showMessage("Start Locked", buf);
    }
    return;
  }

  switch (state) {
    case WAIT_CODE: {
      int btn = readCodeButton();
      if (btn) {
        tone(PIN_BUZZER, 1000, 100);
        pwdInput[inputIndex++] = btn;
        blinkLEDs(1, 50);
        display.clearDisplay();
        display.setTextSize(2);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(0, 10);
        display.println("Enter Code");
        display.setCursor(0, 34);
        for (int i = 0; i < inputIndex; i++) display.print("* ");
        for (int i = inputIndex; i < PWD_LENGTH; i++) display.print("_ ");
        display.display();

        if (inputIndex >= PWD_LENGTH) {
          if (checkCode(detCode)) {
            state = CODE_OKAY;
            showMessage("Access", "Granted");
            blinkLEDs(3, 100);
            delay(1000);
            showMessage("Press", "START");
          } else {
            detFails++;
            tone(PIN_BUZZER, 200, 500);
            showMessage("Access", "Denied");
            blinkLEDs(3, 50);
            delay(1000);
            inputIndex = 0;
            if (detFails >= DET_FAIL_LIMIT) {
              lockEnd = now + LOCK_DURATION;
              state = LOCKED;
            } else {
              showMessage("Enter Code", "_ _ _ _ _ _ _ _ _ _");
            }
          }
        }
      }
    } break;

    case CODE_OKAY: {
      if (readButton(PIN_BUTTON_START)) {
        state = COUNTDOWN;
        remainingSec = COUNTDOWN_SECONDS;
        lastSecondTick = now;
        accelerated = false;
        showMessage("Timer:", String(remainingSec).c_str());
      }
    } break;

    case COUNTDOWN: {
      unsigned long interval = tickInterval();
      if (now - lastSecondTick >= interval) {
        lastSecondTick += interval;
        remainingSec--;
        if (accelerated && remainingSec <= CANCEL_THRESHOLD) accelerated = false;
        display.clearDisplay();
        display.setTextSize(2);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(0, 0);
        display.println("Timer:");
        display.setTextSize(4);
        display.setCursor(30, 24);
        display.print(remainingSec);
        int w = map(remainingSec, COUNTDOWN_SECONDS, 0, SCREEN_WIDTH, 0);
        display.fillRect(0, 60, w, 4, SSD1306_WHITE);
        display.display();
        tone(PIN_BUZZER, 1000, 200);
        blinkLEDs(1, 50);
      }
      if (cancelAvailable && readButton(PIN_BUTTON_START)) {
        static unsigned long lastPress = 0;
        static int pressCount = 0;
        if (now - lastPress < 1000) pressCount++; else pressCount = 1;
        lastPress = now;
        if (pressCount >= 2) {
          state = CANCEL_INPUT;
          inputIndex = 0;
          showMessage("Cancel Code", "_ _ _ _ _ _ _ _ _ _");
        }
      }
      if (remainingSec <= 0) state = EXPLODED;
    } break;

    case CANCEL_INPUT: {
      int btn = readCodeButton();
      if (btn) {
        tone(PIN_BUZZER, 1200, 100);
        pwdInput[inputIndex++] = btn;
        blinkLEDs(1, 50);
        display.clearDisplay();
        display.setTextSize(2);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(0, 10);
        display.println("Cancel Code:");
        display.setCursor(0, 34);
        for (int i = 0; i < inputIndex; i++) display.print("* ");
        for (int i = inputIndex; i < PWD_LENGTH; i++) display.print("_ ");
        display.display();
        if (inputIndex >= PWD_LENGTH) {
          if (checkCode(cancelCode)) {
            state = WAIT_CODE;
            inputIndex = 0;
            showMessage("Enter Code", "_ _ _ _ _ _ _ _ _ _");
          } else {
            tone(PIN_BUZZER, 200, 500);
            accelerated = true;
            cancelAvailable = false;
            state = COUNTDOWN;
          }
        }
      }
    } break;

    case EXPLODED: {
      display.clearDisplay();
      display.setTextSize(3);
      display.setTextColor(SSD1306_WHITE);
      display.setCursor(10, 20);
      display.println("BOOM!");
      display.display();
      tone(PIN_BUZZER, 3000);
      blinkLEDs(10, 50);
      delay(2000);
      noTone(PIN_BUZZER);
      state = WAIT_CODE;
      inputIndex = 0;
      detFails = 0;
      cancelAvailable = true;
      accelerated = false;
      showMessage("Enter Code", "_ _ _ _ _ _ _ _ _ _");
    } break;

    default: break;
  }
}

unsigned long tickInterval() {
  return accelerated ? (1000UL / SPEED_MULTIPLIER) : 1000UL;
}

bool checkCode(const int code[]) {
  for (int i = 0; i < PWD_LENGTH; i++) {
    if (pwdInput[i] != code[i]) return false;
  }
  return true;
}

void animateReady() {
  const char* base = "ready";
  size_t len = strlen(base);
  char buf[6];
  display.setTextSize(3);
  display.setTextColor(SSD1306_WHITE);
  for (size_t i = 0; i < len; i++) {
    strcpy(buf, base);
    buf[i] = toupper(buf[i]);
    display.clearDisplay();
    int16_t textWidth = len * 6 * 3;
    int16_t x = (SCREEN_WIDTH - textWidth) / 2;
    int16_t y = (SCREEN_HEIGHT - 8 * 3) / 2;
    display.setCursor(x, y);
    display.print(buf);
    display.display();
    delay(200);
  }
}

bool readButton(int pin) {
  if (digitalRead(pin) == LOW && millis() - lastDebounce > DEBOUNCE_DELAY) {
    lastDebounce = millis();
    return true;
  }
  return false;
}

int readCodeButton() {
  if (readButton(PIN_BUTTON_1)) return 1;
  if (readButton(PIN_BUTTON_2)) return 2;
  if (readButton(PIN_BUTTON_3)) return 3;
  return 0;
}

void blinkLEDs(int times, unsigned long interval) {
  for (int i = 0; i < times; i++) {
    digitalWrite(PIN_LED_1,HIGH);
    digitalWrite(PIN_LED_2,HIGH);
    digitalWrite(PIN_LED_3,HIGH);
    delay(interval);
    digitalWrite(PIN_LED_1,LOW);
    digitalWrite(PIN_LED_2,LOW);
    digitalWrite(PIN_LED_3,LOW);
    delay(interval);
  }
}

void showMessage(const char* l1, const char* l2) {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 10);
  display.println(l1);
  display.setCursor(0, 34);
  display.println(l2);
  display.display();
}
