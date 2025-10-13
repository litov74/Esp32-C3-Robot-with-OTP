/* Mini Robot — ESP32-C3
   - OLED SSD1306
   - MPU6050 (MPU6050_tockn)
   - TOTP (built-in SHA1/HMAC/TOTP, RFC 6238 compatible)
   Replace SECRET_BASE32, WIFI_SSID, WIFI_PASS before use.
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <MPU6050_tockn.h>
#include <WiFi.h>
#include <time.h>

// ----------------- CONFIG -----------------
const char* WIFI_SSID = "SSID";
const char* WIFI_PASS = "PASS";
const char* SECRET_BASE32 = "SECRET_KEY"; // replace with your Base32 secret

// I2C pins for ESP32-C3 (change if your board uses others)
const int I2C_SDA = 7;
const int I2C_SCL = 8;

// OLED
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// MPU
MPU6050 mpu(Wire);
float threshold = 1.5;

int eyeX = 64;
int eyeY = 24;
int eyeOffsetX = 0;
bool isShaking = false;
unsigned long lastMovementTime = 0;
unsigned long sleepStartTime = 0;
bool isSleeping = false;

uint8_t key[64];
uint8_t key_len = 0;
unsigned long lastOtpUpdate = 0;
uint32_t currentOtp = 0;

typedef struct {
  uint32_t state[5];
  uint64_t count;
  uint8_t buffer[64];
} SHA1_CTX;

#define ROL32(a,b) (((a) << (b)) | ((a) >> (32-(b))))

void SHA1Transform(uint32_t state[5], const uint8_t buffer[64]) {
  uint32_t a,b,c,d,e,t,W[80];
  for (int i=0;i<16;i++) {
    W[i]  = (uint32_t)buffer[i*4+0]<<24;
    W[i] |= (uint32_t)buffer[i*4+1]<<16;
    W[i] |= (uint32_t)buffer[i*4+2]<<8;
    W[i] |= (uint32_t)buffer[i*4+3];
  }
  for (int i=16;i<80;i++) W[i] = ROL32(W[i-3]^W[i-8]^W[i-14]^W[i-16],1);

  a=state[0]; b=state[1]; c=state[2]; d=state[3]; e=state[4];
  for (int i=0;i<80;i++) {
    if (i<20)      t = ((b&c)|((~b)&d)) + 0x5A827999;
    else if (i<40) t = (b^c^d) + 0x6ED9EBA1;
    else if (i<60) t = ((b&c)|(b&d)|(c&d)) + 0x8F1BBCDC;
    else           t = (b^c^d) + 0xCA62C1D6;
    t += ROL32(a,5)+e+W[i];
    e=d; d=c; c=ROL32(b,30); b=a; a=t;
  }

  state[0]+=a; state[1]+=b; state[2]+=c; state[3]+=d; state[4]+=e;
}

void SHA1Init(SHA1_CTX *ctx){
  ctx->state[0]=0x67452301;
  ctx->state[1]=0xEFCDAB89;
  ctx->state[2]=0x98BADCFE;
  ctx->state[3]=0x10325476;
  ctx->state[4]=0xC3D2E1F0;
  ctx->count=0;
}

void SHA1Update(SHA1_CTX *ctx, const uint8_t *data, size_t len){
  size_t i, j;
  j = (ctx->count >> 3) & 63;
  ctx->count += ((uint64_t)len) << 3;
  for (i = 0; i < len; i++) {
    ctx->buffer[j++] = data[i];
    if (j == 64) {
      SHA1Transform(ctx->state, ctx->buffer);
      j = 0;
    }
  }
}

void SHA1Final(uint8_t digest[20], SHA1_CTX *ctx){
  uint8_t finalcount[8];
  for (int i=0;i<8;i++)
    finalcount[i]=(uint8_t)((ctx->count>>((7-i)*8))&255);

  SHA1Update(ctx,(uint8_t*)"\200",1);
  while ((ctx->count & 504) != 448) SHA1Update(ctx,(uint8_t*)"\0",1);
  SHA1Update(ctx, finalcount, 8);
  for (int i=0;i<20;i++)
    digest[i]=(uint8_t)((ctx->state[i>>2] >> ((3-(i&3))*8)) & 255);
}

void hmac_sha1(const uint8_t *key_in, size_t key_len_in,
               const uint8_t *msg, size_t msg_len,
               uint8_t *digest) {
  uint8_t k0[64], ipad[64], opad[64];
  memset(k0,0,64);
  if (key_len_in>64){
    SHA1_CTX t; SHA1Init(&t);
    SHA1Update(&t,key_in,key_len_in);
    SHA1Final(k0,&t);
  } else memcpy(k0,key_in,key_len_in);
  for (int i=0;i<64;i++){ ipad[i]=k0[i]^0x36; opad[i]=k0[i]^0x5c; }

  SHA1_CTX c; uint8_t inner[20];
  SHA1Init(&c);
  SHA1Update(&c,ipad,64);
  SHA1Update(&c,msg,msg_len);
  SHA1Final(inner,&c);

  SHA1Init(&c);
  SHA1Update(&c,opad,64);
  SHA1Update(&c,inner,20);
  SHA1Final(digest,&c);
}

uint8_t base32_decode(const char *input, uint8_t *output){
  const char *alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
  int buffer=0, bitsLeft=0, count=0;
  for(; *input; ++input){
    char c = *input;
    if (c=='=' || c=='\0') break;
    c = toupper(c);
    const char *p = strchr(alphabet, c);
    if (!p) continue;
    buffer = (buffer<<5) | (p - alphabet);
    bitsLeft += 5;
    if (bitsLeft >= 8) {
      output[count++] = (buffer >> (bitsLeft - 8)) & 0xFF;
      bitsLeft -= 8;
    }
  }
  return count;
}

uint32_t get_totp(uint8_t *key_buf, uint8_t key_len_buf, uint64_t unix_time){
  uint64_t timestep = unix_time / 30;
  uint8_t msg[8];
  for (int i=7; i>=0; --i) { msg[i] = timestep & 0xFF; timestep >>= 8; }

  uint8_t hash[20];
  hmac_sha1(key_buf, key_len_buf, msg, 8, hash);

  int offset = hash[19] & 0x0F;
  uint32_t binary = ((hash[offset] & 0x7F) << 24) |
                    ((hash[offset+1] & 0xFF) << 16) |
                    ((hash[offset+2] & 0xFF) << 8) |
                    (hash[offset+3] & 0xFF);
  return binary % 1000000;
}

enum Emotion { NEUTRAL, HAPPY, ANGRY, SAD, SCARED };
Emotion currentEmotion = NEUTRAL;

void showEyes(int offsetX = 0, int blinkHeight = 10);
void animateEyes();
void showEmotion(Emotion e);
void startSleeping();
void continueSleeping();
void showOTP(uint64_t now);

void setup(){
  Serial.begin(115200);
  delay(200);

  Wire.begin(I2C_SDA, I2C_SCL);
  Serial.printf("I2C SDA=%d SCL=%d\n", I2C_SDA, I2C_SCL);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("SSD1306 allocation failed");
    while (true) delay(1000);
  }
  display.clearDisplay(); display.display();

  mpu.begin();
  mpu.calcGyroOffsets(true);

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting WiFi");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
    Serial.print(".");
    delay(500);
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected, syncing time...");
    configTime(0,0,"pool.ntp.org","time.nist.gov");
    delay(800);
  } else {
    Serial.println("\nWiFi not connected (timeout). Time may be wrong until you provide NTP.");
  }

  key_len = base32_decode(SECRET_BASE32, key);
  Serial.printf("Secret decoded, %d bytes\n", key_len);

  lastMovementTime = millis();
}

void loop(){
  mpu.update();

  if (abs(mpu.getAccX()) > threshold || abs(mpu.getAccY()) > threshold || abs(mpu.getAccZ()) > threshold) {
    isShaking = true;
    lastMovementTime = millis();
    isSleeping = false;
    currentEmotion = SCARED;
    showEmotion(SCARED);
    delay(500);
    isShaking = false;
    currentEmotion = NEUTRAL;
  }

  float ax = mpu.getAccX();
  float ay = mpu.getAccY();
  float angX = mpu.getAngleX();
  float angY = mpu.getAngleY();
  if (angX > 20) currentEmotion = HAPPY;
  else if (angX < -20) currentEmotion = SAD;
  else if (angY > 20) currentEmotion = ANGRY;
  else currentEmotion = NEUTRAL;

  if (millis() - lastMovementTime > 10000 && !isSleeping) {
    isSleeping = true;
    sleepStartTime = millis();
    startSleeping();
  }

  if (isSleeping) {
    continueSleeping();
    delay(200);
    return;
  }

  animateEyes();
  uint64_t now = (uint64_t)time(nullptr);
  if (now < 1000000000) {
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE, SSD1306_BLACK);
    display.setCursor(0, 48);
    display.print("Time not synced");
    static int spinner = 0;
    const char s[] = "|/-\\";
    display.setCursor(110, 48);
    display.print(s[spinner++ % 4]);
    display.fillRect(0, 62, SCREEN_WIDTH, 2, SSD1306_BLACK);
    display.display();
  } else {
    showOTP(now);
  }

  delay(100);
}

void showEyes(int offsetX, int blinkHeight) {
  display.fillRect(0, 0, SCREEN_WIDTH, 44, SSD1306_BLACK);

  display.fillCircle(eyeX - 20 + offsetX, eyeY, blinkHeight, SSD1306_WHITE);
  display.fillCircle(eyeX - 20 + offsetX, eyeY, blinkHeight / 2, SSD1306_BLACK);

  display.fillCircle(eyeX + 20 + offsetX, eyeY, blinkHeight, SSD1306_WHITE);
  display.fillCircle(eyeX + 20 + offsetX, eyeY, blinkHeight / 2, SSD1306_BLACK);

  switch (currentEmotion) {
    case HAPPY:
      display.drawLine(44, eyeY + 10, 64, eyeY + 14, SSD1306_WHITE);
      display.drawLine(64, eyeY + 14, 84, eyeY + 10, SSD1306_WHITE);
      break;
    case ANGRY:
      display.drawLine(eyeX - 30, eyeY - 12, eyeX - 8, eyeY - 6, SSD1306_WHITE);
      display.drawLine(eyeX + 8, eyeY - 6, eyeX + 30, eyeY - 12, SSD1306_WHITE);
      break;
    case SAD:
      display.drawLine(44, eyeY + 8, 64, eyeY + 10, SSD1306_WHITE);
      display.drawLine(64, eyeY + 10, 84, eyeY + 8, SSD1306_WHITE);
      break;
    default:
      break;
  }

  display.display();
}


void animateEyes() {
  static int direction = 1;
  static int maxOffset = 6;
  static int blinkTimer = 0;

  eyeOffsetX += direction;
  if (eyeOffsetX >= maxOffset || eyeOffsetX <= -maxOffset) direction *= -1;

  blinkTimer++;
  int blinkHeight = (blinkTimer % 50 < 3) ? 2 : 10;
  showEyes(eyeOffsetX, blinkHeight);
}

void showEmotion(Emotion e) {
  switch (e) {
    case SCARED:
      for (int r = 6; r <= 14; r += 2) {
        display.fillRect(0,0,SCREEN_WIDTH,44,SSD1306_BLACK);
        display.drawCircle(eyeX - 20, eyeY, r, SSD1306_WHITE);
        display.drawCircle(eyeX + 20, eyeY, r, SSD1306_WHITE);
        display.drawLine(eyeX - 10, eyeY + r/1.5, eyeX + 10, eyeY + r/1.2, SSD1306_WHITE);
        display.display();
        delay(30);
      }
      break;
    default:
      currentEmotion = e;
      showEyes(eyeOffsetX, 10);
      break;
  }
}

void startSleeping() {
  for (int i = eyeY; i <= SCREEN_HEIGHT/2 + 6; i += 2) {
    display.fillRect(0, 0, SCREEN_WIDTH, 44, SSD1306_BLACK);
    display.fillRect(eyeX - 30, i - 5, 20, SCREEN_HEIGHT/2 - i + eyeY + 5, SSD1306_WHITE);
    display.fillRect(eyeX + 10, i - 5, 20, SCREEN_HEIGHT/2 - i + eyeY + 5, SSD1306_WHITE);
    display.display();
    delay(30);
  }
}

void continueSleeping() {
  display.fillRect(0,0,SCREEN_WIDTH,44,SSD1306_BLACK);
  display.fillRect(eyeX - 30, SCREEN_HEIGHT/2 - 10, 20, 5, SSD1306_WHITE);
  display.fillRect(eyeX + 10, SCREEN_HEIGHT/2 - 10, 20, 5, SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE, SSD1306_BLACK);
  display.setCursor(eyeX, 10);
  display.println(F("Zzz"));
  display.display();
}

void showOTP(uint64_t now) {
  if ((now / 30) != (lastOtpUpdate / 30)) {
    currentOtp = get_totp(key, key_len, now);
    lastOtpUpdate = now;
  }

  int secondsLeft = 30 - (now % 30);
  int barWidth = map(secondsLeft, 0, 30, 0, SCREEN_WIDTH);

  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE, SSD1306_BLACK);
  display.setCursor(18, 44);
  display.printf("%06lu", currentOtp);

  display.fillRect(0, 62, SCREEN_WIDTH, 2, SSD1306_BLACK);
  if (barWidth > 0) display.fillRect(0, 62, barWidth, 2, SSD1306_WHITE);

  display.display();
}
