// さぼてんキャッチ（ESP32 + 0.96インチOLED + かたむきセンサー MPU6050）
//
// 「さぼてんきけい」の、追加パックの プログラムです。
// ボードを かたむけて、さぼてんきくんを 左右に うごかします。上から おちてくる「しずく」を キャッチ！
// 30びょうで、いくつ キャッチできるかな？ ワイヤーは いりません。
// かたむきを はかる 部品（MPU6050、GY-521 という 基板）を、OLEDと おなじ 線に つなぎます。
//
// このプログラムは Wi-Fi / Bluetooth を一切使いません（WiFi.h などを読み込んでいません）。
// ライブラリは、U8g2 だけです（MPU6050は、Wire で 直接 よみます）。
//
// 必要なライブラリ: U8g2 （olikraus）
// ボード設定: ツール → ボード → esp32 → 「ESP32 Dev Module」
//
// 配線:
//   ESP32 3V3     → OLED VDD、MPU6050 VCC
//   ESP32 GND     → OLED GND、MPU6050 GND
//   ESP32 GPIO21  → OLED SDA、MPU6050 SDA   （同じ穴の列に さす）
//   ESP32 GPIO22  → OLED SCK、MPU6050 SCL   （同じ穴の列に さす）
//   MPU6050 の AD0 は、どこにも つながない（アドレスは 0x68 になります）
//
// つかいかた:
//   ① ボードを ふると スタート。「よーい…」のあと、30びょうの ゲームです。
//   ② ボードを 左右に かたむけて、さぼてんきくんを うごかし、おちてくる ものを うける。
//        しずく: 1てん
//        きんいろの しずく（まるい線の形。はやい！）: 3てん
//        いし: ー1てん。よけてね
//   ③ うけそこなっても、ばつは ありません。
//   ④ 30びょうたつと おしまい。てんすうが 出ます。いちばん いい きろくは、ボードの 中に のこります。
//   ※ 動きが ぎゃくに なる ときは、下の TILT_SIGN を 1 と -1 で いれかえよう。左右が ちがう（たてに うごく）ときは、TILT_AXIS を 0 と 1 で いれかえよう。

#include <Wire.h>
#include <U8g2lib.h>
#include <Preferences.h>

// =====================================================================
//  かえてみよう！（ここから下を書きかえると、ゲームがかわります）
//  書きかえたら、もう一度「書き込み」ボタン（→）をおしてね。
// =====================================================================

// ---- ① ゲームを かえてみよう ----
const unsigned long GAME_MS = 30000;      // ゲームの 時間（ミリ秒）。30000 = 30びょう
const int CATCH_W = 11;                   // さぼてんきくんの まんなかから、この はば（ドット）いないに おちると うけられる。大きいと かんたん
const int FALL_MIN = 22;                  // ふつうの しずくの、いちばん おそい はやさ（1びょうに おちる ドット）
const int FALL_MAX = 34;                  // ふつうの しずくの、いちばん はやい はやさ
const int GOLD_PERCENT = 15;              // きんいろの しずくが 出る わりあい（%）。はやい！
const int ROCK_PERCENT = 15;              // いしが 出る わりあい（%）
const unsigned long SPAWN_MIN_MS = 450;   // つぎの ものが 出るまでの、いちばん みじかい 時間（ミリ秒）
const unsigned long SPAWN_MAX_MS = 950;   // つぎの ものが 出るまでの、いちばん ながい 時間（ミリ秒）

// ---- ② てんすうを かえてみよう ----
const int POINT_NORMAL = 1;               // ふつうの しずく
const int POINT_GOLD = 3;                 // きんいろの しずく
const int POINT_ROCK = -1;                // いし（マイナスに すると へる）
const int SCORE_GREAT = 15;               // これより おおいと さぼてんきくんが「てれてれ」
const int SCORE_GOOD = 8;                 // これより おおいと「にこにこ」。それより すくないと「からから」

// ---- ③ かたむきの ぐあいを かえてみよう ----
const int TILT_AXIS = 1;                  // 0 = X の かたむきを つかう、1 = Y の かたむきを つかう（センサーの さしかたで かえる。いまは、配線図の さしかたに あわせてある）
const int TILT_SIGN = -1;                 // 1 か -1。さぼてんきくんが ぎゃくに うごく ときは、1 と -1 を いれかえる
const float TILT_MAX = 0.45;              // これだけ かたむけると、はしまで いく（1 = まよこ）。小さいと すこし かたむけるだけで うごく
const float SHAKE_G = 0.8;                // ふったと みなす つよさ。反応しすぎる ときは 大きく、反応しない ときは 小さく
const unsigned long ANIME_MS = 500;       // さぼてんきくんの 絵の きりかえの間かく（ミリ秒）。50より小さくしないでね

// ---- ④ 0と1で 絵をかえてみよう ----
// 1 が「光るドット」、0 が「光らないドット」です。1行に16こ、16行あります。
// 名前のさいごに 2 がついているのが、絵2 です。（交互に出して、動いて見えます）

// かいてき: にこにこ顔の さぼてんきくん
const char *MARK_KAITEKI[16] = {
  "0000000110000000",
  "0000001111000000",
  "0000011111100000",
  "0110010110100000",
  "0110010110100110",
  "0110011111100110",
  "0110010110100110",
  "0111111001100110",
  "0011111111111110",
  "0000011111111100",
  "0000011111100000",
  "0000011111100000",
  "0011111111111100",
  "0001000000001000",
  "0001000000001000",
  "0000111111110000",
};

// かいてき（絵2）
const char *MARK_KAITEKI2[16] = {
  "0000000110000000",
  "0000001111000000",
  "0000011111100000",
  "0000010110100110",
  "0110010110100110",
  "0110011111100110",
  "0110010110100110",
  "0110011001111110",
  "0111111111111100",
  "0011111111100000",
  "0000011111100000",
  "0000011111100000",
  "0011111111111100",
  "0001000000001000",
  "0001000000001000",
  "0000111111110000",
};

// じめじめ: じめじめ顔の さぼてんきくん
const char *MARK_JIMEJIME[16] = {
  "0100000110000000",
  "0011001111000110",
  "0000011111101000",
  "0011010110100000",
  "0110010110101100",
  "0110011111100110",
  "0110010000100110",
  "0111111111100110",
  "0011111111111110",
  "0000011111111100",
  "0000011111100000",
  "0000011111100000",
  "0011111111111100",
  "0001000000001000",
  "0001000000001000",
  "0000111111110000",
};

// じめじめ（絵2）
const char *MARK_JIMEJIME2[16] = {
  "1000000110000000",
  "0100001111000010",
  "0000011111100100",
  "0110011111100000",
  "0110010110100110",
  "0110011111100110",
  "0110010000100110",
  "0111111111100110",
  "0011111111111110",
  "0000011111111100",
  "0000011111100000",
  "0000011111100000",
  "0011111111111100",
  "0001000000001000",
  "0001000000001000",
  "0000111111110000",
};

// からから: からからで あつそうな さぼてんきくん
const char *MARK_KARAKARA[16] = {
  "0000000110001000",
  "0010001111000100",
  "0100011111101000",
  "0010011111100100",
  "0100010110100000",
  "0000011111111100",
  "0011111001111110",
  "0111110000100110",
  "0110011111100110",
  "0110011111100110",
  "0110011111100000",
  "0000011111100000",
  "0011111111111100",
  "0001000000001000",
  "0001000000001000",
  "0000111111110000",
};

// からから（絵2）
const char *MARK_KARAKARA2[16] = {
  "0000000110000100",
  "0100001111001000",
  "0010011111100100",
  "0100011111101000",
  "0010010110100000",
  "0000011111111100",
  "0011111001111110",
  "0111110110100110",
  "0110011111100110",
  "0110011111100110",
  "0110011111100000",
  "0000011111100000",
  "0011111111111100",
  "0001000000001000",
  "0001000000001000",
  "0000111111110000",
};

// いたい！: タッチして、びっくりした さぼてんきくん（絵1）
const char *MARK_ITAI[16] = {
  "1000000110000001",
  "0100001111000010",
  "0000011111100000",
  "0110010110100000",
  "0110011001100110",
  "0110010110100110",
  "0110011001100110",
  "0111111001100110",
  "0011111111111110",
  "0000011111111100",
  "0000011111100000",
  "0000011111100000",
  "0011111111111100",
  "0001000000001000",
  "0001000000001000",
  "0000111111110000",
};

// いたい！（絵2）
const char *MARK_ITAI2[16] = {
  "0100000110000010",
  "1000001111000001",
  "0000011111100000",
  "0110010110100000",
  "0110011001100110",
  "0110010110100110",
  "0110011001100110",
  "0111111001100110",
  "0011111111111110",
  "0000011111111100",
  "0000011111100000",
  "0000011111100000",
  "0011111111111100",
  "0001000000001000",
  "0001000000001000",
  "0000111111110000",
};

// えへへ: なでられて、うれしい さぼてんきくん（絵1）
const char *MARK_TERE[16] = {
  "0001000110001000",
  "0011101111011100",
  "0001011111101000",
  "0110011111100000",
  "0110010110100110",
  "0110011111100110",
  "0110010110100110",
  "0111111001100110",
  "0011111111111110",
  "0000011111111100",
  "0000011111100000",
  "0000011111100000",
  "0011111111111100",
  "0001000000001000",
  "0001000000001000",
  "0000111111110000",
};

// えへへ（絵2）
const char *MARK_TERE2[16] = {
  "0000000110000000",
  "0001001111001000",
  "0000011111100000",
  "0110011111100000",
  "0110010110100110",
  "0110011111100110",
  "0110010110100110",
  "0111111001100110",
  "0011111111111110",
  "0000011111111100",
  "0000011111100000",
  "0000011111100000",
  "0011111111111100",
  "0001000000001000",
  "0001000000001000",
  "0000111111110000",
};

// =====================================================================
//  かえてみよう ここまで（ここから下は、なれてきたら読んでみよう）
// =====================================================================

U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE);
Preferences prefs;

const int MARK_SIZE = 16;
const int MARK_SCALE = 2;

// ---- 0と1の絵を、画面にかく（scale は 1ドットを 何倍で出すか）----
void drawMarkS(const char *const mark[], int x, int y, int scale) {
  for (int row = 0; row < MARK_SIZE; row++) {
    const char *line = mark[row];
    for (int col = 0; col < MARK_SIZE && line[col] != '\0'; col++) {
      if (line[col] == '1') {
        display.drawBox(x + col * scale, y + row * scale, scale, scale);
      }
    }
  }
}
void drawMark(const char *const mark[], int x, int y) {
  drawMarkS(mark, x, y, MARK_SCALE);
}

// ---- かたむきセンサー（MPU6050）を、Wire で 直接 よむ ----
const uint8_t MPU_ADDR = 0x68;
bool mpuOk = false;
float tilt = 0;          // かたむき（-1〜1 くらい）。なめらかに した 値
float accMag = 1.0f;     // いまの 力の 大きさ（1 = じっと している）

bool mpuBegin() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);      // PWR_MGMT_1: ねむりを とく
  Wire.write(0x00);
  return Wire.endTransmission() == 0;
}

bool mpuRead(float &ax, float &ay, float &az) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);      // ACCEL_XOUT_H から 6バイト
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MPU_ADDR, 6) != 6) return false;
  int16_t x = (Wire.read() << 8) | Wire.read();
  int16_t y = (Wire.read() << 8) | Wire.read();
  int16_t z = (Wire.read() << 8) | Wire.read();
  ax = x / 16384.0f;     // ±2g の とき、16384 が 1g
  ay = y / 16384.0f;
  az = z / 16384.0f;
  return true;
}

// 毎回 よんで、かたむき と ふりを 更新する。ふったら true
bool shakeEdge = false;
unsigned long shakeBlockMs = 0;
void sensorUpdate(unsigned long now) {
  shakeEdge = false;
  float ax, ay, az;
  if (!mpuRead(ax, ay, az)) return;
  float v = (TILT_AXIS == 0) ? ax : ay;
  v = v * TILT_SIGN;
  tilt = tilt * 0.75f + v * 0.25f;
  accMag = sqrtf(ax * ax + ay * ay + az * az);
  if (fabsf(accMag - 1.0f) > SHAKE_G && now >= shakeBlockMs) {
    shakeEdge = true;
    shakeBlockMs = now + 700;     // つづけて 何回も 反応しない ように
  }
}

// ---- 画面の きまり ----
const int FIELD_TOP = 16;                  // 画面の うえの もじ の 下から
const int CACTUS_Y = 48;                   // さぼてんきくんの うえの 場所（たて）
const int CACTUS_H = 16;
const int MAX_ITEM = 6;

// ものの しゅるい
const int T_DROP = 0;
const int T_GOLD = 1;
const int T_ROCK = 2;

struct Item {
  bool on;
  float x;
  float y;
  float speed;     // 1びょうに おちる ドット
  int type;
};
Item item[MAX_ITEM];

// 状態
const int S_IDLE = 0;    // はじめの画面
const int S_READY = 1;   // よーい…
const int S_PLAY = 2;    // あそんでいる
const int S_RESULT = 3;  // けっか
int state = S_IDLE;

unsigned long stateMs = 0;      // この状態に なった とき
unsigned long lastMs = 0;       // 前の ようすを 見た とき
unsigned long nextSpawnMs = 0;  // つぎの ものが 出る とき
unsigned long faceMs = 0;       // さぼてんきくんの かおが かわった とき
int faceKind = 0;               // 0: ふつう、1: てれてれ、2: いたい
unsigned long msgMs = 0;        // 「+1」などを 出した とき
int msgPoint = 0;
float msgX = 0;
int score = 0;
int bestScore = 0;
bool newBest = false;
float cactusX = 64;             // さぼてんきくんの まんなか（よこ）

void drawMarkFrame(const char *const a[], const char *const b[], int x, int y, int scale, unsigned long now) {
  int frame = (now / ANIME_MS) % 2;
  drawMarkS(frame ? b : a, x, y, scale);
}

// ものを かく（cx, cy は まんなか）
void drawItem(int cx, int cy, int type) {
  if (type == T_ROCK) {
    // いし
    display.drawBox(cx - 3, cy - 2, 7, 5);
    display.drawHLine(cx - 2, cy - 3, 5);
    display.setDrawColor(0);
    display.drawPixel(cx - 1, cy - 1);
    display.setDrawColor(1);
    return;
  }
  if (type == T_GOLD) {
    // きんいろの しずく（まるい線の形）
    display.drawTriangle(cx, cy - 6, cx - 3, cy - 1, cx + 3, cy - 1);
    display.drawCircle(cx, cy + 1, 4, U8G2_DRAW_ALL);
    display.drawPixel(cx, cy + 1);
    display.drawPixel(cx + 6, cy - 4);      // きらきら
    display.drawPixel(cx + 5, cy - 5);
    display.drawPixel(cx + 7, cy - 5);
    return;
  }
  // ふつうの しずく（ぬりつぶし）
  display.drawTriangle(cx, cy - 5, cx - 3, cy, cx + 3, cy);
  display.drawDisc(cx, cy + 2, 3, U8G2_DRAW_ALL);
}

void spawnItem(unsigned long now, float level) {
  for (int i = 0; i < MAX_ITEM; i++) {
    if (item[i].on) continue;
    Item &it = item[i];
    it.on = true;
    it.x = 8 + random(0, 112);
    it.y = FIELD_TOP;
    int r = random(0, 100);
    if (r < ROCK_PERCENT) {
      it.type = T_ROCK;
      it.speed = (FALL_MIN + FALL_MAX) / 2.0f;
    } else if (r < ROCK_PERCENT + GOLD_PERCENT) {
      it.type = T_GOLD;
      it.speed = FALL_MAX * 1.7f;
    } else {
      it.type = T_DROP;
      it.speed = FALL_MIN + random(0, FALL_MAX - FALL_MIN + 1);
    }
    it.speed *= level;
    break;
  }
  nextSpawnMs = now + SPAWN_MIN_MS + random(0, (long)(SPAWN_MAX_MS - SPAWN_MIN_MS + 1));
}

void clearItems() {
  for (int i = 0; i < MAX_ITEM; i++) item[i].on = false;
}

// ものを うけた（i は、item の 番号。Arduino は 関数の 引数に 自分で 作った 型を 使うと エラーに なる ことが あるので、番号で わたす）
void caught(int i, unsigned long now) {
  Item &it = item[i];
  int pt = (it.type == T_GOLD) ? POINT_GOLD : (it.type == T_ROCK ? POINT_ROCK : POINT_NORMAL);
  score += pt;
  if (score < 0) score = 0;
  msgMs = now;
  msgPoint = pt;
  msgX = cactusX;
  faceMs = now;
  faceKind = (pt < 0) ? 2 : (pt >= POINT_GOLD ? 1 : 0);
  it.on = false;
}

void startGame(unsigned long now) {
  state = S_READY;
  stateMs = now;
  score = 0;
  newBest = false;
  faceKind = 0;
  cactusX = 64;
  clearItems();
}

void drawHud(unsigned long now) {
  char line[24];
  display.setFont(u8g2_font_b12_t_japanese2);
  long remain = (long)GAME_MS - (long)(now - stateMs);
  if (remain < 0) remain = 0;
  snprintf(line, sizeof(line), "のこり%ld", (remain + 999) / 1000);
  display.drawUTF8(0, 12, line);
  snprintf(line, sizeof(line), "%dてん", score);
  int w = display.getUTF8Width(line);
  display.drawUTF8(128 - w, 12, line);
}

void drawScreen(unsigned long now) {
  char line[40];
  display.clearBuffer();
  display.setFont(u8g2_font_b12_t_japanese2);

  if (!mpuOk) {
    display.drawUTF8(0, 13, "センサーが");
    display.drawUTF8(0, 29, "みつからないよ");
    display.drawUTF8(0, 45, "つなぎかたを");
    display.drawUTF8(0, 61, "たしかめてね");
  } else if (state == S_IDLE) {
    drawMarkFrame(MARK_KAITEKI, MARK_KAITEKI2, 96, 4, MARK_SCALE, now);
    display.drawUTF8(0, 13, "さぼてんキャッチ");
    display.drawUTF8(0, 29, "ふると");
    display.drawUTF8(0, 45, "スタート!");
    snprintf(line, sizeof(line), "ベスト %dてん", bestScore);
    display.drawUTF8(0, 62, line);
  } else if (state == S_READY) {
    drawMarkS(MARK_KAITEKI, 56, CACTUS_Y, 1);
    display.drawUTF8(40, 36, "よーい…");
  } else if (state == S_PLAY) {
    const char *const *m = MARK_KAITEKI;
    const char *const *m2 = MARK_KAITEKI2;
    if (now - faceMs < 600) {
      if (faceKind == 1) { m = MARK_TERE; m2 = MARK_TERE2; }
      else if (faceKind == 2) { m = MARK_ITAI; m2 = MARK_ITAI2; }
    }
    drawMarkFrame(m, m2, (int)cactusX - 8, CACTUS_Y, 1, now);
    for (int i = 0; i < MAX_ITEM; i++) {
      if (!item[i].on) continue;
      drawItem((int)item[i].x, (int)item[i].y, item[i].type);
    }
    if (now - msgMs < 500 && msgMs > 0) {
      snprintf(line, sizeof(line), "%+d", msgPoint);
      int tx = (int)msgX + 10;
      if (tx > 110) tx = (int)msgX - 26;
      display.drawStr(tx, CACTUS_Y + 10, line);
    }
    drawHud(now);
  } else {
    // けっか
    const char *const *m = MARK_KARAKARA;
    const char *const *m2 = MARK_KARAKARA2;
    if (score > SCORE_GREAT) { m = MARK_TERE; m2 = MARK_TERE2; }
    else if (score > SCORE_GOOD) { m = MARK_KAITEKI; m2 = MARK_KAITEKI2; }
    drawMarkFrame(m, m2, 96, 4, MARK_SCALE, now);
    display.drawUTF8(0, 13, "おしまい!");
    snprintf(line, sizeof(line), "%dてん", score);
    display.drawUTF8(0, 32, line);
    if (newBest) {
      display.drawUTF8(0, 48, "しんきろく!");
    } else {
      snprintf(line, sizeof(line), "ベスト %dてん", bestScore);
      display.drawUTF8(0, 48, line);
    }
    display.drawUTF8(0, 62, "ふると もういちど");
  }
  display.sendBuffer();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  display.begin();
  display.setBusClock(400000);
  display.enableUTF8Print();
  display.setFont(u8g2_font_b12_t_japanese2);

  mpuOk = mpuBegin();
  Serial.printf("MPU6050 %s\n", mpuOk ? "OK" : "みつかりません");

  prefs.begin("kyatchi", false);
  bestScore = prefs.getInt("best", 0);
  randomSeed(esp_random() ^ micros());
  lastMs = millis();
}

void loop() {
  unsigned long now = millis();
  float dt = (now - lastMs) / 1000.0f;
  lastMs = now;

  if (!mpuOk) {                       // センサーが ないとき: ときどき さがす
    drawScreen(now);
    delay(500);
    mpuOk = mpuBegin();
    return;
  }
  sensorUpdate(now);

  if (state == S_IDLE) {
    if (shakeEdge) startGame(now);
  } else if (state == S_READY) {
    if (now - stateMs >= 1000) {
      state = S_PLAY;
      stateMs = now;
      nextSpawnMs = now + 400;
      msgMs = 0;
    }
  } else if (state == S_PLAY) {
    // かたむきで、さぼてんきくんを うごかす
    float t = tilt / TILT_MAX;
    if (t > 1) t = 1;
    if (t < -1) t = -1;
    cactusX = 64 + t * 56;

    float level = 1.0f + 0.5f * (float)(now - stateMs) / (float)GAME_MS;   // だんだん はやく
    if (now >= nextSpawnMs) spawnItem(now, level);
    for (int i = 0; i < MAX_ITEM; i++) {
      Item &it = item[i];
      if (!it.on) continue;
      it.y += it.speed * dt;
      // さぼてんきくんの 高さに 来た とき、よこが ちかければ うけた
      if (it.y >= CACTUS_Y && it.y <= CACTUS_Y + CACTUS_H - 4 && fabsf(it.x - cactusX) <= CATCH_W) {
        caught(i, now);
      } else if (it.y > 68) {
        it.on = false;                // うけそこない（ばつは なし）
      }
    }
    if (now - stateMs >= GAME_MS) {
      state = S_RESULT;
      stateMs = now;
      newBest = false;
      if (score > bestScore) {
        bestScore = score;
        prefs.putInt("best", bestScore);
        newBest = true;
      }
      Serial.printf("けっか %dてん（ベスト %dてん）\n", score, bestScore);
    }
  } else {  // S_RESULT
    if (shakeEdge && now - stateMs >= 1500) startGame(now);   // ふると もういちど
  }

  drawScreen(now);
  delay(8);
}
