#include <WiFi.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <EEPROM.h>
#include <ArduinoJson.h>
#include <LiquidCrystal.h>
#include <HTTPUpdate.h>
#include "version.h"   // file sinh tự động từ script
#include <Update.h>
#include <ESPAsyncWebServer.h>

#define EEPROM_SIZE 192
// Ví dụ sử dụng UART2 trên ESP32 với GPIO26 (RX) và GPIO27 (TX) 
#define RXD2 26 
#define TXD2 27
#define ME 25
#define PE 33
#define IT 32
#define QC 35
#define SAFETY 34

#define LED_ME 17
#define LED_PE 16
#define LED_IT 4
#define LED_QC 2
#define LED_SAFETY 15
const int IT_PIN = 14;
String otassid = "";
String otapassword = "";
const char* firmware_url = "https://raw.githubusercontent.com/MangoGuy-08032025/CKA_IOT_OTA_0/main/SEOV_SLave_UART_2_OTA.ino.bin";       
const char* version_url  = "https://raw.githubusercontent.com/MangoGuy-08032025/CKA_IOT_OTA_0/main/version.txt";
String ota_result = "";
int rssi = 0;
int deviceID_int = 1;
String timeout = "";
int httpResponseCode = 0;
WebServer server(80);
String ssid = "";
String password = "";
String deviceID = "";
String ServerIP = "";
String Status = "STT";
int EEPROM_EMTY = 0;
unsigned long cycle;
unsigned long startMillis[5] = {0}; 
unsigned long pressStart[5] = {0}; 
const unsigned long interval = 500; // nhấp nháy 0.5s
unsigned long previousMillis = 0;
// ESP32 ID
const int esp32_id = 2;
// Khai báo LCD: RS, EN, D4, D5, D6, D7
LiquidCrystal lcd(5, 18, 19, 21, 22, 23);
// Nút nhấn
const int buttonPins[5] = {ME, PE, IT, QC, SAFETY};
// Đèn
const int ledPins[5] = {LED_ME, LED_PE, LED_IT, LED_QC, LED_SAFETY};   // 5 chân LED

// Trạng thái cho từng nút (0,1,2)
int states[5] = {0,0,0,0,0};

AsyncWebServer main_server(5000);

// Mảng lưu trạng thái 40 cell
int statusCell[40];

String generateHTML() {
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'>";
  html += "<style>table,td{border:1px solid black;border-collapse:collapse;padding:8px;text-align:center;} .on{background-color:lightgreen;} .off{background-color:lightgray;}</style>";
  html += "</head><body><h2>Server PE - Status</h2><table><tr>";
  
  // Tạo bảng 40 cell
  for (int i = 0; i < 40; i++) {
    if (i % 10 == 0 && i != 0) html += "</tr><tr>"; // xuống dòng mỗi 10 cell
    html += "<td class='" + String(statusCell[i] == 1 ? "on" : "off") + "'>";
    html += String(i+1) + "<br>" + String(statusCell[i]);
    html += "</td>";
  }
  html += "</tr></table></body></html>";
  return html;
}

void handleRoot() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<style>";
  html += "body { font-size: 48px; font-family: Arial; }";   // chữ to hơn
  html += "input { font-size: 44px; margin: 8px 0; }";       // input cũng to
  html += "</style></head><body>";
  
  html += "<h1>Device Setting</h1>";
  html += "<form action='/save' method='POST'>";
  html += "Device ID: <input type='text' name='id' value='" + deviceID + "'><br>";
  html += "Working WiFi SSID: <input type='text' name='ssid' value='" + ssid + "'><br>";
  html += "Working Wifi Password: <input type='text' name='pass' value='" + password + "'><br>"; // không ẩn mật khẩu nữa
  html += "Server IP: <input type='text' name='serverip' value='" + ServerIP + "'><br>"; // không ẩn mật khẩu nữa
  html += "OTA Wifi SSID: <input type='text' name='otassid' value='" + otassid + "'><br>"; // không ẩn mật khẩu nữa
  html += "OTA Wifi Password: <input type='text' name='otapass' value='" + otapassword + "'><br>"; // không ẩn mật khẩu nữa
  html += "<input type='submit' value='Save'>";
  html += "</form>";
  
  html += "</body></html>";
  server.send(200, "text/html", html);
}

void handleSave() {
  deviceID = server.arg("id");
  ssid = server.arg("ssid");
  password = server.arg("pass");
  ServerIP = server.arg("serverip");
  otassid = server.arg("otassid");
  otapassword = server.arg("otapass");
  // Lưu vào EEPROM
  EEPROM.writeString(0, deviceID);
  EEPROM.writeString(32, ssid);
  EEPROM.writeString(64, password);
  EEPROM.writeString(96, ServerIP);
  EEPROM.writeString(128, otassid);
  EEPROM.writeString(160, otapassword);
  EEPROM.commit();
  server.send(200, "text/html", "<h1>Saved! Restart ESP32</h1>");
  ESP.restart();
}
void WiFiEvent(WiFiEvent_t event, arduino_event_info_t info) {
  switch (event) {
    case WIFI_EVENT_STA_DISCONNECTED:
      lcd.clear();
      lcd.setCursor(0,0);
      lcd.print("WiFi's disconnected");
      lcd.setCursor(0,1);
      lcd.print("Re-connecting...");
      delay(1000);
      WiFi.begin(ssid.c_str(), password.c_str());
      break;
  }
}

void checkAndUpdateFirmware() {
      HTTPClient http;
      http.begin(version_url);
      int httpCode = http.GET();

      if (httpCode == 200) {
        String newVersion = http.getString();
        newVersion.trim();

        Serial.printf("Current version: %s, New version: %s\n", FW_VERSION, newVersion.c_str());
        rssi = WiFi.RSSI(); // đơn vị dBm
        Serial.print("Wifi:"); Serial.println(rssi);
        if (newVersion != FW_VERSION) {
          Serial.println("New version available -> Start OTA update");
          lcd.setCursor(0, 1);
          lcd.print("V:"+ newVersion);
          downloadAndApplyFirmware();
        } else {
          Serial.println("Already up-to-date -> Skip OTA");
          ota_result = "No newer version";
        }
      } else {
        Serial.printf("Failed to fetch version file, HTTP code: %d\n", httpCode);
        ota_result = "Failed to fetch";
      }
      http.end();
}
void load_config()
{
  deviceID = EEPROM.readString(0);
  ssid     = EEPROM.readString(32);
  password = EEPROM.readString(64);
  ServerIP = EEPROM.readString(96);
  otassid     = EEPROM.readString(128);
  otapassword = EEPROM.readString(160);
  // Nếu rỗng thì gán "Nodata"
  if (deviceID == "") 
  {
    deviceID = DEVICE_ID_DEFAULT;
    EEPROM.writeString(0, deviceID);
    EEPROM_EMTY = 1;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Write ID to ROM:");
    lcd.setCursor(0, 1);
    lcd.print(deviceID);    
    delay(2000);
  }
  if (ssid == "")
  {
    ssid = SSID_DEFAULT;
    EEPROM.writeString(32, ssid);
    EEPROM_EMTY = 1;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Write SSID:");
    lcd.setCursor(0, 1);
    lcd.print(ssid);    
    delay(2000);
  }     
  if (password == "") 
  {
    password = PASSWORD_DEFAULT;
    EEPROM.writeString(64, password);
    EEPROM_EMTY = 1;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Write PASS:");
    lcd.setCursor(0, 1);
    lcd.print(password);    
    delay(2000);
  }
  if (ServerIP == "") 
  {
    ServerIP = SERVER_IP_DEFAULT;
    EEPROM.writeString(96, ServerIP);
    EEPROM_EMTY = 1;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Write IP:");
    lcd.setCursor(0, 1);
    lcd.print(ServerIP);    
    delay(2000);
  }
  if (otassid == "")
  {
    otassid = OTA_SSID_DEFAULT;
    EEPROM.writeString(128, otassid);
    EEPROM_EMTY = 1;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Write OTA SSID:");
    lcd.setCursor(0, 1);
    lcd.print(otassid);    
    delay(2000);
  }

  if (otapassword == "") 
  {
    otapassword = OTA_PASSWORD_DEFAULT;
    EEPROM.writeString(160, otapassword);
    EEPROM_EMTY = 1;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Write OTA PASSWORD:");
    lcd.setCursor(0, 1);
    lcd.print(otapassword);    
    delay(2000);
  }

  if (EEPROM_EMTY == 1)
  {
    EEPROM.commit();
    ESP.restart();
  }
}

void setup() {
  /*
  lcd.begin(16, 2);
  for (int i=0; i<5; i++) pinMode(buttonPins[i], INPUT);
  // Đọc dữ liệu EEPROM trước
  EEPROM.begin(EEPROM_SIZE);
  load_config();
  Serial.begin(115200);
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Version: ");
  lcd.setCursor(0, 1);
  lcd.print(FW_VERSION);
  delay(2000);
  // Kiểm tra nút IT
  if (digitalRead(IT) == LOW) 
  {
    lcd.setCursor(0,0);
    WiFi.begin(otassid, otapassword);
    lcd.clear();
    while (WiFi.status() != WL_CONNECTED) 
    {
      lcd.setCursor(0, 0);
      lcd.print("Wifi:"+ String(otassid));
      lcd.setCursor(0, 1);
      lcd.print("Pass:"+ String(otapassword));
      update_by_Serial();
    }
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Updating code...");
    checkAndUpdateFirmware();  // gọi hàm OTA
    lcd.clear();
    lcd.setCursor(0, 1);
    lcd.print(ota_result);
    delay(5000);
  }

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Press ME");
  lcd.setCursor(0,1); //Cột - Dòng
  lcd.print("To re-config");
  delay(2000);

  if (digitalRead(ME) == LOW) 
  {
    lcd.setCursor(0,0);
    lcd.print("ESP32:12345678");
    lcd.setCursor(0,1);
    lcd.print("IP:192.168.4.1");
    WiFi.softAP("ESP32", "12345678");
    server.on("/", handleRoot);
    server.on("/save", HTTP_POST, handleSave);
    server.begin();
    while(1)
    {
      server.handleClient();
    }
  }

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Press PE");
  lcd.setCursor(0,1);
  lcd.print("To change ID");
  delay(2000);

  if(digitalRead(PE)==LOW)
  {
    lcd.clear();
    deviceID_int = deviceID.toInt();
    while(digitalRead(IT)==HIGH)
    {
      lcd.setCursor(0,0);
      lcd.print(" QC++  SAFETY--");
      lcd.setCursor(0,1);
      lcd.print("ID:");
      lcd.print(deviceID_int);
      lcd.print("   ");
      if(digitalRead(QC) == LOW)
      {
        delay(200);
        deviceID_int++;
      }
      if(digitalRead(SAFETY) == LOW)
      {
        delay(200);
        deviceID_int--;
        if(deviceID_int < 0)
        {
          deviceID_int = 0;
        }
      }
    }
    deviceID = String(deviceID_int);
    EEPROM.writeString(0, deviceID);
    EEPROM.commit();
    ESP.restart();
    lcd.clear();
    while(digitalRead(IT)==LOW)
    {
      lcd.setCursor(0,0);
      lcd.print("Succesfully...");
      lcd.setCursor(0,1);
      lcd.print("ID:");
      lcd.print(deviceID_int);
      lcd.print("   ");
    }
    delay(1000);
  }
  // Kiểm tra chân 34
  WiFi.onEvent(WiFiEvent);
  
  for (int i = 0; i < 5; i++) 
  {
    pinMode(ledPins[i], OUTPUT);
  }

  WiFi.begin(ssid.c_str(), password.c_str());
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("WIFI:");
  lcd.print(ssid);
  lcd.setCursor(0, 1);
  lcd.print("ID:"+ deviceID + " ");
  update_by_Serial();
  for (int i = 0; i < 5; i++) 
  {
    digitalWrite(ledPins[i], HIGH);
  }
  delay(1000);

  for (int i = 0; i < 5; i++) 
  {
    digitalWrite(ledPins[i], LOW);
  }
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Server IP:");
  lcd.setCursor(0, 1);
  lcd.print(ServerIP);
  update_by_Serial();
  delay(1000);
  while (WiFi.status() != WL_CONNECTED) 
  {
    for (int i = 0; i < 5; i++) 
    {
      if(digitalRead(buttonPins[i]) == LOW)
      {
        lcd.clear();
        digitalWrite(ledPins[i], HIGH);
        lcd.setCursor(0, 0);
        lcd.print("OTA:" + otassid);
        lcd.print("-");
        lcd.print(i);
        lcd.setCursor(0, 1);
        lcd.print("PASS:" + otapassword);
        update_by_Serial();
        delay(500);
      }
      else
      {
        digitalWrite(ledPins[i], LOW);
      }
    }
  }
  for (int i = 0; i < 5; i++) 
  {
    digitalWrite(ledPins[i], LOW);
  }
  lcd.clear();
  rssi = WiFi.RSSI(); // đơn vị dBm
*/
// -------------------------------------------------
    WiFi.begin("Linh Anh", "08032025");
    Serial.print("Bắt đầu kết nối");
    while (WiFi.status() != WL_CONNECTED) 
    {
      Serial.print(".");
    }
    Serial.print("Kết nối thành công");
    // Route hiển thị web
  main_server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/html", generateHTML());
  });

  // API nhận dữ liệu từ client
  main_server.on("/update", HTTP_POST, [](AsyncWebServerRequest *request){}, NULL,
    [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
      StaticJsonDocument<200> doc;
      DeserializationError error = deserializeJson(doc, data);
      if (!error) {
        int id = doc["id"];
        int value = doc["value"];
        if (id >= 1 && id <= 40) {
          statusCell[id-1] = value;
          Serial.printf("Update: ID=%d, Value=%d\n", id, value);
        }
      }
      request->send(200, "application/json", "{\"status\":\"ok\"}");
    });

  main_server.begin();


}

void loop() 
{
}

void update_by_Serial()
{
  if (Serial.available()) 
  {
    String input = Serial.readStringUntil('\n');
    input.trim();

    // Nếu nhận "Data ?"
    if (input.equalsIgnoreCase("Data?")) 
    {
      String packet = deviceID + ";;" + ssid + ";;" + password + ";;" + ServerIP + ";;" + otassid + ";;" + otapassword;
      Serial.println(packet);
    }
    else 
    {
      // Nhận gói tin từ ứng dụng
      // Ví dụ: "ESP32_001;;MyWiFi;;12345678;;192.168.1.100:5000"
      String fields[6];
      int index = 0;
      int lastPos = 0;
      while (true) 
      {
        int pos = input.indexOf(";;", lastPos);
        if (pos == -1) 
        {
          fields[index++] = input.substring(lastPos);
          break;
        } 
        else 
        {
          fields[index++] = input.substring(lastPos, pos);
          lastPos = pos + 2;
          if (index >= 7) break;
        }
      }

      // Kiểm tra đủ 5 trường
      if (index == 6) 
      {
        deviceID = fields[0];
        ssid     = fields[1];
        password = fields[2];
        ServerIP = fields[3];
        otassid     = fields[4];
        otapassword = fields[5];        
        EEPROM.writeString(0, deviceID);
        EEPROM.writeString(32, ssid);
        EEPROM.writeString(64, password);
        EEPROM.writeString(96, ServerIP);
        EEPROM.writeString(128, otassid);
        EEPROM.writeString(160, otapassword);
        EEPROM.commit();
        Serial.println("Setup thành công");
        // ESP.restart();
      } 
      else 
      {
        Serial.println("Thiếu thông tin");
      }
    }
  }
}

bool sendUpdate(int buttonIndex, int value) 
{
  if (WiFi.status() == WL_CONNECTED) 
  {
    HTTPClient http;
    String url = "http://" + ServerIP + "/update";
    http.begin(url);
    http.addHeader("Content-Type", "application/json");

    // Tạo JSON body
    String jsonBody = "{\"cell\":\"" + deviceID + "_" + String(buttonIndex) + "\",\"value\":" + String(value) + "}";

    // Gửi POST request
    httpResponseCode= http.POST(jsonBody);

    if (httpResponseCode > 0) 
    {
      String payload = http.getString();
      // Parse JSON phản hồi
      StaticJsonDocument<200> doc;
      DeserializationError error = deserializeJson(doc, payload);
    
      if (!error) 
      {
        const char* status = doc["status"];
        const char* cell = doc["cell"];
        int val = doc["value"];
        if (strcmp(status, "OK") == 0) 
        {
          http.end();
          return true;
        } 
      }     
    } 
    http.end();
  } 
  else 
  {
    httpResponseCode = -100;
  }

  return false;
}


void downloadAndApplyFirmware() {
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.begin(firmware_url);

  int httpCode = http.GET();
  Serial.printf("HTTP GET code: %d\n", httpCode);

  if (httpCode == HTTP_CODE_OK) {
    int contentLength = http.getSize();
    Serial.printf("Firmware size: %d bytes\n", contentLength);

    if (contentLength > 0) {
      WiFiClient* stream = http.getStreamPtr();
      if (startOTAUpdate(stream, contentLength)) {
        Serial.println("OTA update successful, restarting...");
        delay(2000);
        ESP.restart();
      } else {
        Serial.println("OTA update failed");
      }
    } else {
      Serial.println("Invalid firmware size");
    }
  }
  else 
  {
    Serial.printf("Failed to fetch firmware. HTTP code: %d\n", httpCode);
  }
  http.end();
}


bool startOTAUpdate(WiFiClient* client, int contentLength) {
  if (!Update.begin(contentLength)) {
    Serial.printf("Update begin failed: %s\n", Update.errorString());
    return false;
  }
  size_t written = 0;
  int progress = 0;
  int lastProgress = 0;

  // Timeout variables
  const unsigned long timeoutDuration = 120*1000;  // 10 seconds timeout
  unsigned long lastDataTime = millis();

  while (written < contentLength) {
    if (client->available())
    {
      uint8_t buffer[128];
      size_t len = client->read(buffer, sizeof(buffer));
      if (len > 0) {
        Update.write(buffer, len);
        written += len;

        // Calculate and print progress
        progress = (written * 100) / contentLength;
        if (progress != lastProgress) {
          Serial.printf("Writing Progress: %d%%\n", progress);
          lastProgress = progress;
        }
      }
    }
    // Check for timeout
    if (millis() - lastDataTime > timeoutDuration) {
      Serial.println("Timeout: No data received for too long. Aborting update...");
      Update.abort();
      return false;
    }

    yield();
  }
  Serial.println("\nWriting complete");

  if (written != contentLength) {
    Serial.printf("Error: Write incomplete. Expected %d but got %d bytes\n", contentLength, written);
    Update.abort();
    return false;
  }

  if (!Update.end()) {
    Serial.printf("Error: Update end failed: %s\n", Update.errorString());
    return false;
  }

  Serial.println("Update successfully completed");
  return true;
}
// ---Bước 0: chưa ấn gì, đèn tắt
// ---Bước 1: Sau khi ấn nút lần 1, đèn sáng
// ---Bước 2: Sau khi ghi thành công 1 lên Server, đèn sáng
// ---Bước 3: Sau khi ấn nút lần 2, đèn nhấp nháy
// ---Bước 4: Sau khi ghi thành công 2 lên Server, đèn nhấp nháy
// ---Bước 5: Sau khi ấn nút lần 3, đèn tắt
// ---Bước 6: Sau khi ghi thành công 0 lên Server, đèn tắt -> thực tế là về bước 0
// ---Bước 7:






