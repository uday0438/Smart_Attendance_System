#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "HUSKYLENS.h"
#include <HardwareSerial.h>
#include <ESP32Servo.h>
#include "time.h"
#include <LiquidCrystal_I2C.h>

// ------------------- OBJECTS --------------------
HUSKYLENS huskylens;
HardwareSerial mySerial(2); // RX=16, TX=17 (HuskyLens)
HardwareSerial camSerial(1); // UART1 for ESP32-CAM (RX=GPIO26, TX=GPIO25)
Servo sweepServo;
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ------------------- WIFI -----------------------
const char* ssid = "Your_SSID";
const char* password = "Your_Pass";

// Use your actual web app URL (published Deploy -> web app)
String GOOGLE_SCRIPT_URL = "Your_URL";

// ------------------- PINS -----------------------
const int RED_LED = 2;
const int GREEN_LED = 4;
const int BUZZER_PIN = 15;
const int SERVO_PIN = 14;

// ------------------- Attendance timing -----------------------
const unsigned long ATTENDANCE_DURATION = 60000; // 30 sec (ms)
const unsigned long INTER_PHASE_DELAY = 1000;     // 1 second between phases

// ------------------- DETECTION ARRAYS -----------------------
bool detectedIN[8]  = { false }; // index 1..7
bool detectedOUT[8] = { false }; // index 1..7

// ------------------- PERIODS --------------------
struct Period { int hour; int minute; };
Period periods[7] = {
  {14,41}, {14,45}, {14,50}, {14,55}, {15,00}, {14,30}, {14,35}
};

// ------------------- STUDENTS -------------------
struct Student { String name; String hall; };

Student getStudentFromID(int id){
  switch(id){
    case 1: return {"KALPANA","MEMBER"};
    case 2: return {"HEMANTH","MEMBER"};
    case 3: return {"SRAVYA","MEMBER"};
    case 4: return {"CHANDINI","TEAM_LEAD"};
    case 5: return {"CHNADU","MEMBER"};
    case 6: return {"CHNADU","MEMBER"};
    case 7: return {"AJAY","MENTOR"};
    default: return {"Unknown","Unknown"};
  }
}

// -------------------------------------------------
// LCD / Display Helpers
// -------------------------------------------------
void lcdClearLine(int row){
  lcd.setCursor(0, row);
  lcd.print("                ");
}

void lcdShowCounts(int inCount, int outCount, int total){
  // line 0: time (handled elsewhere)
  // line 1: show IN and OUT counts like "IN:03 OUT:02"
  char buf[17];
  sprintf(buf, "IN:%02d OUT:%02d", inCount, outCount);
  lcd.setCursor(0,1);
  lcd.print("                ");
  lcd.setCursor(0,1);
  lcd.print(buf);
}

void lcdTypewriter(String text){
  lcd.setCursor(0,1);
  lcd.print("                ");
  lcd.setCursor(0,1);
  for(int i=0;i<text.length() && i<16;i++){
    lcd.print(text[i]);
    delay(40);
  }
}

void lcdScrollTextOnce(String text, unsigned long displayMillis){
  if(text.length() <= 16){
    lcd.setCursor(0,1);
    lcd.print("                ");
    lcd.setCursor(0,1);
    lcd.print(text);
    delay(displayMillis);
    return;
  }
  String scroll = text + "   ";
  unsigned long start = millis();
  int pos = 0;
  int len = scroll.length();
  while(millis() - start < displayMillis){
    String out = scroll.substring(pos, pos + 16);
    if(out.length() < 16){
      out += scroll.substring(0, 16 - out.length());
    }
    lcd.setCursor(0,1);
    lcd.print(out);
    pos++;
    if(pos >= len) pos = 0;
    delay(180);
  }
}

void lcdShowClock(){
  time_t now = time(nullptr);
  struct tm* t = localtime(&now);
  char buff[17];
  sprintf(buff, "%02d:%02d:%02d", t->tm_hour, t->tm_min, t->tm_sec);
  lcd.setCursor(0,0);
  lcd.print("                ");
  lcd.setCursor(0,0);
  lcd.print(buff);
}

// -------------------------------------------------
// NETWORK / GOOGLE SHEETS
// -------------------------------------------------
// Send an interim record (used during detection) or final consolidated record
void sendToGoogleSheetsRaw(String name, String hallTicket, int id, int period, String statusIN, String statusOUT){
  // Build URL and URL-encode minimal spaces
  String url = GOOGLE_SCRIPT_URL +
    "?name=" + name +
    "&hallTicket=" + hallTicket +
    "&id=" + String(id) +
    "&period=" + String(period) +
    "&statusIN=" + statusIN +
    "&statusOUT=" + statusOUT;

  // Replace spaces with %20 (simple encoding; hall/name should ideally be fully encoded)
  url.replace(" ", "%20");

  WiFiClientSecure client;
  client.setInsecure(); // accept any cert (ok for Google Apps Script)
  HTTPClient http;
  if (http.begin(client, url)) {
    int code = http.GET();
    Serial.print("[HTTP] GET returned: "); Serial.println(code);
    http.end();
  } else {
    Serial.println("[HTTP] begin() failed");
  }
}

// -------------------------------------------------
// HELPERS
// -------------------------------------------------
int countArrayPresent(bool arr[]){
  int c = 0;
  for(int i=1;i<=7;i++) if(arr[i]) c++;
  return c;
}

String statusFromBool(bool b){
  return b ? "Present" : "Absent";
}

// -------------------------------------------------
// ESP32-CAM UART function
// -------------------------------------------------
void sendCaptureCommandToCam() {
  // Send "CAPTURE" followed by newline so receiver can use readStringUntil('\n')
  camSerial.println("CAPTURE");
  Serial.println("[ESP32] Sent CAPTURE command to ESP32-CAM");
}

// -------------------------------------------------
// SETUP
// -------------------------------------------------
void setup(){
  Serial.begin(115200);
  mySerial.begin(9600, SERIAL_8N1, 16, 17); // HuskyLens

  lcd.init();
  lcd.backlight();
  lcdShowClock();
  lcdTypewriter("System Booting");
  delay(600);

  pinMode(RED_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  sweepServo.attach(SERVO_PIN);
  sweepServo.write(0);

  // WiFi
  Serial.println("✅ Starting WiFi...");
  lcdTypewriter("WiFi Connecting");
  WiFi.begin(ssid, password);
  while(WiFi.status() != WL_CONNECTED){
    lcdShowClock();
    delay(300);
  }
  Serial.println("✅ WiFi connected!");
  lcdTypewriter("WiFi Connected");
  delay(400);

  // HuskyLens
  Serial.println("🔁 Initializing HuskyLens...");
  lcdTypewriter("HuskyLens Init");
  while(!huskylens.begin(mySerial)){
    Serial.println("❌ HuskyLens begin failed!");
    delay(800);
    lcdShowClock();
  }
  Serial.println("✅ HuskyLens ready!");
  lcdTypewriter("HuskyLens Ready");
  delay(400);

  // -------- ESP32-CAM UART Init (safe pins) --------
  // We use UART1 on GPIO26 (RX) and GPIO25 (TX)
  camSerial.begin(115200, SERIAL_8N1, 26, 25);
  Serial.println("ESP32-CAM UART Ready (RX=26, TX=25)");
  // -------------------------------------------------

  // NTP Time (IST offset: +5h30m = 5*3600 + 1800)
  configTime(5*3600 + 1800, 0, "pool.ntp.org", "time.nist.gov");
  Serial.println("⏱ NTP time sync requested");
  lcdTypewriter("NTP Synced");
  delay(400);

  for(int i=1;i<=7;i++){ detectedIN[i] = false; detectedOUT[i] = false; }
  lcdShowClock();
  lcdShowCounts(0,0,7);
  delay(200);
}

// -------------------------------------------------
// MAIN LOOP
// -------------------------------------------------
void loop(){
  lcdShowClock();

  time_t now = time(nullptr);
  struct tm* current = localtime(&now);

  static bool periodDone[7] = {false};

  for(int p=0; p<7; p++){
    if(current->tm_hour == periods[p].hour &&
       current->tm_min == periods[p].minute &&
       !periodDone[p]){

      periodDone[p] = true;
      int PER = p + 1;
      Serial.println();
      Serial.println("==============================================");
      Serial.print("⌛ Attendance Period "); Serial.print(PER); Serial.println(" started");
      lcdTypewriter("Period " + String(PER) + " Start");
      delay(300);

      // Reset detection arrays for this period
      for(int i=1;i<=7;i++){ detectedIN[i] = false; detectedOUT[i] = false; }

      // ---------- PHASE 1: IN Attendance ----------
      Serial.println("--- PHASE 1: IN Attendance ---");
      lcdTypewriter("IN Attendance");
      unsigned long startIN = millis();

      // Accuracy counters
      int truePositiveIN = 0;
      int falsePositiveIN = 0;

      int servoPos = 0;
      bool direction = true;

      while(millis() - startIN < ATTENDANCE_DURATION){
        lcdShowClock();
        lcdShowCounts(countArrayPresent(detectedIN), countArrayPresent(detectedOUT), 7);

        // sweep servo
        sweepServo.write(servoPos);
        delay(650); // smaller delay for faster sweep display
        if(direction){
          servoPos += 5;
          if(servoPos >= 180) direction = false;
        } else {
          servoPos -= 5;
          if(servoPos <= 0) direction = true;
        }

        if(!huskylens.request()) continue;

        while(huskylens.available()){
          HUSKYLENSResult result = huskylens.read();
          int id = result.ID;

          if(id > 0 && id <= 7){
            if(!detectedIN[id]){
              detectedIN[id] = true;
              Student s = getStudentFromID(id);
              truePositiveIN++;
              Serial.print("✅ [IN] "); Serial.print(s.name); Serial.print(" (ID "); Serial.print(id); Serial.println(")");
              // send interim: IN = Present, OUT = NA
              sendToGoogleSheetsRaw(s.name, s.hall, id, PER, "Present", "NA");

              String line = "IN: " + s.name;
              lcdScrollTextOnce(line, 2000);

              digitalWrite(GREEN_LED, HIGH);
              delay(120);
              digitalWrite(GREEN_LED, LOW);
            } else {
              // already detected IN
            }
          } else {
            // unknown / false positive
            falsePositiveIN++;
            Serial.println("⚠ Unknown person detected (IN phase)!");
            lcdTypewriter("UNKNOWN IN!");
            digitalWrite(RED_LED, HIGH);
            tone(BUZZER_PIN, 2000);
            delay(200);
            noTone(BUZZER_PIN);
            digitalWrite(RED_LED, LOW);
            sendToGoogleSheetsRaw("Unknown","Unknown",0,PER,"Intruder","NA");

            // send capture command to ESP32-CAM via UART1
            sendCaptureCommandToCam();
          }
        } // while available
      } // IN duration loop

      Serial.print("IN-phase done. TruePositives: "); Serial.print(truePositiveIN);
      Serial.print("  FalsePositives: "); Serial.println(falsePositiveIN);

      delay(INTER_PHASE_DELAY);

      // ---------- PHASE 2: OUT Attendance ----------
      Serial.println("--- PHASE 2: OUT Attendance ---");
      lcdTypewriter("OUT Attendance");
      unsigned long startOUT = millis();

      int truePositiveOUT = 0;
      int falsePositiveOUT = 0;

      servoPos = 0;
      direction = true;

      while(millis() - startOUT < ATTENDANCE_DURATION){
        lcdShowClock();
        lcdShowCounts(countArrayPresent(detectedIN), countArrayPresent(detectedOUT), 7);

        // sweep servo
        sweepServo.write(servoPos);
        delay(650);
        if(direction){
          servoPos += 5;
          if(servoPos >= 180) direction = false;
        } else {
          servoPos -= 5;
          if(servoPos <= 0) direction = true;
        }

        if(!huskylens.request()) continue;

        while(huskylens.available()){
          HUSKYLENSResult result = huskylens.read();
          int id = result.ID;

          if(id > 0 && id <= 7){
            if(!detectedOUT[id]){
              detectedOUT[id] = true;
              Student s = getStudentFromID(id);
              truePositiveOUT++;
              Serial.print("✅ [OUT] "); Serial.print(s.name); Serial.print(" (ID "); Serial.print(id); Serial.println(")");
              // send interim: IN = NA (or current IN status) OUT = Present
              // We'll send OUT=Present, IN= (if previously detectedIN -> Present else NA to indicate not from IN-phase)
              String inStatusPartial = detectedIN[id] ? "Present" : "NA";
              sendToGoogleSheetsRaw(s.name, s.hall, id, PER, inStatusPartial, "Present");

              String line = "OUT: " + s.name;
              lcdScrollTextOnce(line, 2000);

              digitalWrite(GREEN_LED, HIGH);
              delay(120);
              digitalWrite(GREEN_LED, LOW);
            } else {
              // already detected OUT
            }
          } else {
            falsePositiveOUT++;
            Serial.println("⚠ Unknown person detected (OUT phase)!");
            lcdTypewriter("UNKNOWN OUT!");
            digitalWrite(RED_LED, HIGH);
            tone(BUZZER_PIN, 2000);
            delay(2000);
            noTone(BUZZER_PIN);
            digitalWrite(RED_LED, LOW);
            sendToGoogleSheetsRaw("Unknown","Unknown",0,PER,"NA","Intruder");

            // send capture command to ESP32-CAM via UART1
            sendCaptureCommandToCam();
          }
        } // while available
      } // OUT duration loop

      Serial.print("OUT-phase done. TruePositives: "); Serial.print(truePositiveOUT);
      Serial.print("  FalsePositives: "); Serial.println(falsePositiveOUT);

      // ---------- FINAL CONSOLIDATION and SEND ----------
      Serial.println("--- FINAL CONSOLIDATION ---");
      lcdTypewriter("Finalizing...");

      int totalPresentFinal = 0;
      for(int i=1;i<=7;i++){
        Student s = getStudentFromID(i);
        String sIN = statusFromBool(detectedIN[i]);   // Present / Absent
        String sOUT = statusFromBool(detectedOUT[i]); // Present / Absent
        // Send consolidated final row for each student
        sendToGoogleSheetsRaw(s.name, s.hall, i, PER, sIN, sOUT);

        if(detectedIN[i] || detectedOUT[i]) totalPresentFinal++;
        Serial.print("FINAL: ID "); Serial.print(i);
        Serial.print(" | "); Serial.print(s.name);
        Serial.print(" | IN: "); Serial.print(sIN);
        Serial.print(" | OUT: "); Serial.println(sOUT);
      }

      Serial.print("Period "); Serial.print(PER); Serial.print(" Done. Total Present (either IN or OUT): ");
      Serial.print(totalPresentFinal); Serial.print("/7");
      Serial.println();
      Serial.println("==============================================");

      // show final counts on LCD
      lcdShowClock();
      lcdShowCounts(countArrayPresent(detectedIN), countArrayPresent(detectedOUT), 7);
      delay(1200);
    } // if period start

    // Reset periodDone flag when minute changes so same period can trigger next day
    if(current->tm_min != periods[p].minute){
      periodDone[p] = false;
    }
  } // for periods

  // idle display updates
  lcdShowClock();
  lcdShowCounts(countArrayPresent(detectedIN), countArrayPresent(detectedOUT), 7);
  delay(250);
}
