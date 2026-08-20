#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <EEPROM.h>
#include <ota_update.h>
#define EEPROM_SIZE 512

// Biến cấu hình
String wifiWork, passWork, wifiOTA, passOTA;
int clientID;
String serverPE, serverQC, serverSTORE;

// Chân nút
#define pinPE 25
#define pinQC 33
#define pinSTORE 32

// #define DEN_PE 17
// #define DEN_QC 16
// #define DEN_STORE 4
#define COI 17
#define DEN_DO 2
#define DEN_VANG 15
#define DEN_XANH 13
// Biến lưu trạng thái đã xác nhận
int confirmedPE    = -1;
int confirmedQC    = -1;
int confirmedSTORE = -1;

// Biến lưu thời điểm bắt đầu retry
unsigned long startRetryPE    = 0;
unsigned long startRetryQC    = 0;
unsigned long startRetrySTORE = 0;

void saveToEEPROM(String data) {
  for (int i = 0; i < data.length(); i++) {
    EEPROM.write(i, data[i]);
  }
  EEPROM.write(data.length(), '\0');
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
  if (input.startsWith("START") && input.endsWith("END")) {
    input.remove(0, 5); // bỏ START
    input.remove(input.length()-3); // bỏ END

    if (input.startsWith("-*-")) input.remove(0, 3);
    if (input.endsWith("-*-")) input.remove(input.length()-3);

    // Tách các trường
    int idx1 = input.indexOf("-*-");
    int idx2 = input.indexOf("-*-", idx1+3);
    int idx3 = input.indexOf("-*-", idx2+3);
    int idx4 = input.indexOf("-*-", idx3+3);
    int idx5 = input.indexOf("-*-", idx4+3);
    int idx6 = input.indexOf("-*-", idx5+3);
    int idx7 = input.indexOf("-*-", idx6+3);

    wifiWork   = input.substring(0, idx1);
    passWork   = input.substring(idx1+3, idx2);
    wifiOTA    = input.substring(idx2+3, idx3);
    passOTA    = input.substring(idx3+3, idx4);
    clientID   = input.substring(idx4+3, idx5).toInt();
    serverPE   = input.substring(idx5+3, idx6);
    serverQC   = input.substring(idx6+3, idx7);
    serverSTORE= input.substring(idx7+3);

    Serial.println("Config updated:");
    Serial.println("WiFi Work: " + wifiWork);
    Serial.println("Pass Work: " + passWork);
    Serial.println("WiFi OTA: " + wifiOTA);
    Serial.println("Pass OTA: " + passOTA);
    Serial.println("Client ID: " + String(clientID));
    Serial.println("Server PE: " + serverPE);
    Serial.println("Server QC: " + serverQC);
    Serial.println("Server STORE: " + serverSTORE);

    saveToEEPROM(input);
  }
}

bool sendUpdate(const char* serverURL, int id, int value) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(serverURL);
    http.addHeader("Content-Type", "application/json");

    StaticJsonDocument<200> doc;
    doc["id"] = id;
    doc["value"] = value;

    String jsonBody;
    serializeJson(doc, jsonBody);

    int httpResponseCode = http.POST(jsonBody);

    if (httpResponseCode > 0) {
      String payload = http.getString();
      StaticJsonDocument<200> resp;
      if (deserializeJson(resp, payload) == DeserializationError::Ok) {
        if (resp["status"] == "ok") {
          Serial.printf("[%s] Update OK: id=%d, value=%d\n", serverURL, id, value);
          http.end();
          return true;
        }
      }
    } else {
      Serial.printf("[%s] Error sending POST: %d\n", serverURL, httpResponseCode);
    }

    http.end();
  } else {
    Serial.println("WiFi not connected");
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  EEPROM.begin(EEPROM_SIZE);

  pinMode(pinPE, INPUT_PULLUP);
  pinMode(pinQC, INPUT_PULLUP);
  pinMode(pinSTORE, INPUT_PULLUP);
  pinMode(DEN_DO, OUTPUT);
  pinMode(DEN_VANG, OUTPUT);
  pinMode(DEN_XANH, OUTPUT);
  pinMode(COI, OUTPUT);
  // Đọc cấu hình từ EEPROM
  String saved = readFromEEPROM();
  if (saved.length() == 0) {
    Serial.println("EEPROM trống → ghi dữ liệu mặc định");
    String defaultConfig = String(DEFAULT_WIFI_WORK) + "-*-" +
                           String(DEFAULT_PASS_WORK) + "-*-" +
                           String(DEFAULT_WIFI_OTA) + "-*-" +
                           String(DEFAULT_PASS_OTA) + "-*-" +
                           String(DEFAULT_CLIENT_ID) + "-*-" +
                           String(DEFAULT_SERVER_PE) + "-*-" +
                           String(DEFAULT_SERVER_QC) + "-*-" +
                           String(DEFAULT_SERVER_STORE);
    saveToEEPROM(defaultConfig);
    parseSerialConfig("START-*-" + defaultConfig + "-*-END");
  } else {
    parseSerialConfig("START-*-" + saved + "-*-END");
  }

  // Kiểm tra nút IT
  if ((digitalRead(pinPE) == LOW) && (digitalRead(pinQC) == LOW) && (digitalRead(pinSTORE) == LOW) )
  {
    Serial.print("Đang kết nối wifi:");
    Serial.print(wifiOTA);
    Serial.print(":");
    Serial.println(passOTA);
    WiFi.begin(wifiOTA, passOTA);
    while (WiFi.status() != WL_CONNECTED) 
    {
      digitalWrite(DEN_XANH, HIGH);
      delay(500);
      digitalWrite(DEN_XANH,LOW);
      delay(500);
      Serial.print(".");
    }
    digitalWrite(DEN_XANH, HIGH);
    checkAndUpdateFirmware();  // gọi hàm OTA
    digitalWrite(DEN_XANH, LOW);
  }


  // Kết nối WiFi làm việc
  WiFi.begin(wifiWork.c_str(), passWork.c_str());
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    digitalWrite(DEN_XANH, HIGH);
    delay(1000);
    digitalWrite(DEN_XANH,LOW);
    delay(1000);
    if (Serial.available()) 
    {
    String input = Serial.readStringUntil('\n');
    input.trim();
    parseSerialConfig(input);
    }
  }
  Serial.println("\nWiFi connected");
}

void loop() {
  // Kiểm tra dữ liệu từ UART
  if (Serial.available()) {
    String input = Serial.readStringUntil('\n');
    input.trim();
    parseSerialConfig(input);
  }

  int valPE    = (digitalRead(pinPE) == LOW) ? 1 : 0;
  int valQC    = (digitalRead(pinQC) == LOW) ? 1 : 0;
  int valSTORE = (digitalRead(pinSTORE) == LOW) ? 1 : 0;
  if ((digitalRead(pinPE) == HIGH) && (digitalRead(pinQC) == HIGH) && (digitalRead(pinSTORE) == HIGH))
  {
    digitalWrite(DEN_XANH, HIGH);
  }
  else
  {
    digitalWrite(DEN_XANH, LOW);
  }

  if ((digitalRead(pinPE) == LOW) || (digitalRead(pinQC) == LOW))
  {
    digitalWrite(DEN_DO, HIGH);
    digitalWrite(COI, HIGH);
  }
  else
  {
    digitalWrite(DEN_DO, LOW);
    digitalWrite(COI, LOW);
  }

  if (digitalRead(pinSTORE) == LOW)
  {
    digitalWrite(DEN_VANG, HIGH);
  }
  else
  {
    digitalWrite(DEN_VANG, LOW);
  }


  // if (digitalRead(pinPE) == LOW)
  // {
  //   digitalWrite(DEN_PE, HIGH);

  // }
  // else
  // {
  //   digitalWrite(DEN_PE, LOW);
  // }
  
  // if (digitalRead(pinQC) == LOW)
  // {
  //   digitalWrite(DEN_QC, HIGH);
  // }
  // else
  // {
  //   digitalWrite(DEN_QC, LOW);
  // }

  // if (digitalRead(pinSTORE) == LOW)
  // {
  //   digitalWrite(DEN_STORE, HIGH);
  // }
  // else
  // {
  //   digitalWrite(DEN_STORE, LOW);
  // }
  // PE
  if (valPE != confirmedPE) {
    if (startRetryPE == 0) startRetryPE = millis();
    if (millis() - startRetryPE <= 5000) {
      if (sendUpdate(serverPE.c_str(), clientID, valPE)) {
        confirmedPE = valPE;
        startRetryPE = 0;
      }
    } else {
      Serial.println("PE timeout sau 5s");
      startRetryPE = 0;
    }
  }

  // QC
  if (valQC != confirmedQC) {
    if (startRetryQC == 0) startRetryQC = millis();
    if (millis() - startRetryQC <= 5000) {
      if (sendUpdate(serverQC.c_str(), clientID, valQC)) {
        confirmedQC = valQC;
        startRetryQC = 0;
      }
    } else {
      Serial.println("QC timeout sau 5s");
      startRetryQC = 0;
    }
  }

  // STORE
  if (valSTORE != confirmedSTORE) {
    if (startRetrySTORE == 0) startRetrySTORE = millis();
    if (millis() - startRetrySTORE <= 5000) 
    {
      if (sendUpdate(serverSTORE.c_str(), clientID, valSTORE)) {
        confirmedSTORE = valSTORE;
        startRetrySTORE = 0;
      }
    } 
    else
    {
      Serial.println("STORE timeout sau 5s");
      startRetrySTORE = 0;
    }
  }

  delay(200);
}
