#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <Firebase_ESP_Client.h>

HardwareSerial MySerial(2); // UART2: RX=16, TX=17

#define DATABASE_URL "https://stm32-waterlevel-default-rtdb.firebaseio.com/"
#define DATABASE_SECRET "rTm0Lf1M1KvucDx44FTnXJSggZM9lLC9TuSgnz9i"
#define WIFI_SSID "P1121"
#define WIFI_PASSWORD "hoilamgi@"

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// Biến để lưu trữ dữ liệu
int rainDigital = 0;
int rainAnalog = 0;
float rainVolt = 0.0;
int rainPercent = 0;
bool isRaining = false;
float humidity = 0.0;
float temperature = 0.0;
float distance = 0.0;

unsigned long dataMillis = 0;

void initWiFi() {
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(300);
  }
  Serial.println();
  Serial.print("Connected with IP: ");
  Serial.println(WiFi.localIP());
}

void initFirebase() {
  config.database_url = DATABASE_URL;
  config.signer.tokens.legacy_token = DATABASE_SECRET;
  
  Firebase.reconnectNetwork(true);
  fbdo.setBSSLBufferSize(4096, 1024);
  
  Serial.println("Initializing Firebase...");
  Firebase.begin(&config, &auth);
  Serial.println("Firebase initialized");
}

void sendToFirebase() {
  if (Firebase.ready()) {
    FirebaseJson json;
    
    // DEBUG: In giá trị trước khi gửi
    Serial.println("=== DEBUG VALUES ===");
    Serial.print("rainDigital: "); Serial.println(rainDigital);
    Serial.print("rainAnalog: "); Serial.println(rainAnalog);
    Serial.print("rainVolt: "); Serial.println(rainVolt);
    Serial.print("rainPercent: "); Serial.println(rainPercent);
    Serial.print("isRaining: "); Serial.println(isRaining);
    Serial.println("====================");
    
    json.set("rain/digital", rainDigital);
    json.set("rain/analog", rainAnalog);
    json.set("rain/volt", rainVolt);
    json.set("rain/percent", rainPercent);
    json.set("rain/raining", isRaining ? 1 : 0); // QUAN TRỌNG: Chuyển bool thành int
    json.set("dht/humidity", humidity);
    json.set("dht/temperature", temperature);
    json.set("distance/cm", distance);
    json.set("timestamp", millis());

    Serial.println("Sending data to Firebase...");
    
    if (Firebase.RTDB.setJSON(&fbdo, "/sensor_data", &json)) {
      Serial.println("✓ Data sent successfully");
    } else {
      Serial.println("✗ Failed to send data");
      Serial.println("Reason: " + fbdo.errorReason());
    }
  }
}

void processSTM32Data(String data) {
  data.trim();
  
  if (data.length() > 0) {
    Serial.print("Nhan du lieu: ");
    Serial.println(data);

    if (data.startsWith("{")) {
      StaticJsonDocument<512> doc;
      DeserializationError error = deserializeJson(doc, data);
      
      if (error) {
        Serial.print("Loi JSON: ");
        Serial.println(error.c_str());
        return;
      }

      // DEBUG: In toàn bộ JSON nhận được
      Serial.println("=== RAW JSON ===");
      serializeJsonPretty(doc, Serial);
      Serial.println();
      Serial.println("================");

      if (doc.containsKey("rain")) {
        JsonObject rain = doc["rain"];
        
        // Đọc giá trị với kiểm tra tồn tại
        if (rain.containsKey("digital")) rainDigital = rain["digital"];
        if (rain.containsKey("analog")) rainAnalog = rain["analog"];
        if (rain.containsKey("volt")) rainVolt = rain["volt"];
        if (rain.containsKey("percent")) rainPercent = rain["percent"];
        
        // QUAN TRỌNG: Xử lý trường 'raining' đúng cách
        if (rain.containsKey("raining")) {
          int rainingValue = rain["raining"]; // Đọc dưới dạng số
          isRaining = (rainingValue == 1);   // Chuyển sang boolean
          Serial.print("Raw raining value: "); Serial.println(rainingValue);
          Serial.print("Converted isRaining: "); Serial.println(isRaining);
        }

        Serial.println("===== Du lieu cam bien mua =====");
        Serial.print("Digital: "); Serial.println(rainDigital);
        Serial.print("Analog: "); Serial.println(rainAnalog);
        Serial.print("Voltage: "); Serial.print(rainVolt); Serial.println("V");
        Serial.print("Percent: "); Serial.print(rainPercent); Serial.println("%");
        Serial.print("Raining? "); Serial.println(isRaining ? "YES" : "NO");
        Serial.println("================================");
      }
    } 
    else if (data.startsWith("Humidity:")) {
      sscanf(data.c_str(), "Humidity: %f%% Temperature: %fC", &humidity, &temperature);
      Serial.print("Humidity: "); Serial.print(humidity); Serial.println("%");
      Serial.print("Temperature: "); Serial.print(temperature); Serial.println("C");
    } 
    else if (data.startsWith("Distance:")) {
      sscanf(data.c_str(), "Distance: %f cm", &distance);
      Serial.print("Distance: "); Serial.print(distance); Serial.println(" cm");
    }
  }
}

void setup() {
  Serial.begin(115200);
  MySerial.begin(115200, SERIAL_8N1, 16, 17);
  Serial.println("ESP32 ready, waiting for STM32 data...");
  
  initWiFi();
  initFirebase();
}

void loop() {
  if (MySerial.available()) {
    String data = MySerial.readStringUntil('\n');
    processSTM32Data(data);
  }
  
  if (millis() - dataMillis > 5000 || dataMillis == 0) {
    dataMillis = millis();
    sendToFirebase();
  }
  
  delay(100);
}