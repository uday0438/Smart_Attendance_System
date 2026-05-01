
# 🚀 AI-Based Smart Attendance System

An intelligent IoT-based attendance system using **ESP32, HuskyLens, and ESP32-CAM** that automates attendance tracking and enhances security with real-time intruder detection.

---

## 📌 Overview

This project eliminates manual attendance by using **AI-powered face recognition**. It identifies students, logs attendance to the cloud, and detects unknown individuals (intruders) with image capture.

---

## 🎯 Features

* ✅ Face recognition using HuskyLens
* ✅ Dual-phase attendance (IN / OUT)
* ✅ Intruder detection with image capture
* ✅ Real-time Google Sheets logging
* ✅ Servo-based 360° scanning
* ✅ LCD display for live updates
* ✅ Buzzer & LED alerts

---

## 🏗️ System Architecture

```
HuskyLens → ESP32 → WiFi → Google Sheets
                 ↓
           ESP32-CAM (Intruder Capture)
```

---

## 🔧 Hardware Components

* ESP32 (Main Controller)
* ESP32-CAM (Intruder Detection)
* HuskyLens (AI Vision Sensor)
* Servo Motor
* LCD 16x2 (I2C)
* Buzzer
* LEDs
* Power Supply (5V, 2A recommended)

---

## 🔌 Connections

### 📍 ESP32 Main

| Component    | ESP32 Pin   |
| ------------ | ----------- |
| HuskyLens TX | GPIO16 (RX) |
| HuskyLens RX | GPIO17 (TX) |
| ESP32-CAM TX | GPIO26 (RX) |
| ESP32-CAM RX | GPIO25 (TX) |
| Servo        | GPIO14      |
| Buzzer       | GPIO15      |
| Red LED      | GPIO2       |
| Green LED    | GPIO4       |
| LCD SDA      | GPIO21      |
| LCD SCL      | GPIO22      |

⚠️ **Important:** All devices must share a **common GND**

---

## ⚙️ Working Principle

### 🔹 Phase 1: IN Attendance

* Servo scans classroom
* HuskyLens detects trained faces
* Attendance marked as "Present"

### 🔹 Phase 2: OUT Attendance

* Same process repeated
* Tracks student exit

### 🔹 Intruder Detection

* Unknown face detected
* Buzzer + Red LED triggered
* ESP32 sends `CAPTURE` command
* ESP32-CAM captures image
* Image uploaded to cloud

---

## ☁️ Cloud Integration

* Google Apps Script used as backend
* Stores:

  * Name
  * ID
  * IN/OUT status
  * Final status
  * Timestamp

---

## 📊 Output

Attendance is logged in **Google Sheets** in real-time.

---

## ▶️ How to Run

1. Upload ESP32 main code
2. Upload ESP32-CAM code
3. Connect all hardware
4. Train faces in HuskyLens
5. Update WiFi credentials and Script URL
6. Power ON the system

---

## 📁 Project Structure

```
Smart-Attendance-System/
│
├── ESP32_Main/
├── ESP32_CAM/
├── Google_App_Script/
├── Circuit_Diagram/
├── Images/
├── Docs/
├── README.md
└── LICENSE
```

---

## ⚠️ Limitations

* Requires good lighting conditions
* Limited face storage in HuskyLens
* Needs stable WiFi connection

---

## 🔮 Future Improvements

* Mobile app integration
* Deep learning-based face recognition
* Firebase/cloud database
* SMS/Email alerts
* Multi-camera support

---

## 🧠 Tech Stack

* ESP32
* ESP32-CAM
* HuskyLens
* Arduino IDE (C/C++)
* Google Apps Script
* WiFi Communication

---

## 👨‍💻 Author

K Uday Bhaskar
Dept of ECE
Kuppam Engineering College


