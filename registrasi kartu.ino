#include <SPI.h>
#include <MFRC522.h>

#define SS_PIN  D4
#define RST_PIN D3

MFRC522 mfrc522(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;
MFRC522::StatusCode status;

byte bufferLen = 18;
byte readBlockData[18];

void setup() {
  Serial.begin(9600);
  SPI.begin();
  mfrc522.PCD_Init();

  Serial.println(F("=== MODE REGISTRASI KARTU ABSENSI ==="));
  Serial.println(F("Scan kartu RFID, lalu isi data sesuai instruksi."));
}

void loop() {
  // set default key (FFFFFFFFFFFF)
  for (byte i = 0; i < 6; i++) key.keyByte[i] = 0xFF;

  if (!mfrc522.PICC_IsNewCardPresent()) return;
  if (!mfrc522.PICC_ReadCardSerial())   return;

  Serial.println();
  Serial.println(F("== Kartu Terdeteksi =="));
  Serial.print(F("UID: "));
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    Serial.print(mfrc522.uid.uidByte[i] < 0x10 ? " 0" : " ");
    Serial.print(mfrc522.uid.uidByte[i], HEX);
  }
  Serial.println();

  // ================================
  // Input data (TANPA nomor HP)
  // ================================
  String nama  = readInput("Masukkan NAMA (maks 16 huruf), akhiri dengan #");
  writeBlock(4, nama);
  delay(100);

  String kelas = readInput("Masukkan KELAS (misal: XI), akhiri dengan #");
  writeBlock(5, kelas);
  delay(100);

  String jk    = readInput("Masukkan JENIS KELAMIN (L/P), akhiri dengan #");
  writeBlock(6, jk);
  delay(100);

  Serial.println(F("\n=== Registrasi selesai ==="));
  Serial.println(F("Data disimpan di blok 4–6"));
  Serial.println(F("Membaca ulang untuk verifikasi...\n"));

  // Verifikasi hasil
  readBlock(4);
  readBlock(5);
  readBlock(6);

  Serial.println(F("--------------------------------------"));
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  delay(2500);
}

// ==============================
// FUNGSI INPUT
// ==============================
String readInput(const char* prompt) {
  Serial.println(prompt);

  // 🔥 Bersihkan buffer serial dulu, supaya tidak kebaca
  // sisa teks dari WiFi/NTP atau print lain.
  while (Serial.available()) {
    Serial.read();
  }
  delay(10);

  String input = "";
  while (true) {
    if (Serial.available()) {
      char c = Serial.read();
      if (c == '#') break;                 // selesai input
      if (c == '\n' || c == '\r') continue; // abaikan ENTER
      input += c;
      if (input.length() >= 16) break;     // maksimal 16 karakter
    }
  }

  input.trim();
  while (input.length() < 16) input += ' ';  // padding hingga 16 byte
  return input;
}

// ==============================
// FUNGSI WRITE
// ==============================
void writeBlock(int blockNum, String text) {
  byte blockData[16];
  text.getBytes(blockData, 16);

  status = mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A,
                                    blockNum, &key, &(mfrc522.uid));
  if (status != MFRC522::STATUS_OK) {
    Serial.print(F("Auth gagal untuk blok "));
    Serial.println(blockNum);
    return;
  }

  status = mfrc522.MIFARE_Write(blockNum, blockData, 16);
  if (status == MFRC522::STATUS_OK) {
    Serial.print(F("✅ Write OK di blok "));
    Serial.println(blockNum);
  } else {
    Serial.print(F("❌ Write gagal di blok "));
    Serial.println(blockNum);
  }
}

// ==============================
// FUNGSI READ (VERIFIKASI)
// ==============================
void readBlock(int blockNum) {
  byte buffer[18];
  byte len = 18;

  status = mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A,
                                    blockNum, &key, &(mfrc522.uid));
  if (status != MFRC522::STATUS_OK) {
    Serial.print(F("Auth gagal saat baca blok "));
    Serial.println(blockNum);
    return;
  }

  status = mfrc522.MIFARE_Read(blockNum, buffer, &len);
  if (status != MFRC522::STATUS_OK) {
    Serial.print(F("Baca gagal blok "));
    Serial.println(blockNum);
    return;
  }

  String text = "";
  for (int i = 0; i < 16; i++) {
    if (buffer[i] >= 32 && buffer[i] <= 126) text += (char)buffer[i];
  }
  text.trim();

  if (blockNum == 4)      Serial.print("Nama          : ");
  else if (blockNum == 5) Serial.print("Kelas         : ");
  else if (blockNum == 6) Serial.print("Jenis Kelamin : ");

  Serial.println(text);
}
