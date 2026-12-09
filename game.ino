/*
  JOGO DAS CORES - ESP32 + fita WS2812B + Bluepad32 (Controle PS4)
  Com particula viajando ate o alvo e protecao contra apertar varios botoes.
*/
#include <FastLED.h>
#include <Bluepad32.h>

// ---------- CONFIGURACAO ----------
#define LED_PIN           18
#define NUM_LEDS          126     // ajuste para o numero exato de LEDs do seu corte
#define REVERSE_STRIP     false   // true se o lado do jogador for o FIM da fita
#define BRIGHTNESS        60
#define MAX_MA            1500    // limite de corrente (fonte 5V/2A)

#define USE_BUTTONS       false   // true apenas se tiver botoes ligados nos pinos abaixo
const uint8_t BTN_PINS[4] = {13, 14, 27, 26};

#define BASE_LEN          4       // LEDs da "base" do jogador
#define LIVES_START       3
#define MAX_ENEMIES       24
#define ENEMY_LEN         3
#define SPAWN_OFFSET      12
#define FRAME_MS          16

// Ajuste de jogabilidade: particula e anti-button-mash
#define SHOT_SPEED        240.0f  // velocidade da particula (LEDs/seg)
#define SHOT_COOLDOWN_MS  160     // tempo minimo entre disparos (ms)
#define COMBO_WINDOW_MS   60      // janela para detectar multiplos botoes juntos

const CRGB COLORS[4] = {
  CRGB(0, 0, 255),     // 0 azul     -> X (Cross)
  CRGB(255, 0, 0),     // 1 vermelho -> O (Circle)
  CRGB(0, 255, 0),     // 2 verde    -> Triangulo
  CRGB(255, 0, 160)    // 3 rosa     -> Quadrado (Square)
};

// ---------- ESTADO ----------
ControllerPtr myControllers[BP32_MAX_GAMEPADS];
CRGB leds[NUM_LEDS];

struct Enemy { float pos; uint8_t color; bool alive; };
Enemy enemies[MAX_ENEMIES];

struct Shot {
  bool active;
  float pos;
  uint8_t color;
  int targetIdx;
};
Shot shot = {false, 0.0f, 0, -1};

enum State { IDLE, PLAYING, OVER };
State state = IDLE;

int lives = 0, score = 0;
uint32_t lastFrame = 0, nextSpawn = 0, stateStart = 0;
uint32_t flashUntil = 0, burstUntil = 0;
uint32_t nextShotAllowed = 0, lastPressTime = 0;
int pressesInWindow = 0;
CRGB flashColor;
int burstPos = 0;

// ---------- CALLBACKS BLUEPAD32 ----------
void onConnectedController(ControllerPtr ctl) {
  for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {
    if (myControllers[i] == nullptr) {
      myControllers[i] = ctl;
      Serial.printf("Controle conectado no slot %d\n", i);
      return;
    }
  }
}

void onDisconnectedController(ControllerPtr ctl) {
  for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {
    if (myControllers[i] == ctl) {
      myControllers[i] = nullptr;
      Serial.printf("Controle desconectado do slot %d\n", i);
      return;
    }
  }
}

// ---------- ENTRADA ----------
// Retorna 0..3 (cor apertada) ou -1 se nada novo foi apertado.
int readInput() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == 'b' || ch == '1') return 0;
    if (ch == 'r' || ch == '2') return 1;
    if (ch == 'g' || ch == '3') return 2;
    if (ch == 'p' || ch == '4') return 3;
  }

  static bool prevX = false, prevO = false, prevT = false, prevS = false;
  for (int i = 0; i < BP32_MAX_GAMEPADS; i++) {
    ControllerPtr ctl = myControllers[i];
    if (ctl && ctl->isConnected() && ctl->hasData()) {
      uint32_t btns = ctl->buttons();
      bool x = (btns & 0x0001) != 0; // Azul -> X
      bool o = (btns & 0x0002) != 0; // Vermelho -> Bola
      bool s = (btns & 0x0004) != 0; // Rosa -> Quadrado
      bool t = (btns & 0x0008) != 0; // Verde -> Triangulo

      if (x && !prevX) { prevX = true; return 0; } else if (!x) prevX = false;
      if (o && !prevO) { prevO = true; return 1; } else if (!o) prevO = false;
      if (t && !prevT) { prevT = true; return 2; } else if (!t) prevT = false;
      if (s && !prevS) { prevS = true; return 3; } else if (!s) prevS = false;
    }
  }

#if USE_BUTTONS
  static bool prev[4];
  static uint32_t lastRel[4];
  for (int i = 0; i < 4; i++) {
    bool down = (digitalRead(BTN_PINS[i]) == LOW);
    if (down && !prev[i] && millis() - lastRel[i] > 25) { prev[i] = true; return i; }
    if (!down && prev[i]) { prev[i] = false; lastRel[i] = millis(); }
  }
#endif
  return -1;
}

// ---------- AUXILIARES ----------
void setLed(int i, CRGB c) {
  if (i < 0 || i >= NUM_LEDS) return;
  leds[REVERSE_STRIP ? (NUM_LEDS - 1 - i) : i] = c;
}

float currentSpeed() {
  return min(110.0f, 25.0f + score * 1.2f);
}

uint32_t spawnInterval() {
  long v = 1800L - (long)score * 25L;
  if (v < 450L) v = 450L;
  return (uint32_t)v;
}

int nearestEnemy() {
  int best = -1;
  float bestPos = 1e9;
  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (enemies[i].alive && enemies[i].pos < bestPos) { best = i; bestPos = enemies[i].pos; }
  }
  return best;
}

void spawnEnemy() {
  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (!enemies[i].alive) {
      enemies[i].pos = (float)(NUM_LEDS - SPAWN_OFFSET);
      enemies[i].color = (uint8_t)random(4);
      enemies[i].alive = true;
      return;
    }
  }
}

// ---------- LOGICA ----------
void startGame() {
  for (int i = 0; i < MAX_ENEMIES; i++) enemies[i].alive = false;
  shot.active = false;
  lives = LIVES_START;
  score = 0;
  state = PLAYING;
  stateStart = lastFrame = millis();
  nextSpawn = millis() + 800;
  flashUntil = burstUntil = nextShotAllowed = lastPressTime = 0;
  pressesInWindow = 0;
  Serial.println("Jogo iniciado!");
}

void loseLife() {
  lives--;
  flashColor = CRGB(255, 0, 0);
  flashUntil = millis() + 300;
  Serial.printf("Vida perdida! Restam %d\n", lives);
  if (lives <= 0) {
    state = OVER;
    stateStart = millis();
    Serial.printf("FIM DE JOGO. Pontos: %d\n", score);
  }
}

void penalizeSpam(uint32_t now) {
  shot.active = false;
  nextShotAllowed = now + 260;          // trava temporaria por apertar varios botoes
  flashColor = CRGB(180, 70, 0);        // alerta visual na base
  flashUntil = now + 180;
  Serial.println("Muitos botoes ao mesmo tempo! Aguarde...");
}

void handlePress(int c, uint32_t now) {
  // Detecta se varios botoes foram apertados dentro de uma janela curta
  if (now - lastPressTime <= COMBO_WINDOW_MS) {
    pressesInWindow++;
  } else {
    pressesInWindow = 1;
  }
  lastPressTime = now;

  if (pressesInWindow >= 2) {
    penalizeSpam(now);
    return;
  }

  // Respeita o tempo de recarga entre disparos
  if (now < nextShotAllowed) {
    return;
  }

  int t = nearestEnemy();
  if (t < 0) return;

  // Dispara a particula da base em direcao ao inimigo mais proximo
  shot.active = true;
  shot.pos = (float)(BASE_LEN - 1);
  shot.color = (uint8_t)c;
  shot.targetIdx = t;
  nextShotAllowed = now + SHOT_COOLDOWN_MS;
}

void updateShot(float dt, uint32_t now) {
  if (!shot.active) return;

  shot.pos += SHOT_SPEED * dt;

  // Se o alvo original morreu ou passou da fita, mira no novo mais proximo ou encerra
  int idx = shot.targetIdx;
  if (idx < 0 || idx >= MAX_ENEMIES || !enemies[idx].alive) {
    idx = nearestEnemy();
    shot.targetIdx = idx;
    if (idx < 0) {
      shot.active = false;
      return;
    }
  }

  if (shot.pos >= enemies[idx].pos) {
    if (enemies[idx].color == shot.color) {
      burstPos = (int)enemies[idx].pos;
      burstUntil = now + 150;
      enemies[idx].alive = false;
      score++;
    } else {
      flashColor = CRGB(255, 100, 0);   // cor errada: base pisca laranja
      flashUntil = now + 120;
    }
    shot.active = false;
  } else if (shot.pos >= NUM_LEDS) {
    shot.active = false;
  }
}

// ---------- DESENHO ----------
void drawEnemy(int i, uint8_t bright) {
  int head = (int)enemies[i].pos;
  CRGB base = COLORS[enemies[i].color];
  for (int k = 0; k < ENEMY_LEN; k++) {
    CRGB c = base; c.nscale8(bright);
    setLed(head + k, c);
  }
  for (int k = 1; k <= 4; k++) {
    CRGB c = base; c.nscale8(bright >> k);
    setLed(head + ENEMY_LEN - 1 + k, c);
  }
}

void drawShot() {
  if (!shot.active) return;
  int p = (int)shot.pos;
  CRGB col = COLORS[shot.color];

  // Ponta da particula na cor original (brilho forte)
  setLed(p, col);

  // Pequeno rastro da mesma cor diminuindo o brilho
  CRGB trail1 = col;
  trail1.nscale8(130);
  setLed(p - 1, trail1);

  CRGB trail2 = col;
  trail2.nscale8(50);
  setLed(p - 2, trail2);
}

void renderPlaying(uint32_t now) {
  FastLED.clear();
  CRGB baseCol = (now < flashUntil) ? flashColor : CRGB(25, 25, 25);
  for (int i = 0; i < BASE_LEN; i++) setLed(i, baseCol);

  int t = nearestEnemy();
  for (int i = 0; i < MAX_ENEMIES; i++)
    if (enemies[i].alive) drawEnemy(i, i == t ? 255 : 90);

  drawShot();

  if (now < burstUntil) {
    for (int k = -3; k <= 3; k++) {
      uint8_t s = 255 - abs(k) * 60;
      setLed(burstPos + k, CRGB(s, s, s));
    }
  }
  for (int i = 0; i < lives; i++)
    setLed(NUM_LEDS - 1 - i * 2, CRGB(0, 70, 0));
  FastLED.show();
}

// ---------- ESTADOS ----------
void idle(uint32_t now, int in) {
  static uint8_t hue = 0;
  if (now - lastFrame >= 30) {
    lastFrame = now;
    fill_rainbow(leds, NUM_LEDS, hue, 3);
    hue += 2;
    nscale8_video(leds, NUM_LEDS, 70);
    FastLED.show();
  }
  if (in >= 0) startGame();
}

void playing(uint32_t now, int in) {
  if (in >= 0) handlePress(in, now);
  if (now - lastFrame < FRAME_MS) return;
  float dt = (now - lastFrame) / 1000.0f;
  lastFrame = now;

  if (now >= nextSpawn) {
    spawnEnemy();
    nextSpawn = now + (uint32_t)(spawnInterval() * random(80, 121) / 100);
  }
  float v = currentSpeed();
  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (!enemies[i].alive) continue;
    enemies[i].pos -= v * dt;
    if (enemies[i].pos < BASE_LEN) { enemies[i].alive = false; loseLife(); }
  }

  updateShot(dt, now);
  if (state == PLAYING) renderPlaying(now);
}

void gameOver(uint32_t now, int in) {
  uint32_t t = now - stateStart;
  if (now - lastFrame >= 33) {
    lastFrame = now;
    FastLED.clear();
    if (t < 1500) {
      if ((t / 250) % 2 == 0) fill_solid(leds, NUM_LEDS, CRGB(120, 0, 0));
    } else {
      int n = min(score, (int)NUM_LEDS);
      for (int i = 0; i < n; i++) setLed(i, CRGB(0, 90, 0));
    }
    FastLED.show();
  }
  if (t > 2000 && in >= 0) startGame();
}

// ---------- ARDUINO ----------
void setup() {
  Serial.begin(115200);
  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(BRIGHTNESS);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MA);
  FastLED.clear(true);
#if USE_BUTTONS
  for (int i = 0; i < 4; i++) pinMode(BTN_PINS[i], INPUT_PULLUP);
#endif
  randomSeed(analogRead(36) ^ micros());

  BP32.setup(&onConnectedController, &onDisconnectedController);
  BP32.forgetBluetoothKeys();
  Serial.println("Jogo das cores pronto! Segure SHARE + PS no controle para parear.");
}

void loop() {
  BP32.update();

  uint32_t now = millis();
  int in = readInput();
  if (state == IDLE) idle(now, in);
  else if (state == PLAYING) playing(now, in);
  else gameOver(now, in);
}