// ===============================
// ESP32-CAM Safe Capture (No I2C HuskyLens check)
// ===============================

#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "base64.h"

// ---------------- CONFIG ----------------
const char* WIFI_SSID = "Your_SSID";
const char* WIFI_PASS = "Your_pass";

const String GOOGLE_SCRIPT_URL = "Your_URL"; // <-- Apps Script URL
const String SHARED_SECRET = "Your_pass"; // <-- Must match Apps Script

// ---------------- CAMERA PIN DEFINES (AI-Thinker ESP32-CAM) ----------------
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// ---------------- CAMERA SETTINGS ----------------
const framesize_t CAMERA_FRAME_SIZE = FRAMESIZE_QVGA; // Safe frame size
const int CAMERA_JPEG_QUALITY = 10; // Lower = higher compression

// ---------------- CAMERA INIT ----------------
bool startCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = CAMERA_FRAME_SIZE;
  config.jpeg_quality = CAMERA_JPEG_QUALITY;
  config.fb_count = 1;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    return false;
  }
  Serial.println("Camera initialized successfully!");
  return true;
}

// ---------------- WIFI CONNECT ----------------
bool connectWiFi() {
  Serial.print("Connecting to WiFi: ");
  Serial.println(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 60) {
    delay(500);
    Serial.print(".");
    tries++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected. IP: " + WiFi.localIP().toString());
    return true;
  }
  Serial.println("\nWiFi connection failed!");
  return false;
}

// ---------------- CAPTURE IMAGE ----------------
String captureImageBase64() {
  camera_fb_t * fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed!");
    return String("");
  }
  // Encode safely
  String b64 = base64::encode(fb->buf, fb->len);
  esp_camera_fb_return(fb);
  return b64;
}

// ---------------- BUILD JSON ----------------
String buildJsonPayload(const String &name, const String &hallTicket, const String &periodStr, const String &base64Image) {
  String payload = "{";
  payload += "\"secret\":\"" + SHARED_SECRET + "\",";
  payload += "\"name\":\"" + name + "\",";
  payload += "\"hallTicket\":\"" + hallTicket + "\",";
  payload += "\"period\":\"" + periodStr + "\",";
  payload += "\"status\":\"Intruder\",";
  payload += "\"image\":\"" + base64Image + "\"";
  payload += "}";
  return payload;
}

// ---------------- POST JSON ----------------
String postJsonToAppsScript(const String &jsonPayload) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected!");
    return String("");
  }

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient https;
  String responseStr = "";

  if (https.begin(client, GOOGLE_SCRIPT_URL)) {
    https.addHeader("Content-Type", "application/json");
    int httpCode = https.POST(jsonPayload);
    if (httpCode > 0) {
      responseStr = https.getString();
    } else {
      Serial.println("HTTP POST failed: " + https.errorToString(httpCode));
    }
    https.end();
  } else {
    Serial.println("HTTPS begin failed!");
  }
  return responseStr;
}

// ---------------- EXTRACT IMAGE URL ----------------
String extractImageUrlFromJson(const String &json) {
  int idx = json.indexOf("\"imageUrl\"");
  if (idx == -1) return "";
  int colon = json.indexOf(":", idx);
  int firstQuote = json.indexOf("\"", colon);
  int secondQuote = json.indexOf("\"", firstQuote + 1);
  if (secondQuote == -1) return "";
  return json.substring(firstQuote + 1, secondQuote);
}

// ---------------- HANDLE CAPTURE ----------------
void handleCaptureCommand(const String &cmdLine) {
  Serial.println("Received command: " + cmdLine);
  String name = "Unknown";
  String hall = "Unknown";
  String periodStr = "0";

  // Capture image
  String b64 = captureImageBase64();
  if (b64.length() < 10) {
    Serial.println("ERROR: Capture failed");
    return;
  }

  // Build JSON
  String payload = buildJsonPayload(name, hall, periodStr, b64);
  String response = postJsonToAppsScript(payload);
  if (response.length() == 0) {
    Serial.println("ERROR: POST failed");
    return;
  }

  // Extract URL
  String imageUrl = extractImageUrlFromJson(response);
  if (imageUrl.length() > 5) {
    Serial.println("Capture successful. URL: " + imageUrl);
    Serial.print(imageUrl + "\n");
  } else {
    Serial.println("No imageUrl in response, returning full JSON:");
    Serial.println(response);
  }
}

// ---------------- SETUP + LOOP ----------------
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n--- ESP32-CAM Safe Capture ---");

  if (!startCamera()) {
    Serial.println("Camera init failed, halting.");
    while(true){ delay(1000); }
  }

  connectWiFi();
  Serial.println("Waiting for CAPTURE command via Serial...");
}

void loop() {
  if (Serial.available()) {
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line.startsWith("CAPTURE")) {
      handleCaptureCommand(line);
    }
  }
  delay(20);
}
