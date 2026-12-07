// さぼてんかたむき（ESP32 + 0.96インチOLED + かたむきセンサー MPU6050）
//
// 「さぼてんきけい」の、追加パックの プログラムです。
// かたむけて あそぶ ゲームが、3つ。ひとつの プログラムに、入っています。
//   ① めいろボール … ボードを かたむけて、ボールを ゴールまで ころがす
//   ② すいへいき   … ボードが どれだけ かたむいているか、見える。まっすぐ（すいへい）で、さぼてんきくんが よろこぶ
//   ③ ブロックくずし … かたむけて パドルを うごかし、ボールを うちかえして ブロックを くずす
// ワイヤーは いりません。さいしょの 画面で、あそぶものを えらびます。
//
// かたむきを はかる 部品（MPU6050、GY-521 という 基板）を、OLEDと おなじ 線に つなぎます。
// ※ MPU6500 や MPU9250 の 基板（アドレス 0x68）でも、うごく ことが あります。
//
// このプログラムは Wi-Fi / Bluetooth を一切使いません（WiFi.h などを読み込んでいません）。
// ライブラリは、U8g2 だけです（MPU6050は、Wire で 直接 よみます）。
//
// 必要なライブラリ: U8g2 （olikraus）
// ボード設定: ツール → ボード → esp32 → 「ESP32 Dev Module」
//
// 配線（さぼてんキャッチと おなじ です）:
//   ESP32 3V3     → OLED VDD、MPU6050 VCC
//   ESP32 GND     → OLED GND、MPU6050 GND
//   ESP32 GPIO21  → OLED SDA、MPU6050 SDA   （同じ穴の列に さす）
//   ESP32 GPIO22  → OLED SCK、MPU6050 SCL   （同じ穴の列に さす）
//   MPU6050 の AD0 は、どこにも つながない（アドレスは 0x68 になります）
//
// つかいかた:
//   【さいしょの 画面】ボードを うえ・した（手前・おく）に かたむけて、あそぶものを えらびます。ボードを ふると けってい。
//   【めいろボール】かたむけて、ボールを ゴール（四角）まで。まるい あなに おちると、はじめに もどります。
//                   ゴールすると、タイムが 出ます。ふると、さいしょの 画面に もどります。（めいろは 3つ。つぎの めいろに すすみます）
//   【すいへいき】  まんなかの まるに、小さい まるが 入ると、すいへい。ふると、さいしょの 画面に もどります。
//   【ブロックくずし】かたむけて、パドルを うごかし、ボールを うちかえす。ぜんぶ くずすと クリア。ボールは 3こ。
//                   おわったら、ふると さいしょの 画面に もどります。
//   ※ 動きが ぎゃくに なる ときは、下の TILT_SIGN を 1 と -1 で いれかえよう。
//   ※ 左右が たてに うごく ときは、TILT_AXIS を 0 と 1 で いれかえよう。たてだけ ぎゃくの ときは、TILT_Y_SIGN。

#include <Wire.h>
#include <U8g2lib.h>
#include <Preferences.h>

// =====================================================================
//  かえてみよう！（ここから下を書きかえると、ゲームがかわります）
//  書きかえたら、もう一度「書き込み」ボタン（→）をおしてね。
// =====================================================================

// ---- ① かたむきの ぐあいを かえてみよう ----
const int TILT_AXIS = 1;                  // 0 = X を よこに つかう、1 = Y を よこに つかう（センサーの さしかたで かえる。いまは、配線図の さしかたに あわせてある）
const int TILT_SIGN = -1;                 // 1 か -1。よこが ぎゃくに うごく ときは、1 と -1 を いれかえる
const int TILT_Y_SIGN = 1;                // 1 か -1。たてが ぎゃくに うごく ときは、1 と -1 を いれかえる
const float TILT_MAX = 0.45;              // これだけ かたむけると、はしまで いく（パドル・ボールの もくひょう）。小さいと すこし かたむけるだけで うごく
const float SHAKE_G = 0.8;                // ふったと みなす つよさ。反応しすぎる ときは 大きく、反応しない ときは 小さく
const unsigned long ANIME_MS = 500;       // さぼてんきくんの 絵の きりかえの間かく（ミリ秒）。50より小さくしないでね

// ---- ② めいろボール ----
const float MAZE_ACC = 300.0f;            // かたむけた ときの ころがりやすさ。大きいと はやく ころがる
const float MAZE_MAX_SPEED = 80.0f;       // ボールの いちばん はやい はやさ

// ---- ③ すいへいき ----
const float LEVEL_OK_DEG = 3.0f;          // この 角度（ど）より 小さいと「すいへい」

// ---- ④ ブロックくずし ----
const int LIVES = 3;                      // ボールの かず
const int PADDLE_W = 22;                  // パドルの 長さ（ドット）。大きいと かんたん
const float BALL_SPEED = 62.0f;           // ボールの はやさ（1びょうに すすむ ドット）。大きいと むずかしい
const float BALL_SPEED_UP = 1.2f;         // ブロックを くずすたびに、ふえる はやさ
const float BALL_SPEED_MAX = 105.0f;      // はやさの じょうげん

// ---- ⑤ 0と1で 絵をかえてみよう ----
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
float tiltX = 0;         // よこの かたむき（-1〜1 くらい。みぎに かたむけると プラス）
float tiltY = 0;         // たての かたむき（-1〜1 くらい。てまえに かたむけると プラス）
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

float clampf(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

// 毎回 よんで、かたむき と ふりを 更新する
bool shakeEdge = false;
unsigned long shakeBlockMs = 0;
void sensorUpdate(unsigned long now) {
  shakeEdge = false;
  float ax, ay, az;
  if (!mpuRead(ax, ay, az)) return;
  float rx, ry;
  if (TILT_AXIS == 0) {
    rx = ax * TILT_SIGN;
    ry = -ay * TILT_SIGN;
  } else {
    rx = ay * TILT_SIGN;
    ry = ax * TILT_SIGN;
  }
  ry = ry * TILT_Y_SIGN;
  tiltX = tiltX * 0.75f + clampf(rx, -1, 1) * 0.25f;
  tiltY = tiltY * 0.75f + clampf(ry, -1, 1) * 0.25f;
  accMag = sqrtf(ax * ax + ay * ay + az * az);
  if (fabsf(accMag - 1.0f) > SHAKE_G && now >= shakeBlockMs) {
    shakeEdge = true;
    shakeBlockMs = now + 700;     // つづけて 何回も 反応しない ように
  }
}

void drawMarkFrame(const char *const a[], const char *const b[], int x, int y, int scale, unsigned long now) {
  int frame = (now / ANIME_MS) % 2;
  drawMarkS(frame ? b : a, x, y, scale);
}

// ---- 全体の 状態 ----
const int MODE_MENU = 0;
const int MODE_MAZE = 1;
const int MODE_LEVEL = 2;
const int MODE_BLOCK = 3;
int mode = MODE_MENU;
int cursorPos = 0;               // さいしょの 画面で えらんでいる もの（0〜2）
unsigned long cursorMs = 0;      // カーソルが うごいた とき
unsigned long modeMs = 0;        // この ゲームに なった とき

const int S_READY = 0;           // よーい…
const int S_PLAY = 1;            // あそんでいる
const int S_RESULT = 2;          // けっか
int st = S_READY;
unsigned long stateMs = 0;       // この 状態に なった とき
unsigned long lastMs = 0;        // 前の ようすを 見た とき

void enterMode(int m, unsigned long now);

// =====================================================================
//  ① めいろボール
// =====================================================================
// 画面を 16 × 8 マスに わけます（1マス 8ドット）。
// #: かべ   .: みち   S: スタート   G: ゴール（四角）   o: あな（おちると スタートに もどる）
const char *const MAZE[3][8] = {
  {
    "################",
    "#S.#.....#.....#",
    "#..#.###.#.###.#",
    "#..#.#...#...#.#",
    "#....#.#####.#.#",
    "#.####.......#G#",
    "#..............#",
    "################"
  },
  {
    "################",
    "#S....#o#o....##",
    "#####.#.#.#.#.##",
    "#...#.#..o#.#.##",
    "#.###.#####.#.##",
    "#o..........#G##",
    "################",
    "################"
  },
  {
    "################",
    "#S#o.o.o......##",
    "#.###.###.###.##",
    "#...#o.o#.#...##",
    "###.#####.#.####",
    "#o........#..G##",
    "################",
    "################"
  }
};
const int MAZE_COUNT = 3;

int mazeLevel = 0;               // いま あそんでいる めいろ（0〜2）
int nextMaze = 0;                // つぎに あそぶ めいろ
float ballX = 12, ballY = 12;    // ボールの まんなか
float ballVX = 0, ballVY = 0;
float startX = 12, startY = 12;
int falls = 0;                   // あなに おちた かず
unsigned long playMs = 0;        // あそびはじめた とき
unsigned long clearMs = 0;       // ゴールまでの 時間
bool mazeNewBest = false;
unsigned long mazeBest[3] = {0, 0, 0};
unsigned long fallMs = 0;        // あなに おちた とき

char tileAt(int tx, int ty) {
  if (tx < 0 || tx >= 16 || ty < 0 || ty >= 8) return '#';
  return MAZE[mazeLevel][ty][tx];
}

bool blockedAt(float x, float y) {
  const float h = 2.2f;          // ボールの はんぶんの 大きさ
  return tileAt((int)((x - h) / 8), (int)((y - h) / 8)) == '#' ||
         tileAt((int)((x + h) / 8), (int)((y - h) / 8)) == '#' ||
         tileAt((int)((x - h) / 8), (int)((y + h) / 8)) == '#' ||
         tileAt((int)((x + h) / 8), (int)((y + h) / 8)) == '#';
}

void mazeStart(unsigned long now) {
  mazeLevel = nextMaze;
  for (int ty = 0; ty < 8; ty++) {
    for (int tx = 0; tx < 16; tx++) {
      if (MAZE[mazeLevel][ty][tx] == 'S') {
        startX = tx * 8 + 4;
        startY = ty * 8 + 4;
      }
    }
  }
  ballX = startX;
  ballY = startY;
  ballVX = 0;
  ballVY = 0;
  falls = 0;
  mazeNewBest = false;
  st = S_READY;
  stateMs = now;
}

void mazeUpdate(unsigned long now, float dt) {
  if (st == S_READY) {
    if (now - stateMs >= 1000) {
      st = S_PLAY;
      stateMs = now;
      playMs = now;
    }
    return;
  }
  if (st == S_RESULT) {
    if (shakeEdge && now - stateMs >= 1500) enterMode(MODE_MENU, now);
    return;
  }
  // ころがす
  ballVX += tiltX * MAZE_ACC * dt;
  ballVY += tiltY * MAZE_ACC * dt;
  ballVX -= ballVX * 2.0f * dt;                      // すこし ずつ おそく なる
  ballVY -= ballVY * 2.0f * dt;
  ballVX = clampf(ballVX, -MAZE_MAX_SPEED, MAZE_MAX_SPEED);
  ballVY = clampf(ballVY, -MAZE_MAX_SPEED, MAZE_MAX_SPEED);
  float nx = ballX + ballVX * dt;
  if (!blockedAt(nx, ballY)) ballX = nx; else ballVX = -ballVX * 0.3f;
  float ny = ballY + ballVY * dt;
  if (!blockedAt(ballX, ny)) ballY = ny; else ballVY = -ballVY * 0.3f;

  int tx = (int)(ballX / 8);
  int ty = (int)(ballY / 8);
  char c = tileAt(tx, ty);
  if (c == 'o') {
    float dx = ballX - (tx * 8 + 4);
    float dy = ballY - (ty * 8 + 4);
    if (dx * dx + dy * dy < 12.0f) {                 // あなに おちた
      falls++;
      fallMs = now;
      ballX = startX;
      ballY = startY;
      ballVX = 0;
      ballVY = 0;
    }
  } else if (c == 'G') {                             // ゴール
    st = S_RESULT;
    stateMs = now;
    clearMs = now - playMs;
    if (mazeBest[mazeLevel] == 0 || clearMs < mazeBest[mazeLevel]) {
      mazeBest[mazeLevel] = clearMs;
      char key[8];
      snprintf(key, sizeof(key), "m%d", mazeLevel);
      prefs.putULong(key, clearMs);
      mazeNewBest = true;
    }
    nextMaze = (mazeLevel + 1) % MAZE_COUNT;
    Serial.printf("めいろ%d ゴール %lu ミリびょう（あな %dかい）\n", mazeLevel + 1, clearMs, falls);
  }
}

void mazeDraw(unsigned long now) {
  char line[40];
  if (st == S_RESULT) {
    drawMarkFrame(MARK_TERE, MARK_TERE2, 96, 4, MARK_SCALE, now);
    display.setFont(u8g2_font_b12_t_japanese2);
    display.drawUTF8(0, 13, "ゴール!");
    snprintf(line, sizeof(line), "%lu.%luびょう", clearMs / 1000, (clearMs % 1000) / 100);
    display.drawUTF8(0, 29, line);
    if (mazeNewBest) {
      display.drawUTF8(0, 45, "しんきろく!");
    } else {
      snprintf(line, sizeof(line), "ベスト %lu.%lu", mazeBest[mazeLevel] / 1000, (mazeBest[mazeLevel] % 1000) / 100);
      display.drawUTF8(0, 45, line);
    }
    display.drawUTF8(0, 62, "ふると もどる");
    return;
  }
  // めいろ
  for (int ty = 0; ty < 8; ty++) {
    for (int tx = 0; tx < 16; tx++) {
      char c = MAZE[mazeLevel][ty][tx];
      int px = tx * 8, py = ty * 8;
      if (c == '#') {
        display.drawBox(px, py, 8, 8);
      } else if (c == 'o') {
        display.drawCircle(px + 4, py + 4, 3, U8G2_DRAW_ALL);
      } else if (c == 'G') {
        display.drawFrame(px + 1, py + 1, 6, 6);
        display.drawPixel(px + 3, py + 3);
        display.drawPixel(px + 4, py + 4);
      }
    }
  }
  // ボール
  display.drawDisc((int)ballX, (int)ballY, 2, U8G2_DRAW_ALL);
  // うえの かべに、ばんごうと 時間（くろい もじ）
  display.setDrawColor(0);
  display.setFont(u8g2_font_5x7_tr);
  unsigned long t = (st == S_PLAY) ? (now - playMs) : 0;
  snprintf(line, sizeof(line), "%d/%d  %lu.%lus", mazeLevel + 1, MAZE_COUNT, t / 1000, (t % 1000) / 100);
  display.drawStr(2, 7, line);
  display.setDrawColor(1);
  if (st == S_READY) {
    display.setDrawColor(0);
    display.drawBox(34, 26, 60, 16);
    display.setDrawColor(1);
    display.setFont(u8g2_font_b12_t_japanese2);
    display.drawUTF8(40, 39, "よーい…");
  }
}

// =====================================================================
//  ② すいへいき
// =====================================================================
void levelDraw(unsigned long now) {
  char line[40];
  display.setFont(u8g2_font_b12_t_japanese2);
  float degX = asinf(clampf(tiltX, -1, 1)) * 57.2958f;
  float degY = asinf(clampf(tiltY, -1, 1)) * 57.2958f;
  snprintf(line, sizeof(line), "よこ %+.0fど", degX);
  display.drawUTF8(0, 13, line);
  snprintf(line, sizeof(line), "たて %+.0fど", degY);
  display.drawUTF8(0, 29, line);
  bool ok = (fabsf(degX) < LEVEL_OK_DEG && fabsf(degY) < LEVEL_OK_DEG);
  if (ok) {
    drawMarkFrame(MARK_TERE, MARK_TERE2, 0, 40, 1, now);
    display.drawUTF8(20, 52, "すいへい!");
  } else {
    drawMarkFrame(MARK_KARAKARA, MARK_KARAKARA2, 0, 40, 1, now);
  }
  // まるい 水平器（みぎがわ）
  const int cx = 96, cy = 32;
  display.drawCircle(cx, cy, 30, U8G2_DRAW_ALL);
  display.drawLine(cx - 30, cy, cx - 8, cy);
  display.drawLine(cx + 8, cy, cx + 30, cy);
  display.drawLine(cx, cy - 30, cx, cy - 8);
  display.drawLine(cx, cy + 8, cx, cy + 30);
  display.drawCircle(cx, cy, 5, U8G2_DRAW_ALL);        // まんなかの しるし（ここに 入れる）
  float bx = cx + clampf(tiltX / 0.5f, -1, 1) * 25;
  float by = cy + clampf(tiltY / 0.5f, -1, 1) * 25;
  if (ok) display.drawDisc((int)bx, (int)by, 3, U8G2_DRAW_ALL);
  else display.drawCircle((int)bx, (int)by, 3, U8G2_DRAW_ALL);
}

// =====================================================================
//  ③ ブロックくずし
// =====================================================================
const int BR_COLS = 8;
const int BR_ROWS = 3;
const int BR_TOP = 15;           // ブロックの いちばん うえ（たて）
const int BR_PITCH_Y = 6;
const int PADDLE_Y = 58;
bool brick[BR_ROWS][BR_COLS];
int bricksLeft = 0;
float padX = 64;
float blX = 64, blY = 50, blVX = 0, blVY = 0;
float blSpeed = BALL_SPEED;
int lives = LIVES;
int blockScore = 0;
int blockBest = 0;
bool blockClear = false;
bool blockNewBest = false;

void blockServe(unsigned long now) {
  blX = padX;
  blY = PADDLE_Y - 3;
  blVX = (random(0, 2) ? 1 : -1) * 20.0f;
  blVY = -blSpeed;
  st = S_READY;
  stateMs = now;
}

void blockStart(unsigned long now) {
  for (int r = 0; r < BR_ROWS; r++)
    for (int c = 0; c < BR_COLS; c++) brick[r][c] = true;
  bricksLeft = BR_ROWS * BR_COLS;
  lives = LIVES;
  blockScore = 0;
  blockClear = false;
  blockNewBest = false;
  blSpeed = BALL_SPEED;
  padX = 64;
  blockServe(now);
}

// ボールの すみが ブロックに あたったら、ブロックを けして true
bool hitBrick(float x, float y) {
  for (int k = 0; k < 4; k++) {
    float px = x + ((k & 1) ? 1.0f : -1.0f);
    float py = y + ((k & 2) ? 1.0f : -1.0f);
    int c = (int)px / 16;
    int r = ((int)py - BR_TOP) / BR_PITCH_Y;
    if (py < BR_TOP || c < 0 || c >= BR_COLS || r < 0 || r >= BR_ROWS) continue;
    if (!brick[r][c]) continue;
    int offY = ((int)py - BR_TOP) % BR_PITCH_Y;
    int offX = (int)px % 16;
    if (offY >= 4 || offX < 1 || offX > 14) continue;   // ブロックの すきま
    brick[r][c] = false;
    bricksLeft--;
    blockScore++;
    blSpeed = min(BALL_SPEED_MAX, blSpeed + BALL_SPEED_UP);
    return true;
  }
  return false;
}

void blockFinish(unsigned long now) {
  st = S_RESULT;
  stateMs = now;
  blockNewBest = false;
  if (blockScore > blockBest) {
    blockBest = blockScore;
    prefs.putInt("bk", blockBest);
    blockNewBest = true;
  }
  Serial.printf("ブロックくずし %dこ（ベスト %dこ）\n", blockScore, blockBest);
}

void blockUpdate(unsigned long now, float dt) {
  // パドルは いつも かたむきで うごく
  float t = clampf(tiltX / TILT_MAX, -1, 1);
  padX = 64 + t * (64 - PADDLE_W / 2 - 1);
  if (st == S_RESULT) {
    if (shakeEdge && now - stateMs >= 1500) enterMode(MODE_MENU, now);
    return;
  }
  if (st == S_READY) {
    blX = padX;
    blY = PADDLE_Y - 3;
    if (now - stateMs >= 1000) {
      st = S_PLAY;
      stateMs = now;
    }
    return;
  }
  // ボールを うごかす
  blX += blVX * dt;
  if (blX < 1) { blX = 1; blVX = fabsf(blVX); }
  if (blX > 126) { blX = 126; blVX = -fabsf(blVX); }
  if (hitBrick(blX, blY)) blVX = -blVX;
  blY += blVY * dt;
  if (blY < 14) { blY = 14; blVY = fabsf(blVY); }
  if (hitBrick(blX, blY)) blVY = -blVY;

  // パドルに あたった
  if (blVY > 0 && blY >= PADDLE_Y - 2 && blY <= PADDLE_Y + 3 && fabsf(blX - padX) <= PADDLE_W / 2 + 1) {
    float k = clampf((blX - padX) / (PADDLE_W / 2.0f), -1, 1);
    blVX = k * blSpeed * 0.8f;
    blVY = -sqrtf(max(100.0f, blSpeed * blSpeed - blVX * blVX));
    blY = PADDLE_Y - 3;
  }
  // 下に おちた
  if (blY > 66) {
    lives--;
    if (lives <= 0) {
      blockClear = false;
      blockFinish(now);
    } else {
      blockServe(now);
    }
  }
  if (bricksLeft <= 0) {
    blockClear = true;
    blockFinish(now);
  }
}

void blockDraw(unsigned long now) {
  char line[40];
  display.setFont(u8g2_font_b12_t_japanese2);
  if (st == S_RESULT) {
    const char *const *m = blockClear ? MARK_TERE : MARK_KARAKARA;
    const char *const *m2 = blockClear ? MARK_TERE2 : MARK_KARAKARA2;
    drawMarkFrame(m, m2, 96, 4, MARK_SCALE, now);
    display.drawUTF8(0, 13, blockClear ? "クリア!" : "おしまい!");
    snprintf(line, sizeof(line), "%dこ くずした", blockScore);
    display.drawUTF8(0, 29, line);
    if (blockNewBest) {
      display.drawUTF8(0, 45, "しんきろく!");
    } else {
      snprintf(line, sizeof(line), "ベスト %dこ", blockBest);
      display.drawUTF8(0, 45, line);
    }
    display.drawUTF8(0, 62, "ふると もどる");
    return;
  }
  snprintf(line, sizeof(line), "ボール%d", lives);
  display.drawUTF8(0, 12, line);
  snprintf(line, sizeof(line), "%dこ", blockScore);
  display.drawUTF8(128 - display.getUTF8Width(line), 12, line);
  display.drawHLine(0, 13, 128);
  for (int r = 0; r < BR_ROWS; r++) {
    for (int c = 0; c < BR_COLS; c++) {
      if (brick[r][c]) display.drawBox(c * 16 + 1, BR_TOP + r * BR_PITCH_Y, 14, 4);
    }
  }
  display.drawBox((int)(padX - PADDLE_W / 2), PADDLE_Y, PADDLE_W, 3);
  display.drawBox((int)blX - 1, (int)blY - 1, 3, 3);
  if (st == S_READY) {
    display.drawUTF8(40, 46, "よーい…");
  }
}

// =====================================================================
//  さいしょの 画面
// =====================================================================
const char *const MENU_NAME[3] = {"めいろボール", "すいへいき", "ブロックくずし"};

void menuUpdate(unsigned long now) {
  if (now - cursorMs > 400) {
    if (tiltY > 0.3f && cursorPos < 2) { cursorPos++; cursorMs = now; }
    else if (tiltY < -0.3f && cursorPos > 0) { cursorPos--; cursorMs = now; }
  }
  if (shakeEdge && now - modeMs >= 1000) {
    enterMode(cursorPos + 1, now);
  }
}

void menuDraw(unsigned long now) {
  display.setFont(u8g2_font_b12_t_japanese2);
  drawMarkFrame(MARK_KAITEKI, MARK_KAITEKI2, 96, 4, MARK_SCALE, now);
  display.drawUTF8(0, 13, "えらんで ふる");
  for (int i = 0; i < 3; i++) {
    int y = 29 + i * 16;
    if (i == cursorPos) display.drawTriangle(0, y - 11, 0, y - 1, 6, y - 6);
    display.drawUTF8(10, y, MENU_NAME[i]);
  }
}

void enterMode(int m, unsigned long now) {
  mode = m;
  modeMs = now;
  shakeBlockMs = now + 700;
  if (m == MODE_MAZE) mazeStart(now);
  else if (m == MODE_BLOCK) blockStart(now);
  else if (m == MODE_LEVEL) { st = S_PLAY; stateMs = now; }
}

void drawScreen(unsigned long now) {
  display.clearBuffer();
  display.setFont(u8g2_font_b12_t_japanese2);
  if (!mpuOk) {
    display.drawUTF8(0, 13, "センサーが");
    display.drawUTF8(0, 29, "みつからないよ");
    display.drawUTF8(0, 45, "つなぎかたを");
    display.drawUTF8(0, 61, "たしかめてね");
  } else if (mode == MODE_MENU) {
    menuDraw(now);
  } else if (mode == MODE_MAZE) {
    mazeDraw(now);
  } else if (mode == MODE_LEVEL) {
    levelDraw(now);
  } else {
    blockDraw(now);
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

  prefs.begin("tilt", false);
  mazeBest[0] = prefs.getULong("m0", 0);
  mazeBest[1] = prefs.getULong("m1", 0);
  mazeBest[2] = prefs.getULong("m2", 0);
  blockBest = prefs.getInt("bk", 0);
  randomSeed(esp_random() ^ micros());
  lastMs = millis();
  modeMs = lastMs;
}

void loop() {
  unsigned long now = millis();
  float dt = (now - lastMs) / 1000.0f;
  lastMs = now;
  if (dt > 0.05f) dt = 0.05f;

  if (!mpuOk) {                       // センサーが ないとき: ときどき さがす
    drawScreen(now);
    delay(500);
    mpuOk = mpuBegin();
    return;
  }
  sensorUpdate(now);

  if (mode == MODE_MENU) {
    menuUpdate(now);
  } else if (mode == MODE_MAZE) {
    mazeUpdate(now, dt);
  } else if (mode == MODE_LEVEL) {
    if (shakeEdge && now - modeMs >= 1500) enterMode(MODE_MENU, now);
  } else {
    blockUpdate(now, dt);
  }

  drawScreen(now);
  delay(8);
}
