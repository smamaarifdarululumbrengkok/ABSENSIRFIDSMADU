#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <SPI.h>
#include <MFRC522.h>
#include <HTTPSRedirect.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFiUdp.h>
#include <NTPClient.h>
#include <map>

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ====== KONFIG GOOGLE SCRIPT & WIFI ======
const char *my_GScriptId = "AKfycbz0-MFqmk0XHo6DWiopndSpcf_AWYjpXQCEeLsljkX_rZYUyt0RcEdhuCrT7My1zev9";
const char* my_ssid     = "BOB7";
const char* my_password = "00000000";

String payload_base = "{\"command\":\"log_attendance\",\"sheet_name\":\"Sheet1\",\"values\":";
String payload = "";

const char* my_host = "script.google.com";
const int httpsPort = 443;
String url = String("/macros/s/") + my_GScriptId + "/exec";
HTTPSRedirect* client = nullptr;

// ====== RFID & LCD ======
#define RST_PIN D0
#define SS_PIN  D4
#define BUZZER  D8   // aktif LOW, langsung ke VU (5V)

MFRC522 mfrc522(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;
MFRC522::StatusCode status;
byte bufferLen = 18;
byte readBlockData[18];
int blocks[] = {4, 5, 6};
#define total_blocks (sizeof(blocks)/sizeof(blocks[0]))

// ====== WAKTU (NTP) ======
const long gmtOffset_sec = 7 * 3600; // WIB = UTC+7
WiFiUDP ntpUDP;
NTPClient ntpClient(ntpUDP, "pool.ntp.org", gmtOffset_sec);

// ====== LOGIKA & STATE ======
std::map<String, int> scanState;
int lastDay = -1;
unsigned long lastActivity = 0;
const unsigned long idleTimeout = 30000;

// ====== FUNGSI BUZZER (aktif LOW) ======
void beepShort() {
  digitalWrite(BUZZER, LOW);  delay(120);
  digitalWrite(BUZZER, HIGH);
}

void beepDouble() {
  for (int i = 0; i < 2; i++) {
    digitalWrite(BUZZER, LOW);  delay(100);
    digitalWrite(BUZZER, HIGH); delay(100);
  }
}

void beepLong() {
  digitalWrite(BUZZER, LOW);  delay(400);
  digitalWrite(BUZZER, HIGH);
}

// ====== UTILITAS ======
bool readBlockToString(int block, String &out) {
  memset(readBlockData, 0, sizeof(readBlockData));
  bufferLen = 18; 
  for (byte i=0;i<6;i++) key.keyByte[i] = 0xFF;

  status = mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, block, &key, &(mfrc522.uid));
  if (status != MFRC522::STATUS_OK) return false;

  status = mfrc522.MIFARE_Read(block, readBlockData, &bufferLen);
  if (status != MFRC522::STATUS_OK) return false;

  out = String((char*)readBlockData);
  out.trim();
  return out.length() > 0;
}

String getUID() {
  String uid = "";
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    if (mfrc522.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(mfrc522.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  uid.trim();
  return uid;
}

void showLCD(const String &l1, const String &l2="", int hold=0) {
  lcd.clear();
  lcd.setCursor(0,0); lcd.print(l1);
  lcd.setCursor(0,1); lcd.print(l2);
  if (hold>0) delay(hold);
}

// ====== SETUP ======
void setup() {
  Serial.begin(9600);
  lcd.init(); lcd.backlight();

  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, HIGH); // HIGH = diam, LOW = bunyi (aktif LOW)

  showLCD("Connecting to", "WiFi...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(my_ssid, my_password);
  Serial.print("Connecting to "); Serial.println(my_ssid);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
  showLCD("WiFi connected!", WiFi.localIP().toString(), 1000);

  ntpClient.begin();
  ntpClient.update();
  Serial.println("NTP client synced");

  client = new HTTPSRedirect(httpsPort);
  client->setInsecure();
  client->setPrintResponseBody(true);
  client->setContentTypeHeader("application/json");

  SPI.begin();
  mfrc522.PCD_Init();
  showLCD("ABSENSI SMADU", "Scan Kartu Kamu!");
  lastActivity = millis();
}

// ====== LOOP ======
void loop() {
  ntpClient.update();
  int currentDay = ntpClient.getDay();
  if (lastDay != -1 && currentDay != lastDay) {
    scanState.clear();
    Serial.println("===== RESET HARIAN =====");
  }
  lastDay = currentDay;

  if (millis() - lastActivity > idleTimeout) {
    mfrc522.PCD_Init();
    lastActivity = millis();
  }

  if (client && !client->connected()) client->connect(my_host, httpsPort);
  if (!mfrc522.PICC_IsNewCardPresent() || !mfrc522.PICC_ReadCardSerial()) return;

  String uid = getUID();
  Serial.println("\n== CARD DETECTED ==");
  String fields[total_blocks];
  bool valid = true;
  for (byte i=0; i<total_blocks; i++) {
    String val="";
    bool ok = readBlockToString(blocks[i], val);
    fields[i] = val;
    if (!ok || val.length()==0) valid = false;
  }

  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();

  if (!valid) {
    beepDouble();
    showLCD("Kartu belum", "registrasi!", 2000);
    showLCD("ABSENSI SMADU", "Scan Kartu Kamu!");
    return;
  }

  String nama   = fields[0];
  String kelas  = fields[1];
  String jk     = fields[2];

  int currentHour = ntpClient.getHours();
  int currentMinute = ntpClient.getMinutes();
  float currentTime = currentHour + (currentMinute / 60.0);
  float checkoutTime = 9.5;

  String statusScan = "";
  int currentState = scanState.count(uid) ? scanState[uid] : 0;

  if (currentState == 0) {
    statusScan = "Masuk";
    scanState[uid] = 1;
    beepShort();
    showLCD("Absen masuk" + nama,"Selamat Datang!", 1500);
  } else if (currentState == 1) {
    if (currentTime < checkoutTime) {
      beepDouble();
      showLCD("Sudah Absen!", "", 2000);
      showLCD("ABSENSI SMADU", "Scan Kartu Kamu!");
      return;
    } else {
      statusScan = "Pulang";
      scanState[uid] = 2;
      beepShort();
      showLCD("Absen Pulang " + nama, "Hati-Hati Dijalan...", 1500);
    }
  } else {
    beepDouble();
    showLCD("Sudah Pulang!", "", 2000);
    showLCD("ABSENSI SMADU", "Scan Kartu Kamu!");
    return;
  }

  String waktuScan = ntpClient.getFormattedTime();
  String values = "\"" + nama + "," + kelas + "," + jk + "," + waktuScan + "," + statusScan + "\"}";
  payload = payload_base + values;

  showLCD("Uploading...", statusScan);
  bool posted = client && client->POST(url, my_host, payload);

  if (posted) {
    beepShort();
    showLCD("Data Terkirim!", statusScan, 2000);
  } else {
    beepLong();
    showLCD("Upload Failed!", "Retry later", 2000);
  }

  lastActivity = millis();
  showLCD("ABSENSI SMADU", "Scan Kartu Kamu!");
}
