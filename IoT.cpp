//IoT_Project_esp32

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include <HTTPClient.h>

// ตั้งค่า LCD2004
LiquidCrystal_I2C lcd(0x27, 20, 4);  // ขนาด 20x4

// ขาเซ็นเซอร์
#define GAS_SENSOR_A0 34  // ขา Analog (ADC1_CH6)
#define GAS_SENSOR_D0 26  // ขา Digital
#define FLAME_SENSOR_A0 35  // ขา Analog
#define FLAME_SENSOR_D0 32  // ขา Digital
#define BUZZER_PIN 18
#define GAS_THRESHOLD 3000  // กำหนดค่าที่ใช้แจ้งเตือน

// ตั้งค่า Wi-Fi
const char* ssid = "Nattapat";
const char* password = "12345678";

// URL ของ Google Apps Script Web App
const String url = "https://script.google.com/macros/s/AKfycbz7ElTu22_x42Lh0nDzYDiPGhqItGp7hDb7WpV0DeJPIk-bS0klTstULwG9wiLbrkwNyg/exec";  // ใส่ URL ของ Web App ที่ได้จาก Google Apps Script

// Token สำหรับ Line Notify
const char* lineToken = "5AlItBfuXD1CMTxmae7Dh2C03JZ8dmhwBhfKyJPqDo6"; // ใส่ Line Token ที่ได้จากการสมัคร

void sendLineNotify(String message) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin("https://notify-api.line.me/api/notify"); // URL สำหรับ Line Notify API
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    http.addHeader("Authorization", "Bearer " + String(lineToken)); // ใช้ Token ที่ได้จาก Line Notify
    String postData = "message=" + message;  // ข้อความที่ต้องการส่ง
    int httpResponseCode = http.POST(postData); // ส่งข้อความ
    if (httpResponseCode > 0) {
      Serial.println("Message sent successfully!");
    } else {
      Serial.println("Error sending message");
    }
    http.end();
  }
}

void setup() {
  Serial.begin(115200);

  // เชื่อมต่อ Wi-Fi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }
  Serial.println("Connected to WiFi");

  // ตั้งค่า LCD
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("System Initializing");

  // ตั้งค่าขาเซ็นเซอร์เป็นอินพุต
  pinMode(GAS_SENSOR_D0, INPUT);
  pinMode(FLAME_SENSOR_D0, INPUT);

  // ตั้งค่าขา Buzzer เป็นเอาต์พุต
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW); // ปิดเสียงเริ่มต้น

  delay(3000);
  lcd.clear();
}

void loop() {
  // อ่านค่าจากเซ็นเซอร์แก๊สและเปลวไฟ
  int gasValueA0 = analogRead(GAS_SENSOR_A0);

  // กรองค่าผิดปกติ (เช่น ค่า 4095)
  if (gasValueA0 >= 4090) {
    gasValueA0 = analogRead(GAS_SENSOR_A0); // อ่านใหม่อีกครั้ง
  }

  // อ่านค่าแก๊สจาก Digital Sensor (D0)
  int gasValueD0 = digitalRead(GAS_SENSOR_D0);

  // อ่านค่าเปลวไฟจาก Analog และ Digital Sensor
  int flameValueA0 = analogRead(FLAME_SENSOR_A0);
  int flameValueD0 = digitalRead(FLAME_SENSOR_D0);  // เพิ่ม ; ที่หายไป

  // กำหนด Flame Alert เป็น 1 ถ้า Flame Level (A0) < 200
  if (flameValueA0 < 200) {
    flameValueD0 = 1;
  }

  // แสดงผลใน Serial Monitor
  Serial.print("Gas Level (A0): ");
  Serial.print(gasValueA0);
  Serial.print(" | Gas Alert (D0): ");
  Serial.print(gasValueD0);
  Serial.print(" | Flame Level (A0): ");
  Serial.print(flameValueA0);
  Serial.print(" | Flame Alert (D0): ");
  Serial.println(flameValueD0);

  // แสดงค่าบน LCD 2004
  lcd.setCursor(0, 0);
  lcd.print("      Monitor ");

  lcd.setCursor(0, 1);
  lcd.print(" Gas    : ");
  lcd.print(gasValueA0);
  lcd.print(" ppm"); // ลบค่าก่อนหน้า

  lcd.setCursor(0, 2);
  lcd.print(" Flame  : ");
  lcd.print(flameValueA0);
  lcd.print(" "); // ลบค่าก่อนหน้า

  lcd.setCursor(0, 3);

  // ตรวจสอบว่า Gas Level > 3000 และ Flame Level < 200
  if (gasValueA0 > GAS_THRESHOLD || flameValueA0 < 200) {
    lcd.setCursor(0, 3);
    lcd.print("   Alert Detected");

    Serial.println("High Gas Level Detected!");

    // ส่งข้อมูลไปยัง Google Sheets
    if (WiFi.status() == WL_CONNECTED) {
      HTTPClient http;
      String fullUrl = url + "?sensorid=esp32&gas=" + String(gasValueA0) + "&flame=" + String(flameValueA0);

      // ส่ง HTTP GET request
      http.begin(fullUrl);
      int httpCode = http.GET();

      if (httpCode == 200) {
        Serial.println("Data sent successfully!");
      } else {
        Serial.println("Error sending data.");
      }

      http.end();
    }

// แจ้งเตือนผ่าน Line Notify
    sendLineNotify("⚠️ แจ้งเตือน: พบค่าก๊าซสูงหรือไฟไหม้! Gas: " + String(gasValueA0) + " ppm, Flame: " + String(flameValueA0));

    // ถ้าพบเปลวไฟ (Flame Sensor D0 == 1) → Buzzer ดังค้าง
    if (flameValueD0 == 1) {
      Serial.println("Fire Detected!");
      // Buzzer ดังค้าง
      digitalWrite(BUZZER_PIN, HIGH);
    }
    // ถ้าค่าก๊าซสูงเกินกำหนด → Buzzer ดังเป็นจังหวะ "ติ๊ดๆๆ" ตลอดจนกว่าค่าก๊าซจะปกติ
    else if (gasValueA0 > GAS_THRESHOLD || gasValueD0 == 1) {
      Serial.println("High Gas Level Detected!");
      // Buzzer ดังเป็นจังหวะ เรื่อยๆ จนกว่าค่าก๊าซจะปกติ
      while (gasValueA0 > GAS_THRESHOLD || gasValueD0 == 1) {
        digitalWrite(BUZZER_PIN, HIGH);
        delay(300);  // ดัง 300ms
        digitalWrite(BUZZER_PIN, LOW);
        delay(300);  // หยุด 300ms

        // อัปเดตค่าก๊าซอีกครั้ง
        gasValueA0 = analogRead(GAS_SENSOR_A0);
        gasValueD0 = digitalRead(GAS_SENSOR_D0);
      }
    }
  }
  // สถานะปกติ
  else {
    lcd.setCursor(0, 3);
    lcd.print(" Status : Normal");
    // ปิดเสียง Buzzer
    digitalWrite(BUZZER_PIN, LOW);
  }

  delay(2000);
}