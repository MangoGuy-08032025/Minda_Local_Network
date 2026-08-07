#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <LiquidCrystal.h>
#include <EEPROM.h>
#include <ota_update.h>
#define SETTING_DEFAULT "SERVER-*-CKA 02-*-cka12345-*-ESP32 OTA-*-12345678-*-192.168.1.254:5000-*-END"
#define EEPROM_SIZE 512
#define X0 25
#define Y0 17
#define Y1 16
#define Y2 4
#define Y3 2
#define Y4 15
String wifiWork, passWork, wifiOTA, passOTA, ipServer;

const char* ssid = "Linh Anh";
const char* password = "08032025";

// IP tĩnh
IPAddress local_IP(192, 168, 1, 254);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);

WebServer server(5000);

// LCD song song
LiquidCrystal lcd(5, 18, 19, 21, 22, 23);

int statusCell[40];

String generateHTML() {
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'>";
  html += "<style>table,td{border:1px solid black;border-collapse:collapse;padding:8px;text-align:center;} .on{background-color:lightgreen;} .off{background-color:lightgray;}</style>";
  html += "</head><body><h2>Server PE - Status</h2><table><tr>";
  
  for (int i = 0; i < 40; i++) {
    if (i % 10 == 0 && i != 0) html += "</tr><tr>";
    html += "<td class='" + String(statusCell[i] == 1 ? "on" : "off") + "'>";
    html += String(i+1) + "<br>" + String(statusCell[i]);
    html += "</td>";
  }
  html += "</tr></table></body></html>";
  return html;
}

void handleRoot() {
  server.send(200, "text/html", generateHTML());
}

void handleUpdate() {
  if (server.hasArg("plain")) {
    StaticJsonDocument<200> doc;
    DeserializationError error = deserializeJson(doc, server.arg("plain"));
    if (!error) {
      int id = doc["id"];
      int value = doc["value"];
      if (id >= 1 && id <= 40) {
        statusCell[id] = value;
        Serial.printf("Update: ID=%d, Value=%d\n", id, value);
      }
    }
  }
  server.send(200, "application/json", "{\"status\":\"ok\"}");
}

void updateLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(local_IP);
  lcd.print(":5000");
  lcd.setCursor(0, 1);
  lcd.print("Line:");
  for (int i = 1; i < 20; i++) 
  {
    if(statusCell[i] == 1)
    {
      lcd.print(i);
      lcd.print(" ");
    }
  }
  lcd.print("             ");
  lcd.setCursor(0, 2);
  for (int i = 1; i <= 10; i++) 
  {
    lcd.print(statusCell[i]);
    if (i < 10) lcd.print("-");
  }
  lcd.setCursor(0, 3);
  for (int i = 11; i <= 20; i++) 
  {
    lcd.print(statusCell[i]);
    if (i < 20) lcd.print("-");
  }
}

void updateControlPin() 
{
  bool anyActive = false;
  for (int i = 0; i < 40; i++) {
    if (statusCell[i] == 1) {
      anyActive = true;
      break;
    }
  }
  if (anyActive) {
    digitalWrite(Y0, HIGH);
    digitalWrite(Y1, HIGH);
    digitalWrite(Y2, HIGH);
  } else {
    digitalWrite(Y0, LOW);
    digitalWrite(Y1, LOW);
    digitalWrite(Y2, LOW);
  }
}

void saveToEEPROM(String data) {
  for (int i = 0; i < data.length(); i++) {
    EEPROM.write(i, data[i]);
  }
  EEPROM.write(data.length(), '\0'); // kết thúc chuỗi
  EEPROM.commit();
}

String readFromEEPROM() {
  String data = "";
  for (int i = 0; i < EEPROM_SIZE; i++) {
    char c = EEPROM.read(i);
    if (c == '\0') break;
    data += c;
  }
  return data;
}

void parseSerialConfig(String input) {
  if (input.startsWith("SERVER") && input.endsWith("END")) {
    // bỏ SERVER và END
    input.remove(0, 6); // bỏ SERVER
    input.remove(input.length()-3); // bỏ END

    // bỏ ký tự phân cách đầu tiên "-*-"
    if (input.startsWith("-*-")) {
      input.remove(0, 3);
    }
    // bỏ ký tự phân cách cuối cùng "-*-"
    if (input.endsWith("-*-")) {
      input.remove(input.length()-3);
    }

    // tách theo "-*-"
    int idx1 = input.indexOf("-*-");
    int idx2 = input.indexOf("-*-", idx1+3);
    int idx3 = input.indexOf("-*-", idx2+3);
    int idx4 = input.indexOf("-*-", idx3+3);

    wifiWork = input.substring(0, idx1);
    passWork = input.substring(idx1+3, idx2);
    wifiOTA  = input.substring(idx2+3, idx3);
    passOTA  = input.substring(idx3+3, idx4);
    ipServer = input.substring(idx4+3);

    Serial.println("Config updated:");
    Serial.println("WiFi Work: " + wifiWork);
    Serial.println("Pass Work: " + passWork);
    Serial.println("WiFi OTA: " + wifiOTA);
    Serial.println("Pass OTA: " + passOTA);
    Serial.println("IP Server: " + ipServer);

    // Lưu vào EEPROM
    saveToEEPROM(input);
  }
}



void setup() {
  Serial.begin(115200);
  lcd.begin(20, 4);
  lcd.clear();
  pinMode(X0, INPUT);
  pinMode(Y0, OUTPUT);
  pinMode(Y1, OUTPUT);
  pinMode(Y2, OUTPUT);
  digitalWrite(Y0, LOW);
  digitalWrite(Y1, LOW);
  digitalWrite(Y2, LOW);
  EEPROM.begin(EEPROM_SIZE);

  // Đọc cấu hình đã lưu
  String saved = readFromEEPROM();
  if (saved.length() > 0) {
    parseSerialConfig("SERVER" + saved + "END");
  }
  else
  {
    parseSerialConfig(SETTING_DEFAULT);
  }

  // Kiểm tra nút IT
  if (digitalRead(X0) == LOW) 
  {
    lcd.setCursor(0,0);
    WiFi.begin(wifiOTA, passOTA);
    lcd.clear();
    lcd.setCursor(0,2);
    lcd.print("Version:");
    lcd.print(FW_VERSION);
    while (WiFi.status() != WL_CONNECTED) 
    {
      lcd.setCursor(0, 0);
      lcd.print("Wifi:"+ String(wifiOTA));
      lcd.setCursor(0, 1);
      lcd.print("Pass:"+ String(passOTA));
    }
    delay(2000);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Updating code...");
    lcd.setCursor(0, 1);
    lcd.print("Version:");
    lcd.print(FW_VERSION);
    String OTA_update_result = "Nothing";
    OTA_update_result = checkAndUpdateFirmware();  // gọi hàm OTA
    lcd.clear();
    lcd.setCursor(0, 2);
    lcd.print(OTA_update_result);
    delay(5000);
  }
    // Tách IP ra khỏi chuỗi
    int colonIndex = ipServer.indexOf(':');
    String ipOnly = (colonIndex > 0) ? ipServer.substring(0, colonIndex) : ipServer;

    // Chuyển String thành IPAddress
    local_IP.fromString(ipOnly);
    // Cấu hình IP tĩnh
    if (!WiFi.config(local_IP, gateway, subnet)) {
      Serial.println("⚠️ Failed to configure static IP");
    } else {
      Serial.print("✅ Static IP configured: ");
      Serial.println(local_IP);
    }


  if (!WiFi.config(local_IP, gateway, subnet)) {
    Serial.println("⚠️ Failed to configure static IP");
  }

  WiFi.begin(wifiWork, passWork);
  lcd.clear();
  lcd.setCursor(0,2);
  lcd.print("Version:");
  lcd.print(FW_VERSION);
  while (WiFi.status() != WL_CONNECTED) 
  {
    lcd.setCursor(0, 0);
    lcd.print("Wifi:"+ String(wifiWork));
    lcd.setCursor(0, 1);
    lcd.print("Pass:"+ String(passWork));
    if (Serial.available()) {
    String input = Serial.readStringUntil('\n');
    input.trim();
    parseSerialConfig(input);
  }
  }
  delay(2000);
  Serial.println("\nWiFi connected");
  local_IP = WiFi.localIP();

  server.on("/", handleRoot);
  server.on("/update", HTTP_POST, handleUpdate);

  server.begin();
}

void loop() {
  server.handleClient();
  updateLCD();
  updateControlPin();
  delay(1000);
  if (Serial.available()) {
    String input = Serial.readStringUntil('\n');
    input.trim();
    parseSerialConfig(input);
  }
}
