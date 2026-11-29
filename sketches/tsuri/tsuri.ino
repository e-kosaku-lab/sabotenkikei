// さぼてんつり（ESP32 + 0.96インチOLED）
//
// 「さぼてんきけい」の、追加パックの プログラムです。
// 画面に、釣り糸が 2本。魚が およいできて、釣り糸の 前を とおる ときに、その ワイヤーを ちょん！
// 魚が つれて、てんすうが 入ります。30びょうで、いくつ つれるかな？
// 部品は、ESP32 と OLED と、ワイヤー2本だけ。温度・湿度のセンサーも、アンプも、いりません。
//
// このプログラムは Wi-Fi / Bluetooth を一切使いません（WiFi.h などを読み込んでいません）。
//
// 必要なライブラリ: U8g2 （olikraus）
// ボード設定: ツール → ボード → esp32 → 「ESP32 Dev Module」
//
// 配線:
//   ESP32 3V3     → OLED VDD
//   ESP32 GND     → OLED GND
//   ESP32 GPIO21  → OLED SDA
//   ESP32 GPIO22  → OLED SCK
//   ESP32 GPIO14（D14）→ ワイヤー1（左の釣り糸）
//   ESP32 GPIO27（D27）→ ワイヤー2（右の釣り糸）
//   ワイヤーの、もう一方の先（金属の部分）を、さわります。
//
// つかいかた:
//   ① ちょん、とさわると スタート。「よーい…」のあと、30びょうの ゲームです。
//   ② 魚が、釣り糸の 前を とおる ときに、その 糸の ワイヤーを ちょん！
//        ふつうの魚（ふくらんだ形）: 1てん
//        きんいろの魚（まるい線の形。はやい！）: 3てん
//        ながぐつ（ゴミ）: ー1てん。さわらないでね
//   ③ 魚が いない ときに さわっても、ばつは ありません（つりそこない）。
//   ④ 30びょうたつと おしまい。てんすうが 出ます。いちばん いい きろくは、ボードの 中に のこります。
//   ※ 電源を入れる時は、ワイヤーの先に、さわらないでください。

#include <Wire.h>
#include <U8g2lib.h>
#include <Preferences.h>

// =====================================================================
//  かえてみよう！（ここから下を書きかえると、ゲームがかわります）
//  書きかえたら、もう一度「書き込み」ボタン（→）をおしてね。
// =====================================================================

// ---- ① ゲームを かえてみよう ----
const unsigned long GAME_MS = 30000;      // ゲームの 時間（ミリ秒）。30000 = 30びょう
const int HIT_W = 9;                      // 釣り糸から、この はば（ドット）いないに 魚が いると つれる。大きいと かんたん
const int SPEED_MIN = 34;                 // ふつうの魚の、いちばん おそい はやさ（1びょうに すすむ ドット）
const int SPEED_MAX = 54;                 // ふつうの魚の、いちばん はやい はやさ
const int GOLD_PERCENT = 15;              // きんいろの魚が 出る わりあい（%）。はやい！
const int BOOT_PERCENT = 15;              // ながぐつが 出る わりあい（%）
const unsigned long SPAWN_MIN_MS = 450;   // つぎの 魚が 出るまでの、いちばん みじかい 時間（ミリ秒）
const unsigned long SPAWN_MAX_MS = 1000;  // つぎの 魚が 出るまでの、いちばん ながい 時間（ミリ秒）

// ---- ② てんすうを かえてみよう ----
const int POINT_NORMAL = 1;               // ふつうの魚
const int POINT_GOLD = 3;                 // きんいろの魚
const int POINT_BOOT = -1;                // ながぐつ（マイナスに すると へる）
const int SCORE_GREAT = 15;               // これより おおいと さぼてんきくんが「てれてれ」
const int SCORE_GOOD = 8;                 // これより おおいと「にこにこ」。それより すくないと「からから」

// ---- ③ タッチの ぐあいを かえてみよう ----
// 0.3〜0.9 の間で。反応しすぎる時は 小さく、反応しない時は 大きく。
const float TOUCH_RATIO = 0.6;
const int TOUCH_CONFIRM = 3;               // 何回つづけて 同じなら さわったと みなすか
const unsigned long LONG_MS = 1200;        // ながく さわる 長さ（ミリ秒）
const unsigned long ANIME_MS = 500;        // さぼてんきくんの 絵の きりかえの間かく（ミリ秒）。50より小さくしないでね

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

struct TouchPad {
  int pin;
  float base;               // さわっていない時の 値（きじゅん）
  bool down;                // いま さわっているか
  int cnt;                  // ちょうし を みる ための かぞえ
  unsigned long pendMs;     // さわり はじめた とき
  unsigned long downMs;     // さわった ときこく
  bool longFired;
  bool pressedEdge;         // いま さわった
  bool releasedEdge;        // いま はなした
  bool longEdge;            // いま ながく さわった
  unsigned long heldMs;     // はなした とき の、さわっていた 長さ
};

// ESP32 は、さわると 値が 小さくなる
float measureBase(int pin) {
  long sum = 0;
  for (int i = 0; i < 16; i++) {
    sum += touchRead(pin);
    delay(4);
  }
  return sum / 16.0f;
}

void padUpdate(TouchPad &p, unsigned long now) {
  p.pressedEdge = false;
  p.releasedEdge = false;
  p.longEdge = false;
  float v = (float)touchRead(p.pin);
  bool raw = v < p.base * TOUCH_RATIO;
  if (raw == p.down) {
    p.cnt = 0;
    // さわっていない間は、きじゅんを、ゆっくり なおす
    if (!raw && v > p.base * 0.8f) p.base = p.base * 0.98f + v * 0.02f;
  } else {
    if (p.cnt == 0) p.pendMs = now;
    p.cnt++;
    if (p.cnt >= TOUCH_CONFIRM) {  // 3回つづけて 同じ → きまり（ちらつき よけ。かず は TOUCH_CONFIRM）
      p.down = raw;
      p.cnt = 0;
      if (raw) {
        p.pressedEdge = true;
        p.downMs = p.pendMs;
        p.longFired = false;
      } else {
        p.releasedEdge = true;
        p.heldMs = now - p.downMs;
      }
    }
  }
  if (p.down && !p.longFired && now - p.downMs >= LONG_MS) {
    p.longFired = true;
    p.longEdge = true;
  }
}

TouchPad pad1 = {14, 0, false, 0, 0, 0, false, false, false, false, 0};
TouchPad pad2 = {27, 0, false, 0, 0, 0, false, false, false, false, 0};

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

// ---- 画面の きまり ----
const int LINE_X[2] = {32, 96};            // 釣り糸の 場所（よこ）
const int HOOK_Y = 40;                     // はりの 場所（たて）
const int MAX_FISH = 6;

// 魚の しゅるい
const int T_NORMAL = 0;
const int T_GOLD = 1;
const int T_BOOT = 2;

struct Fish {
  bool on;
  bool caught;     // つれて、のぼっている ところ
  float x;
  float y;
  int dir;         // +1: 左から右へ、-1: 右から左へ
  float speed;     // 1びょうに すすむ ドット
  int type;
};
Fish fish[MAX_FISH];

// 状態
const int S_IDLE = 0;    // はじめの画面
const int S_READY = 1;   // よーい…
const int S_PLAY = 2;    // あそんでいる
const int S_RESULT = 3;  // けっか
int state = S_IDLE;

unsigned long stateMs = 0;      // この状態に なった とき
unsigned long lastMs = 0;       // 前の ようすを 見た とき
unsigned long nextSpawnMs = 0;  // つぎの 魚が 出る とき
unsigned long missMs[2] = {0, 0};  // つりそこなった とき
unsigned long faceMs = 0;       // さぼてんきくんの かおが かわった とき
int faceKind = 0;               // 0: ふつう、1: てれてれ、2: いたい
unsigned long msgMs = 0;        // 「+1」などを 出した とき
int msgLine = 0;
int msgPoint = 0;
int score = 0;
int bestScore = 0;
bool newBest = false;
bool needDraw = true;

void drawMarkFrame(const char *const a[], const char *const b[], int x, int y, int scale, unsigned long now) {
  int frame = (now / ANIME_MS) % 2;
  drawMarkS(frame ? b : a, x, y, scale);
}

// 魚を かく（cx, cy は 魚の まんなか）
void drawFish(int cx, int cy, int dir, int type) {
  if (type == T_BOOT) {
    // ながぐつ
    display.drawBox(cx - 3, cy - 7, 6, 10);
    int fx = (dir > 0) ? cx - 3 : cx - 8;
    display.drawBox(fx, cy + 1, 11, 4);
    display.drawHLine(cx - 3, cy - 7, 6);
    return;
  }
  int tx = cx - dir * ((type == T_GOLD) ? 7 : 6);   // しっぽの つけね
  int tl = (type == T_GOLD) ? 6 : 5;                // しっぽの ながさ
  display.drawTriangle(tx, cy, tx - dir * tl, cy - 4, tx - dir * tl, cy + 4);
  if (type == T_GOLD) {
    display.drawEllipse(cx, cy, 7, 5, U8G2_DRAW_ALL);        // まるい線（なかは あいている）
    display.drawFilledEllipse(cx, cy, 3, 2, U8G2_DRAW_ALL);
    display.drawPixel(cx, cy - 8);                           // きらきら
    display.drawPixel(cx - 1, cy - 9);
    display.drawPixel(cx + 1, cy - 9);
  } else {
    display.drawFilledEllipse(cx, cy, 6, 4, U8G2_DRAW_ALL);  // ふくらんだ形
    display.setDrawColor(0);
    display.drawPixel(cx + dir * 3, cy - 1);                 // 目
    display.setDrawColor(1);
  }
}

void spawnFish(unsigned long now, float level) {
  for (int i = 0; i < MAX_FISH; i++) {
    if (fish[i].on) continue;
    Fish &f = fish[i];
    f.on = true;
    f.caught = false;
    f.dir = (random(0, 2) == 0) ? 1 : -1;
    f.x = (f.dir > 0) ? -10 : 138;
    f.y = HOOK_Y + 2 + random(0, 3);
    int r = random(0, 100);
    if (r < BOOT_PERCENT) {
      f.type = T_BOOT;
      f.speed = (SPEED_MIN + SPEED_MAX) / 2.0f;
    } else if (r < BOOT_PERCENT + GOLD_PERCENT) {
      f.type = T_GOLD;
      f.speed = SPEED_MAX * 1.8f;
    } else {
      f.type = T_NORMAL;
      f.speed = SPEED_MIN + random(0, SPEED_MAX - SPEED_MIN + 1);
    }
    f.speed *= level;
    break;
  }
  nextSpawnMs = now + SPAWN_MIN_MS + random(0, (long)(SPAWN_MAX_MS - SPAWN_MIN_MS + 1));
}

void clearFish() {
  for (int i = 0; i < MAX_FISH; i++) fish[i].on = false;
}

// 糸 line（0 か 1）を さわった とき
void touchLine(int line, unsigned long now) {
  int bestI = -1;
  int bestD = 9999;
  for (int i = 0; i < MAX_FISH; i++) {
    if (!fish[i].on || fish[i].caught) continue;
    int d = (int)fabsf(fish[i].x - LINE_X[line]);
    if (d <= HIT_W && d < bestD) {
      bestD = d;
      bestI = i;
    }
  }
  if (bestI < 0) {
    missMs[line] = now;   // つりそこない（ばつは なし）
    return;
  }
  Fish &f = fish[bestI];
  f.caught = true;
  f.x = LINE_X[line];
  int pt = (f.type == T_GOLD) ? POINT_GOLD : (f.type == T_BOOT ? POINT_BOOT : POINT_NORMAL);
  score += pt;
  if (score < 0) score = 0;
  msgMs = now;
  msgLine = line;
  msgPoint = pt;
  faceMs = now;
  faceKind = (pt < 0) ? 2 : (pt >= POINT_GOLD ? 1 : 0);
}

void startGame(unsigned long now) {
  state = S_READY;
  stateMs = now;
  score = 0;
  newBest = false;
  faceKind = 0;
  clearFish();
  needDraw = true;
}

void drawLines(unsigned long now) {
  for (int l = 0; l < 2; l++) {
    int x = LINE_X[l];
    display.drawVLine(x, 0, HOOK_Y + 2);
    display.drawPixel(x - 1, HOOK_Y + 3);
    display.drawPixel(x - 2, HOOK_Y + 2);
    if (now - missMs[l] < 200) {       // つりそこない: みずの わっか
      display.drawHLine(x - 6, HOOK_Y + 8, 12);
      display.drawHLine(x - 4, HOOK_Y + 10, 8);
    }
  }
}

void drawHud(unsigned long now) {
  char line[24];
  display.setFont(u8g2_font_b12_t_japanese2);
  long remain = (long)GAME_MS - (long)(now - stateMs);
  if (remain < 0) remain = 0;
  snprintf(line, sizeof(line), "のこり%ld", (remain + 999) / 1000);
  display.drawUTF8(0, 62, line);
  snprintf(line, sizeof(line), "%dてん", score);
  int w = display.getUTF8Width(line);
  display.drawUTF8(128 - w, 62, line);
}

void drawScreen(unsigned long now) {
  char line[40];
  display.clearBuffer();
  display.setFont(u8g2_font_b12_t_japanese2);

  if (state == S_IDLE) {
    drawMarkFrame(MARK_KAITEKI, MARK_KAITEKI2, 96, 4, MARK_SCALE, now);
    display.drawUTF8(0, 13, "さぼてんつり");
    display.drawUTF8(0, 29, "ちょんと");
    display.drawUTF8(0, 45, "スタート!");
    snprintf(line, sizeof(line), "ベスト %dてん", bestScore);
    display.drawUTF8(0, 62, line);
  } else if (state == S_READY) {
    drawLines(now);
    drawMarkS(MARK_KAITEKI, 48, 0, MARK_SCALE);
    display.drawUTF8(40, 62, "よーい…");
  } else if (state == S_PLAY) {
    drawLines(now);
    // さぼてんきくん（まんなか）
    const char *const *m = MARK_KAITEKI;
    const char *const *m2 = MARK_KAITEKI2;
    if (now - faceMs < 600) {
      if (faceKind == 1) { m = MARK_TERE; m2 = MARK_TERE2; }
      else if (faceKind == 2) { m = MARK_ITAI; m2 = MARK_ITAI2; }
    }
    drawMarkFrame(m, m2, 48, 0, MARK_SCALE, now);
    // 魚
    for (int i = 0; i < MAX_FISH; i++) {
      if (!fish[i].on) continue;
      drawFish((int)fish[i].x, (int)fish[i].y, fish[i].dir, fish[i].type);
    }
    // 「+1」など
    if (now - msgMs < 500 && msgMs > 0) {
      snprintf(line, sizeof(line), "%+d", msgPoint);
      display.drawStr(LINE_X[msgLine] + 4, 14, line);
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
    display.drawUTF8(0, 62, "ちょんと もういちど");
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

  display.clearBuffer();
  display.drawUTF8(0, 30, "さぼてんつり");
  drawMarkS(MARK_KAITEKI, 96, 4, MARK_SCALE);
  display.drawUTF8(0, 62, "さわらないでね");
  display.sendBuffer();

  pad1.base = measureBase(pad1.pin);
  pad2.base = measureBase(pad2.pin);
  Serial.printf("タッチの きじゅん 1=%.0f 2=%.0f\n", pad1.base, pad2.base);

  prefs.begin("tsuri", false);
  bestScore = prefs.getInt("best", 0);
  randomSeed(esp_random() ^ micros());
  lastMs = millis();
}

void loop() {
  unsigned long now = millis();
  float dt = (now - lastMs) / 1000.0f;
  lastMs = now;
  padUpdate(pad1, now);
  padUpdate(pad2, now);
  bool p1 = pad1.pressedEdge;
  bool p2 = pad2.pressedEdge;

  if (state == S_IDLE) {
    if (p1 || p2) startGame(now);
  } else if (state == S_READY) {
    if (now - stateMs >= 1000) {
      state = S_PLAY;
      stateMs = now;
      nextSpawnMs = now + 400;
      msgMs = 0;
    }
  } else if (state == S_PLAY) {
    float level = 1.0f + 0.5f * (float)(now - stateMs) / (float)GAME_MS;   // だんだん はやく
    if (now >= nextSpawnMs) spawnFish(now, level);
    for (int i = 0; i < MAX_FISH; i++) {
      Fish &f = fish[i];
      if (!f.on) continue;
      if (f.caught) {
        f.y -= 140.0f * dt;               // 糸と いっしょに のぼる
        if (f.y < -12) f.on = false;
      } else {
        f.x += f.dir * f.speed * dt;
        if (f.x < -14 || f.x > 142) f.on = false;
      }
    }
    if (p1) touchLine(0, now);
    if (p2) touchLine(1, now);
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
    if ((p1 || p2) && now - stateMs >= 1000) startGame(now);   // すぐ もういちど
    if (pad1.longEdge) { state = S_IDLE; }                      // ながく さわると はじめの画面へ
  }

  drawScreen(now);
  delay(8);
}
