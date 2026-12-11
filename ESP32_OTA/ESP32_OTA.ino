#include <WiFi.h>
#include <WiFiManager.h>
#include <WebServer.h>
#include <Update.h>
#include <ESPmDNS.h>
#include <SPI.h>
#include <MFRC522.h>

// ================= KONFIGURASI PIN =================
#define SS_PIN     5    // SDA RFID-RC522
#define RST_PIN    22   // RST RFID-RC522
#define BUZZER_PIN 4    // Buzzer
#define LED_PIN    32   // LED Indikator

MFRC522 mfrc522(SS_PIN, RST_PIN);
WebServer server(80);

String uidTerakhir = "BELUM ADA KARTU";
String riwayatUID = "";

void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta http-equiv="refresh" content="3">
  <title>RFID UID Scanner</title>
  <style>
    body { font-family: sans-serif; background: #121212; color: #fff; text-align: center; padding: 20px; margin: 0; }
    .box { background: #1e1e1e; padding: 20px; border-radius: 12px; max-width: 360px; margin: auto; box-shadow: 0 4px 10px rgba(0,0,0,0.4); }
    .uid-display { background: #263238; color: #00e676; font-family: monospace; font-size: 24px; font-weight: bold; padding: 15px; border-radius: 8px; margin: 15px 0; letter-spacing: 2px; border: 1px dashed #00e676; }
    .btn { display: inline-block; padding: 10px 18px; border-radius: 8px; font-weight: bold; text-decoration: none; border: none; font-size: 14px; cursor: pointer; margin: 5px; }
    .btn-copy { background: #00e676; color: #000; }
    .btn-ota { background: #2979ff; color: #fff; }
    ul { list-style: none; padding: 0; margin-top: 20px; text-align: left; font-family: monospace; font-size: 15px; }
    li { background: #252525; padding: 10px; border-radius: 6px; margin-bottom: 6px; border-left: 4px solid #00e676; }
  </style>
</head>
<body>
  <div class="box">
    <h2 style="margin-top:0;">RFID UID Scanner</h2>
    <p style="color:#aaa; font-size:13px;">Tempelkan kartu/e-KTP ke RC522 (auto-refresh 3 dtk)</p>
    
    <div class="uid-display" id="uidText">)rawliteral" + uidTerakhir + R"rawliteral(</div>
    
    <button class="btn btn-copy" onclick="copyUID()">Salin UID</button>
    <a href="/update" class="btn btn-ota">OTA Update</a>

    <h4 style="text-align:left; margin-bottom:8px; color:#aaa;">Riwayat Tap Sesi Ini:</h4>
    <ul>)rawliteral" + (riwayatUID == "" ? "<li style='border:none; color:#666;'>Belum ada kartu di-tap...</li>" : riwayatUID) + R"rawliteral(</ul>
  </div>

  <script>
    function copyUID() {
      var text = document.getElementById("uidText").innerText;
      navigator.clipboard.writeText(text);
      alert("UID tersalin: " + text);
    }
  </script>
</body>
</html>
)rawliteral";
  server.send(200, "text/html", html);
}

const char* otaHtml = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>OTA Update</title>
  <style>
    body { font-family: sans-serif; text-align: center; margin-top: 40px; background: #121212; color: #fff; }
    .card { background: #1e1e1e; padding: 25px; border-radius: 12px; display: inline-block; width: 85%; max-width: 340px; }
    input[type=file] { margin: 20px 0; width: 100%; color: #ccc; }
    input[type=submit] { background: #2979ff; color: #fff; font-weight: bold; border: none; padding: 12px; border-radius: 8px; width: 100%; font-size: 16px; }
  </style>
</head>
<body>
  <div class="card">
    <h2>Upload Firmware .bin</h2>
    <form method="POST" action="/update" enctype="multipart/form-data">
      <input type="file" name="update" accept=".bin" required>
      <input type="submit" value="Upload & Reboot">
    </form>
  </div>
</body>
</html>
)rawliteral";

void setup() {
  Serial.begin(115200);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  SPI.begin();
  mfrc522.PCD_Init();

  WiFiManager wm;
  if (!wm.autoConnect("RFID-Scanner-Setup")) {
    ESP.restart();
  }

  MDNS.begin("rfid");

  server.on("/", HTTP_GET, handleRoot);
  server.on("/update", HTTP_GET, []() {
    server.send(200, "text/html", otaHtml);
  });

  server.on("/update", HTTP_POST, []() {
    server.sendHeader("Connection", "close");
    server.send(200, "text/plain", Update.hasError() ? "GAGAL UPDATE!" : "SUKSES! Rebooting...");
    delay(1000);
    ESP.restart();
  }, []() {
    HTTPUpload& upload = server.upload();
    if (upload.status == UPLOAD_FILE_START) {
      Update.begin(UPDATE_SIZE_UNKNOWN);
    } else if (upload.status == UPLOAD_FILE_WRITE) {
      Update.write(upload.buf, upload.currentSize);
    } else if (upload.status == UPLOAD_FILE_END) {
      Update.end(true);
    }
  });

  server.begin();

  // Bunyi 1x tanda siap scan
  digitalWrite(LED_PIN, HIGH);
  tone(BUZZER_PIN, 2200, 150);
  delay(200);
  digitalWrite(LED_PIN, LOW);
}

void loop() {
  server.handleClient();

  if (!mfrc522.PICC_IsNewCardPresent() || !mfrc522.PICC_ReadCardSerial()) {
    return;
  }

  String uidStr = "";
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    if (mfrc522.uid.uidByte[i] < 0x10) uidStr += "0";
    uidStr += String(mfrc522.uid.uidByte[i], HEX);
    if (i < mfrc522.uid.size - 1) uidStr += " ";
  }
  uidStr.toUpperCase();

  uidTerakhir = uidStr;
  riwayatUID = "<li>" + uidStr + "</li>" + riwayatUID;

  // Nyalakan LED & bunyikan buzzer setiap kartu terbaca
  digitalWrite(LED_PIN, HIGH);
  tone(BUZZER_PIN, 2500, 120);
  delay(150);
  digitalWrite(LED_PIN, LOW);

  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  delay(600);
}
