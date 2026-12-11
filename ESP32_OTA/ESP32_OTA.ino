#include <WiFi.h>
#include <WiFiManager.h>
#include <WebServer.h>
#include <Update.h>
#include <ESPmDNS.h>

// LED biru bawaan di board ESP32 DevKit V1 (GPIO 2)
#define LED_PIN 2

WebServer server(80);
unsigned long previousMillis = 0;

// Ganti angka ini pas tes OTA kedua (misal dari 1000 jadi 100)
const long blinkInterval = 100; 

// Halaman HTML Web OTA untuk upload .bin di Chrome HP
const char* otaHtml = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 OTA Tester</title>
  <style>
    body { font-family: sans-serif; text-align: center; margin-top: 40px; background: #121212; color: #fff; }
    .card { background: #1e1e1e; padding: 25px; border-radius: 12px; display: inline-block; width: 85%; max-width: 340px; box-shadow: 0 4px 10px rgba(0,0,0,0.5); }
    input[type=file] { margin: 20px 0; width: 100%; color: #ccc; }
    input[type=submit] { background: #2979ff; color: #fff; font-weight: bold; border: none; padding: 12px; border-radius: 8px; width: 100%; font-size: 16px; cursor: pointer; }
  </style>
</head>
<body>
  <div class="card">
    <h2>ESP32 Web OTA</h2>
    <p style="font-size: 13px; color: #aaa;">Pilih file .bin untuk update tanpa kabel</p>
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
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  // Setup WiFiManager
  WiFiManager wm;
  // Buat AP bernama "ESP32-OTA-Setup" jika belum ada WiFi/Hotspot tersimpan
  bool res = wm.autoConnect("ESP32-OTA-Setup");

  if (!res) {
    Serial.println("Gagal konek WiFi, restart ESP32...");
    ESP.restart();
  }

  Serial.println("\nWiFi Terhubung!");
  Serial.print("Buka di Browser HP: http://");
  Serial.print(WiFi.localIP());
  Serial.println("/update");

  // Aktifkan mDNS supaya bisa diakses lewat http://esp32.local/update
  if (MDNS.begin("esp32")) {
    Serial.println("Atau buka: http://esp32.local/update");
  }

  // Route halaman utama & /update
  server.on("/", HTTP_GET, []() {
    server.send(200, "text/html", otaHtml);
  });
  server.on("/update", HTTP_GET, []() {
    server.send(200, "text/html", otaHtml);
  });

  // Route proses upload file .bin
  server.on("/update", HTTP_POST, []() {
    server.sendHeader("Connection", "close");
    if (Update.hasError()) {
      server.send(200, "text/plain", "GAGAL UPDATE! Coba lagi.");
    } else {
      server.send(200, "text/plain", "SUKSES! ESP32 sedang restart...");
    }
    delay(1000);
    ESP.restart();
  }, []() {
    HTTPUpload& upload = server.upload();
    if (upload.status == UPLOAD_FILE_START) {
      Serial.printf("Mulai menerima file: %s\n", upload.filename.c_str());
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
        Update.printError(Serial);
      }
    } else if (upload.status == UPLOAD_FILE_WRITE) {
      if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
        Update.printError(Serial);
      }
    } else if (upload.status == UPLOAD_FILE_END) {
      if (Update.end(true)) {
        Serial.printf("Update berhasil! Ukuran: %u bytes\n", upload.totalSize);
      } else {
        Update.printError(Serial);
      }
    }
  });

  server.begin();
}

void loop() {
  server.handleClient();

  digitalWrite(LED_PIN, 1);
  delay(200);
  digitalWrite(LED_PIN, 0);
  delay(200);
}
