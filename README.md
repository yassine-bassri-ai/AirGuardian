#  AirGuardian - Smart Air Quality Monitoring using IoT & Edge AI

AirGuardian is an **IoT & Edge AI** project developed as part of the **IoT & Edge AI** module.

The system monitors environmental conditions in real time, classifies air quality **locally on an ESP32 using TinyML**, and sends sensor data to both a mobile application and a cloud dashboard.

Unlike traditional IoT solutions that rely entirely on cloud computing, AirGuardian performs **on-device inference**, making the system faster, more reliable, and suitable for low-power embedded environments.

---

##  Project Objectives

The main objective of AirGuardian is to develop an intelligent embedded system capable of:

-  Measuring temperature and humidity
-  Detecting gas concentration
-  Running an AI model directly on the ESP32 (TinyML)
-  Displaying measurements on a mobile application via Bluetooth Low Energy (BLE)
-  Uploading sensor data to ThingSpeak for cloud visualization
-  Providing real-time air quality monitoring

---

#  System Architecture

```
             +------------------+
             |    MQ-2 Sensor   |
             +------------------+
                      |
             +------------------+
             |    DHT22 Sensor  |
             +------------------+
                      |
                      v
              +----------------+
              |     ESP32      |
              | TinyML Model   |
              +----------------+
                     |
                     | WiFi
                     |
                     v
            +-------------------+
            | ThingSpeak Cloud  |
            | Dashboard         |
            +-------------------+
```

---

#  Features

- Real-time environmental monitoring
- Gas concentration detection
- Temperature and humidity monitoring
- TinyML model deployed on ESP32
- Local AI inference (Edge AI)
- Cloud dashboard using ThingSpeak
- Air quality classification into five levels

---

#  Air Quality Classes

The TinyML model classifies air quality into five categories:

| Level | Status |
|-------|---------|
| 🟢 | Excellent |
| 🟢 | Good |
| 🟡 | Moderate |
| 🔴 | Poor |
| 🚨 | Dangerous |

---

# 🛠 Technologies Used

## Hardware

- ESP32 DevKit V1
- MQ-2 Gas Sensor
- DHT22 Temperature & Humidity Sensor

## Software

- Arduino IDE
- C++
- Edge Impulse
- ThingSpeak

---

#  Machine Learning

The AI model was developed using **Edge Impulse**.

Workflow:

1. Data acquisition
2. Dataset creation
3. Data preprocessing
4. Model training
5. Model optimization
6. TinyML deployment on ESP32
7. Real-time inference

---

# 📊 Results

| Metric | Value |
|---------|---------|
| Accuracy | **93.8%** |
| ROC AUC | **0.99** |
| Inference | On-device (ESP32) |

The results demonstrate that lightweight AI models can efficiently run on embedded devices while maintaining excellent predictive performance.

---

# ☁ ThingSpeak Dashboard

ThingSpeak is used for:

- Data storage
- Real-time visualization
- Historical charts
- Remote monitoring

---

# 📂 Project Structure

```
AirGuardian/
│
├── Arduino/
│   ├── ESP32_Code/
│
├── TinyML_Model/
│
├── Dataset/
│
├── Images/
│
├── Demo/
│
├── README.md
│
└── LICENSE
```

---

# 🎥 Demonstration

The demonstration video shows:

- Sensor data acquisition
- TinyML inference
- ThingSpeak dashboard

---

# Team

This project was developed by:

- **Yassine Bassri**
- **Yahya Azough**
- **Abdellah Maachi**
- **Hafssa El Hansali**

Supervisor:

**Pr. Anas Bouayad**

---

# 🎯 Future Improvements

- Wi-Fi and MQTT communication
- Battery-powered version
- OLED display integration
- More environmental sensors
- Edge model updates
- Improved TinyML models

---

#  License

This project was developed for academic purposes.

---


---

**AirGuardian — Bringing Intelligence to Air Quality Monitoring with IoT & Edge AI.**
