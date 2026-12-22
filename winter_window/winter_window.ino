#include <Adafruit_NeoPixel.h>

// «Зимнее окно» — Arduino Uno, одна адресная лента из 64 светодиодов.
const byte DATA_PIN = 2;
const byte BUTTON_PIN = 6;
const byte BRIGHTNESS_PIN = A0;
const byte SIDE = 8;
const byte LED_COUNT = SIDE * SIDE;
const byte FRAME_MS = 25;
const byte DEBOUNCE_MS = 25;

Adafruit_NeoPixel strip(LED_COUNT, DATA_PIN, NEO_GRB + NEO_KHZ800);

enum Effect { RAINBOW, TREE, COMET, FIREWORKS, FIREPLACE, EFFECT_COUNT };
byte effect = RAINBOW;
unsigned long effectStart = 0;
unsigned long lastFrame = 0;
int filteredPot;

// В симуляторе лента сложена змейкой. Первая строка идёт слева направо.
byte pixelAt(byte x, byte y) {
  return y * SIDE + (y % 2 == 0 ? x : SIDE - 1 - x);
}

bool buttonPressed(unsigned long now) {
  static bool previous = HIGH;
  static bool stable = HIGH;
  static unsigned long changedAt = 0;

  bool reading = digitalRead(BUTTON_PIN);
  if (reading != previous) {
    previous = reading;
    changedAt = now;
  }

  // Ждём тишины на контактах. Удержание не вызывает повторных переключений.
  if (reading == stable || now - changedAt < DEBOUNCE_MS) return false;
  stable = reading;
  return stable == LOW;
}

void updateBrightness() {
  // На левом выводе потенциометра +5 В, поэтому шкала АЦП обратная.
  int target = 1023 - analogRead(BRIGHTNESS_PIN);
  int delta = target - filteredPot;
  filteredPot += abs(delta) < 4 ? delta : delta / 4;

  // Радуга зажигает все 64 пикселя, комета — только хвост и голову.
  // Пределы подобраны по самому яркому кадру каждого режима для питания от Uno.
  static const byte maxLevel[EFFECT_COUNT] = {44, 125, 255, 55, 76};
  byte limit = maxLevel[effect];
  // При крайнем левом положении сохраняем слабое свечение для проверки запуска.
  strip.setBrightness(map(filteredPot, 0, 1023, limit / 10, limit));
}

void rainbow(unsigned long ms) {
  // Один цветовой круг растянут на всю ленту, без повтора на стыке.
  uint16_t shift = ms * 14UL;
  for (byte i = 0; i < LED_COUNT; ++i) {
    uint16_t hue = i * 65536UL / LED_COUNT - shift;
    strip.setPixelColor(i, strip.ColorHSV(hue));
  }
}

void winterTree(unsigned long ms) {
  // Звезда, хвоя, красные и золотые игрушки, ствол и сугроб.
  static const char picture[8][9] = {
    "...*....",
    "...g....",
    "..gRg...",
    ".gYggg..",
    "..ggY...",
    ".RgggR..",
    "gggYggg.",
    "___|____"
  };

  for (byte y = 0; y < SIDE; ++y) {
    for (byte x = 0; x < SIDE; ++x) {
      byte i = pixelAt(x, y);
      byte glow = strip.sine8(ms / 7 + i * 37);
      byte light = 85 + glow * 2 / 3;
      switch (picture[y][x]) {
        case '*': strip.setPixelColor(i, 255, 155 + glow / 3, 25 + glow / 2); break;
        case 'g': strip.setPixelColor(i, 0, 48 + glow / 5, 14); break;
        case 'R': strip.setPixelColor(i, light, 2, 12); break;
        case 'Y': strip.setPixelColor(i, light, light / 2, 0); break;
        case '|': strip.setPixelColor(i, 82, 29, 4); break;
        case '_': strip.setPixelColor(i, 35, 75, 120 + glow / 3); break;
        default:
          // У снежинок в соседних столбцах разная высота и скорость.
          bool snow = (ms / (220 + x * 17) + x * 5) % 13 == y;
          strip.setPixelColor(i, snow ? 0x638FFFUL : 0);
      }
    }
  }
}

void comet(unsigned long ms) {
  // Голова движется на полпикселя за кадр. Хвост остывает от белого к алому.
  int head = (ms / FRAME_MS) % (2 * LED_COUNT);
  for (byte i = 0; i < LED_COUNT; ++i) {
    int behind = (head + 2 * LED_COUNT - 2 * i) % (2 * LED_COUNT);
    int heat = max(0, 255 - 8 * behind);
    // У Uno обычный int имеет 16 бит, а квадрат 255 в него не помещается.
    byte gold = (unsigned int)heat * heat / 255U;
    strip.setPixelColor(i, heat, gold, max(0, heat - 200) * 4);
  }
}

void polarFireworks(unsigned long ms) {
  // Расстояние от центра в десятых долях шага между светодиодами.
  static const byte radius[4][4] = {
    { 7, 16, 25, 35}, {16, 21, 29, 38},
    {25, 29, 35, 43}, {35, 38, 43, 49}
  };
  int front = (ms % 1600) / 20;
  bool pink = (ms / 1600) % 2;
  for (byte y = 0; y < SIDE; ++y) {
    for (byte x = 0; x < SIDE; ++x) {
      int r = radius[abs(2 * y - 7) / 2][abs(2 * x - 7) / 2];
      int wave = max(0, 255 - abs(front - r) * 15);
      int echo = max(0, 120 - abs(front - r - 19) * 10);
      byte red = pink ? wave : echo;
      byte green = pink ? echo : wave;
      strip.setPixelColor(pixelAt(x, y), red, green, 15 + max(wave, echo) * 9 / 10);
    }
  }
}

void fireplace(unsigned long ms) {
  for (byte x = 0; x < SIDE; ++x) {
    int flame = 80 + strip.sine8(ms / 4 + 39 * x) / 3
                   + strip.sine8(ms / 7 - 67 * x) / 3;
    for (byte y = 0; y < SIDE; ++y) {
      int heat = constrain(flame + 42 * y - 235, 0, 255);
      strip.setPixelColor(pixelAt(x, y), min(255, heat * 3),
                          max(0, heat - 62), max(0, heat - 215));
    }
  }
}

void drawFrame(unsigned long ms) {
  updateBrightness();
  switch (effect) {
    case RAINBOW:   rainbow(ms);        break;
    case TREE:      winterTree(ms);     break;
    case COMET:     comet(ms);          break;
    case FIREWORKS: polarFireworks(ms); break;
    case FIREPLACE: fireplace(ms);      break;
  }
  strip.show();
}

void setup() {
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  strip.begin();
  filteredPot = 1023 - analogRead(BRIGHTNESS_PIN);
  effectStart = lastFrame = millis();
  drawFrame(0);
}

void loop() {
  unsigned long now = millis();
  bool next = buttonPressed(now);
  if (next) {
    effect = (effect + 1) % EFFECT_COUNT;
    effectStart = now;
  }

  // Кнопку проверяем на каждом проходе, а ленту обновляем 40 раз в секунду.
  if (next || now - lastFrame >= FRAME_MS) {
    lastFrame = now;
    drawFrame(now - effectStart);
  }
}
