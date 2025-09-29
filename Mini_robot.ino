#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <MPU6050_tockn.h>
#include <WiFi.h>
#include <time.h>

typedef struct
{
  uint32_t state[5];
  uint64_t count;
  uint8_t buffer[64];
} SHA1_CTX;

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

MPU6050 mpu(Wire);
float threshold = 1.5;

int eyeX = 64;
int eyeY = 32;
int eyeOffsetX = 0;
bool isShaking = false;
unsigned long lastMovementTime = 0;
unsigned long sleepStartTime = 0;
bool isSleeping = false;

const char *secret = "SECRET_KEY";
uint8_t key[20];
uint8_t key_len;
unsigned long lastOtpUpdate = 0;
uint32_t currentOtp = 0;

uint8_t base32_decode(const char *input, uint8_t *output) {
  const char *alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
  int buffer = 0, bitsLeft = 0, count = 0;
  for (; *input; ++input) {
    const char *p = strchr(alphabet, *input);
    if (!p)
      continue;
    buffer <<= 5;
    buffer |= (p - alphabet);
    bitsLeft += 5;
    if (bitsLeft >= 8) {
      output[count++] = (buffer >> (bitsLeft - 8)) & 0xFF;
      bitsLeft -= 8;
    }
  }
  return count;
}

void SHA1_Transform(uint32_t state[5], const uint8_t buffer[64]);

void SHA1_Init(SHA1_CTX *context) {
  context->state[0] = 0x67452301;
  context->state[1] = 0xEFCDAB89;
  context->state[2] = 0x98BADCFE;
  context->state[3] = 0x10325476;
  context->state[4] = 0xC3D2E1F0;
  context->count = 0;
}

void SHA1_Update(SHA1_CTX *context, const uint8_t *data, size_t len) {
  size_t i = (context->count >> 3) % 64;
  context->count += ((uint64_t)len) << 3;
  size_t fill = 64 - i;
  size_t j = 0;

  if (len >= fill) {
    memcpy(&context->buffer[i], data, fill);
    SHA1_Transform(context->state, context->buffer);
    for (j = fill; j + 63 < len; j += 64)
      SHA1_Transform(context->state, &data[j]);
    i = 0;
  }
  memcpy(&context->buffer[i], &data[j], len - j);
}

void SHA1_Final(uint8_t digest[20], SHA1_CTX *context) {
  uint8_t finalcount[8];
  for (int i = 0; i < 8; i++)
    finalcount[i] = (context->count >> ((7 - i) * 8)) & 0xFF;

  uint8_t c = 0x80;
  SHA1_Update(context, &c, 1);
  uint8_t zero = 0x00;
  while ((context->count >> 3) % 64 != 56)
    SHA1_Update(context, &zero, 1);
  SHA1_Update(context, finalcount, 8);

  for (int i = 0; i < 20; i++)
    digest[i] = (context->state[i >> 2] >> ((3 - (i & 3)) * 8)) & 0xFF;
}

#define ROL(value, bits) (((value) << (bits)) | ((value) >> (32 - (bits))))
#define BLK0(i) (block->l[i] = (ROL(block->l[i], 24) & 0xFF00FF00) | (ROL(block->l[i], 8) & 0x00FF00FF))
#define BLK(i) (block->l[i & 15] = ROL(block->l[(i + 13) & 15] ^ block->l[(i + 8) & 15] ^ block->l[(i + 2) & 15] ^ block->l[i & 15], 1))

#define R0(v, w, x, y, z, i) \
  z += ((w & (x ^ y)) ^ y) + BLK0(i) + 0x5A827999 + ROL(v, 5); \
  w = ROL(w, 30);
#define R1(v, w, x, y, z, i) \
  z += ((w & (x ^ y)) ^ y) + BLK(i) + 0x5A827999 + ROL(v, 5); \
  w = ROL(w, 30);
#define R2(v, w, x, y, z, i) \
  z += (w ^ x ^ y) + BLK(i) + 0x6ED9EBA1 + ROL(v, 5); \
  w = ROL(w, 30);
#define R3(v, w, x, y, z, i) \
  z += (((w | x) & y) | (w & x)) + BLK(i) + 0x8F1BBCDC + ROL(v, 5); \
  w = ROL(w, 30);
#define R4(v, w, x, y, z, i) \
  z += (w ^ x ^ y) + BLK(i) + 0xCA62C1D6 + ROL(v, 5); \
  w = ROL(w, 30);

void SHA1_Transform(uint32_t state[5], const uint8_t buffer[64]) {
  uint32_t a, b, c, d, e;
  typedef union {
    uint8_t c[64];
    uint32_t l[16];
  } CHAR64LONG16;
  CHAR64LONG16 block[1];
  memcpy(block, buffer, 64);

  a = state[0];
  b = state[1];
  c = state[2];
  d = state[3];
  e = state[4];

  R0(a, b, c, d, e, 0);
  R0(e, a, b, c, d, 1);
  R0(d, e, a, b, c, 2);
  R0(c, d, e, a, b, 3);
  R0(b, c, d, e, a, 4);
  R0(a, b, c, d, e, 5);
  R0(e, a, b, c, d, 6);
  R0(d, e, a, b, c, 7);
  R0(c, d, e, a, b, 8);
  R0(b, c, d, e, a, 9);
  R1(a, b, c, d, e, 10);
  R1(e, a, b, c, d, 11);
  R1(d, e, a, b, c, 12);
  R1(c, d, e, a, b, 13);
  R1(b, c, d, e, a, 14);
  R1(a, b, c, d, e, 15);
  R1(e, a, b, c, d, 16);
  R1(d, e, a, b, c, 17);
  R1(c, d, e, a, b, 18);
  R1(b, c, d, e, a, 19);
  R2(a, b, c, d, e, 20);
  R2(e, a, b, c, d, 21);
  R2(d, e, a, b, c, 22);
  R2(c, d, e, a, b, 23);
  R2(b, c, d, e, a, 24);
  R2(a, b, c, d, e, 25);
  R2(e, a, b, c, d, 26);
  R2(d, e, a, b, c, 27);
  R2(c, d, e, a, b, 28);
  R2(b, c, d, e, a, 29);
  R2(a, b, c, d, e, 30);
  R2(e, a, b, c, d, 31);
  R2(d, e, a, b, c, 32);
  R2(c, d, e, a, b, 33);
  R2(b, c, d, e, a, 34);
  R2(a, b, c, d, e, 35);
  R2(e, a, b, c, d, 36);
  R2(d, e, a, b, c, 37);
  R2(c, d, e, a, b, 38);
  R2(b, c, d, e, a, 39);
  R3(a, b, c, d, e, 40);
  R3(e, a, b, c, d, 41);
  R3(d, e, a, b, c, 42);
  R3(c, d, e, a, b, 43);
  R3(b, c, d, e, a, 44);
  R3(a, b, c, d, e, 45);
  R3(e, a, b, c, d, 46);
  R3(d, e, a, b, c, 47);
  R3(c, d, e, a, b, 48);
  R3(b, c, d, e, a, 49);
  R3(a, b, c, d, e, 50);
  R3(e, a, b, c, d, 51);
  R3(d, e, a, b, c, 52);
  R3(c, d, e, a, b, 53);
  R3(b, c, d, e, a, 54);
  R3(a, b, c, d, e, 55);
  R3(e, a, b, c, d, 56);
  R3(d, e, a, b, c, 57);
  R3(c, d, e, a, b, 58);
  R3(b, c, d, e, a, 59);
  R4(a, b, c, d, e, 60);
  R4(e, a, b, c, d, 61);
  R4(d, e, a, b, c, 62);
  R4(c, d, e, a, b, 63);
  R4(b, c, d, e, a, 64);
  R4(a, b, c, d, e, 65);
  R4(e, a, b, c, d, 66);
  R4(d, e, a, b, c, 67);
  R4(c, d, e, a, b, 68);
  R4(b, c, d, e, a, 69);
  R4(a, b, c, d, e, 70);
  R4(e, a, b, c, d, 71);
  R4(d, e, a, b, c, 72);
  R4(c, d, e, a, b, 73);
  R4(b, c, d, e, a, 74);
  R4(a, b, c, d, e, 75);
  R4(e, a, b, c, d, 76);
  R4(d, e, a, b, c, 77);
  R4(c, d, e, a, b, 78);
  R4(b, c, d, e, a, 79);

  state[0] += a;
  state[1] += b;
  state[2] += c;
  state[3] += d;
  state[4] += e;
}

void hmac_sha1(const uint8_t *key, size_t key_len, const uint8_t *data, size_t data_len, uint8_t out[20]) {
  uint8_t i_key_pad[64];
  uint8_t o_key_pad[64];
  uint8_t key_block[64] = { 0 };
  if (key_len > 64) {
    SHA1_CTX tctx;
    SHA1_Init(&tctx);
    SHA1_Update(&tctx, key, key_len);
    SHA1_Final(key_block, &tctx);
    key_len = 20;
  }
  memcpy(key_block, key, key_len);

  for (int i = 0; i < 64; i++) {
    i_key_pad[i] = key_block[i] ^ 0x36;
    o_key_pad[i] = key_block[i] ^ 0x5c;
  }

  SHA1_CTX ctx;
  uint8_t inner_hash[20];
  SHA1_Init(&ctx);
  SHA1_Update(&ctx, i_key_pad, 64);
  SHA1_Update(&ctx, data, data_len);
  SHA1_Final(inner_hash, &ctx);

  SHA1_Init(&ctx);
  SHA1_Update(&ctx, o_key_pad, 64);
  SHA1_Update(&ctx, inner_hash, 20);
  SHA1_Final(out, &ctx);
}

uint32_t get_totp(uint8_t *key, uint8_t key_len) {
  uint64_t timestep = time(nullptr) / 30;
  uint8_t msg[8];
  for (int i = 7; i >= 0; i--) {
    msg[i] = timestep & 0xFF;
    timestep >>= 8;
  }

  uint8_t hash[20];
  hmac_sha1(key, key_len, msg, 8, hash);

  int offset = hash[19] & 0x0F;
  uint32_t binary = ((hash[offset] & 0x7f) << 24) | ((hash[offset + 1] & 0xff) << 16) | ((hash[offset + 2] & 0xff) << 8) | (hash[offset + 3] & 0xff);
  return binary % 1000000;
}

void setup() {
  Serial.begin(115200);
  Wire.begin(7, 8);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("Ошибка OLED"));
    while (true)
      ;
  }

  display.clearDisplay();
  display.display();

  mpu.begin();
  mpu.calcGyroOffsets(true);

  WiFi.begin("SSID", "PASS");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
    Serial.print(".");
    delay(500);
  }
  configTime(0, 0, "pool.ntp.org");

  key_len = base32_decode(secret, key);
}

void loop() {
  mpu.update();
  if (abs(mpu.getAccX()) > threshold || abs(mpu.getAccY()) > threshold || abs(mpu.getAccZ()) > threshold) {
    isShaking = true;
    lastMovementTime = millis();
    isSleeping = false;
    showEmotion();
    delay(500);
    isShaking = false;
  }

  if (millis() - lastMovementTime > 10000 && !isSleeping) {
    isSleeping = true;
    sleepStartTime = millis();
    startSleeping();
  }

  if (isSleeping) {
    continueSleeping();
    return;
  }

  if (!isShaking) {
    animateEyes();
    showOTP();
    delay(100);
  }
}

void showEyes(int offsetX = 0, int blinkHeight = 10) {
  display.clearDisplay();

  display.fillCircle(eyeX - 20 + offsetX, eyeY, blinkHeight, SSD1306_WHITE);
  display.fillCircle(eyeX - 20 + offsetX, eyeY, blinkHeight / 2, SSD1306_BLACK);

  display.fillCircle(eyeX + 20 + offsetX, eyeY, blinkHeight, SSD1306_WHITE);
  display.fillCircle(eyeX + 20 + offsetX, eyeY, blinkHeight / 2, SSD1306_BLACK);

  display.display();
}

void animateEyes() {
  static int direction = 1;
  static int maxOffset = 5;
  static int blinkTimer = 0;

  eyeOffsetX += direction;
  if (eyeOffsetX >= maxOffset || eyeOffsetX <= -maxOffset)
    direction *= -1;

  blinkTimer++;
  int blinkHeight = (blinkTimer % 50 < 3) ? 2 : 10;
  showEyes(eyeOffsetX, blinkHeight);
}

void showEmotion() {
  for (int r = 5; r <= 10; r++) {
    display.clearDisplay();
    display.drawCircle(eyeX - 20, eyeY, r, SSD1306_WHITE);
    display.drawCircle(eyeX + 20, eyeY, r, SSD1306_WHITE);
    display.drawLine(eyeX - 10, eyeY + 20, eyeX + 10, eyeY + 25, SSD1306_WHITE);
    display.display();
    delay(30);
  }
}

void startSleeping() {
  for (int i = eyeY; i < SCREEN_HEIGHT / 2 + 10; i++) {
    display.clearDisplay();
    display.fillRect(eyeX - 30, i - 5, 20, SCREEN_HEIGHT / 2 - i + eyeY + 5, SSD1306_WHITE);
    display.fillRect(eyeX + 10, i - 5, 20, SCREEN_HEIGHT / 2 - i + eyeY + 5, SSD1306_WHITE);
    display.display();
    delay(50);
  }
}

void continueSleeping() {
  display.clearDisplay();
  display.fillRect(eyeX - 30, SCREEN_HEIGHT / 2 - 10, 20, 5, SSD1306_WHITE);
  display.fillRect(eyeX + 10, SCREEN_HEIGHT / 2 - 10, 20, 5, SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(eyeX, 10);
  display.println(F("Zzz"));
  display.display();
  delay(300);
}

void showOTP() {
  time_t now = time(nullptr);
  if (now / 30 != lastOtpUpdate / 30) {
    currentOtp = get_totp(key, key_len);
    lastOtpUpdate = now;
  }

  int secondsLeft = 30 - (now % 30);
  int barWidth = map(secondsLeft, 0, 30, 0, SCREEN_WIDTH);

  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE, SSD1306_BLACK);
  display.setCursor(30, 48);
  display.printf("%06lu", currentOtp);

  display.fillRect(0, 62, SCREEN_WIDTH, 2, SSD1306_BLACK);
  display.fillRect(0, 62, barWidth, 2, SSD1306_WHITE);

  display.display();
}
