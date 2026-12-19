<div align="center">

<img src="frontend/app_logo.jpg" alt="SmartAgri Logo" width="104" style="border-radius: 22px;" />

# SmartAgri

**Full-Stack Multi-Crop AI Diagnostics, Post-Harvest Produce Inspection & Live ESP32 IoT Telemetry Platform**

[![SmartAgri CI](https://github.com/Susruta18/SmartAgri/actions/workflows/ci.yml/badge.svg)](https://github.com/Susruta18/SmartAgri/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-emerald.svg)](LICENSE)
[![Python 3.12](https://img.shields.io/badge/Python-3.12-3776AB?logo=python&logoColor=white)](ai-service/)
[![FastAPI](https://img.shields.io/badge/FastAPI-AI%20Service-009688?logo=fastapi&logoColor=white)](ai-service/main.py)
[![TensorFlow](https://img.shields.io/badge/MobileNetV2-SavedModel-FF6F00?logo=tensorflow&logoColor=white)](ai-service/models/)
[![React 19](https://img.shields.io/badge/React%2019-TypeScript-61DAFB?logo=react&logoColor=black)](frontend/)
[![Android Capacitor](https://img.shields.io/badge/Android-Capacitor%208-3DDC84?logo=android&logoColor=white)](SmartAgri-App.apk)
[![ESP32 IoT](https://img.shields.io/badge/ESP32-IoT%20Telemetry-E7352C?logo=espressif&logoColor=white)](firmware/esp32/README.md)

[Architecture](#-architecture) · [Dual-Mode AI](#-dual-mode-ai-diagnostics) · [Visual Benchmarks](#-training--evaluation-benchmarks) · [ESP32 Hardware](#-esp32-field-telemetry) · [API Reference](#-api--cloud-deployment) · [Quick Start](#-local-setup--android-build) · [Limitations](#-known-limitations--safety)

</div>

---

## Overview

**SmartAgri** unifies real-time field sensor monitoring and computer vision plant diagnostics across four integrated tiers:

- **Dual-Mode MobileNetV2 AI Service (`ai-service/`)** — Completely separate models for **Leaf Disease Detection** (`14` crops / `38` classes) and **Fruit & Vegetable Quality Inspection** (`14` produce categories / `28` Healthy vs. Rotten classes), guarded by quality validation, cosine OOD (`cos1280`) rejection, and hierarchical category-to-condition gating.
- **Transparent Uncertainty & Verification (`image_quality.py`, `produce_predictor.py`)** — Structured `diagnostics` explanations clarify *why* an upload was rejected (`poor_image_quality`, `out_of_distribution`, `low_confidence`, `low_condition_confidence`, or `unsupported_*`), while optional dropdown cross-verification checks alignment without ever inventing categories or forcing uncertain predictions.
- **Node.js Backend, Storage & Real-Time Streaming (`backend/`)** — JWT auth, MongoDB Atlas persistence, Cloudinary media uploads, Firebase Cloud Messaging (FCM) alerts, Socket.IO sensor streams, and `/api/predict/*` proxying.
- **React + Capacitor Android App (`frontend/`, `SmartAgri-App.apk`)** — Mobile-first dashboard with native camera capture (`1024px` client normalization), dark/light UI, scan history replay, and ESP32 sensor calibration.
- **ESP32 Multi-Sensor Firmware (`firmware/esp32/`)** — Samples air temperature/humidity, soil temperature, capacitive soil moisture (raw ADC + `%`), ambient lux, and rain intensity every `5s`.

---

## Architecture

```mermaid
flowchart LR
    ESP["ESP32 Sensor Node\nDHT22 · Soil ADC · DS18B20\nBH1750 · YL-83 Rain"] -->|HTTPS JSON telemetry| BE
    APP["React + Capacitor 8\nWeb & Android APK"] -->|Auth · History · Sensor WS| BE
    APP -->|1024px image upload| AI

    subgraph BE_Tier["Node.js / Express Backend (Render)"]
        BE["Express API + Socket.IO\nJWT · Zod · Proxy"]
        BE <--> DB[("MongoDB Atlas\nTelemetry & Scans")]
        BE <--> CLD["Cloudinary\nCrop Media CDN"]
        BE --> FCM["Firebase FCM\nDisease Alerts"]
    end

    BE -->|/api/predict/* & URL mode| AI

    subgraph AI_Tier["Python FastAPI AI Service (Docker on Render)"]
        AI["image_quality.py\nEXIF · 640px decode · blur/glare gate"] --> LMOD["Leaf SavedModel\n14 crops / 38 classes\ncos1280 OOD gate"]
        AI --> PMOD["Produce SavedModel\n14 produce / 28 classes\ncos1280 OOD gate"]
    end
```

---

## Dual-Mode AI Diagnostics

Both inference pipelines share bounded EXIF-aware image decoding (`DECODE_MAX_SIDE=640`, single-threaded TensorFlow runtime, and `_infer_lock` serialization for low-memory cloud stability) while keeping Leaf and Produce weights, prototypes, and labels cleanly isolated.

| Metric / Capability | Leaf Disease Mode (`plant_disease_ood_savedmodel`) | Fruit & Vegetable Mode (`produce_ood_savedmodel`) |
|---|---|---|
| **Domain Scope** | **14 Crops / 38 Classes** (PlantVillage) | **14 Produce Categories / 28 Healthy vs. Rotten Classes** |
| **Datasets Used** | Leakage-safe PlantVillage splits: `43,353` train / `5,474` val / `5,478` test (`0` leaf-group leaks) | Kaggle CC0 ([`dsv/8463025`](https://www.kaggle.com/dsv/8463025)): `21,619` train / `2,784` val / `3,110` test + `390` domain-composited `IBP-4` (`Apache 2.0`) potato tubers (`84` held-out) |
| **Full Class Test Accuracy** | **`93.23%`** (`5,478` images) | **`97.36%`** (`3,110` images; 45-epoch frozen-head base: `97.40%`) |
| **Macro F1-Score** | **`91.18%`** | **`95.61%`** (45-epoch base: `95.76%`) |
| **Category ID Accuracy** | **`98.47%`** (14 crops) | **`98.52%`** (14 produce categories) |
| **OOD Signal & AUROC** | `cos1280` — **`0.9998` AUROC** (`ood_cos_min = 0.58`) | `cos1280` — **`0.9899` AUROC** (`ood_cos_min = 0.58`; base: `0.9918`) |
| **Condition / Disease Gate** | `crop_min=0.75`, `conf_min=0.65`, `margin_min=0.15` | `produce_min=0.70`, `conf_min=0.60`, `margin_min=0.15` |
| **Real-World / OOD Notes** | Blocks probed non-leaf & unsupported grains (`Rice`, `Wheat`, screenshots, fruit photos `46/46`) | Domain-calibrated model passed target smartphone **Potato** (`92.71%` Healthy) & **Tomato** (`92.9%` Healthy) and blocked unsupported **Bitter Gourd** (`ood=0.5598`); catches `93.28%` (`110/118`) of OOD probes (`test` & smartphone limitations detailed below) |

<details>
<summary><strong>14 Supported Leaf Crops (38 Classes) — Class Mapping & Dataset Notes</strong></summary>

Authoritative index: [`ai-service/models/plant_disease_class_names.json`](ai-service/models/plant_disease_class_names.json)

| Crop | Classes Included | Coverage Note |
|---|---|---|
| **Apple** | Apple scab, Black rot, Cedar apple rust, Healthy | Full |
| **Blueberry** | Healthy | Healthy only — cannot detect blueberry diseases |
| **Cherry** | Powdery mildew, Healthy | Full |
| **Corn (Maize)** | Cercospora / Gray leaf spot, Common rust, Northern Leaf Blight, Healthy | Full |
| **Grape** | Black rot, Esca (Black Measles), Leaf blight (Isariopsis), Healthy | Full |
| **Orange** | Huanglongbing (Citrus greening) | Disease only — no healthy orange leaf class |
| **Peach** | Bacterial spot, Healthy | Full |
| **Bell Pepper** | Bacterial spot, Healthy | Full |
| **Potato** | Early blight, Late blight, Healthy | Full |
| **Raspberry** | Healthy | Healthy only — cannot detect raspberry diseases |
| **Soybean** | Healthy | Healthy only — cannot detect soybean diseases |
| **Squash** | Powdery mildew | Disease only — no healthy squash class |
| **Strawberry** | Leaf scorch, Healthy | Full |
| **Tomato** | Bacterial spot, Early blight, Late blight, Leaf Mold, Septoria leaf spot, Spider mites, Target Spot, Yellow Leaf Curl Virus, Mosaic virus, Healthy | Full |

</details>

<details>
<summary><strong>14 Supported Produce Categories (28 Classes) — Healthy vs. Rotten</strong></summary>

Authoritative index: [`ai-service/models/produce_class_names.json`](ai-service/models/produce_class_names.json)

`Apple` · `Banana` · `Bell Pepper` · `Carrot` · `Cucumber` · `Grape` · `Guava` · `Jujube` · `Mango` · `Orange` · `Pomegranate` · `Potato` · `Strawberry` · `Tomato`

Each category splits cleanly into `Healthy` (fresh visual surface) and `Rotten` (visible surface spoilage/rot) with handling & storage advice in [`ai-service/data/produce_info.json`](ai-service/data/produce_info.json). It does **not** invent biological pathogen names.

</details>

---

## Training & Evaluation Benchmarks

### Fruit & Vegetable Detection (`45`-Epoch Base Run on Leakage-Safe Splits)
| Training & Validation Curves | 28-Class Normalized Test Confusion Matrix |
| :---: | :---: |
| <img src="reports/fruit_veg/training_curves.png" alt="Fruit and Veg Training Curves" width="460" /> | <img src="reports/fruit_veg/confusion_matrix_test.png" alt="Fruit and Veg Test Confusion Matrix" width="420" /> |

### Leaf Disease Classification (`38` Classes / `14` Crops on PlantVillage Test Split)
| Leaf Training Accuracy Curve | 38-Class Normalized Test Confusion Matrix |
| :---: | :---: |
| <img src="reports/plant_disease_training/accuracy_curve.png" alt="Leaf Accuracy Curve" width="440" /> | <img src="reports/multicrop/baseline_existing_model_confusion_test.png" alt="Leaf 38-Class Confusion Matrix" width="440" /> |

Full metric logs and audit artifacts live in [`reports/multicrop/`](reports/multicrop/), [`reports/fruit_veg/`](reports/fruit_veg/), and [`reports/TONIGHT_FINAL_STABILIZATION_REPORT.md`](reports/TONIGHT_FINAL_STABILIZATION_REPORT.md).

---

## ESP32 Field Telemetry

Firmware in [`firmware/esp32/esp32.ino`](firmware/esp32/esp32.ino) reads five sensors and posts telemetry every `5` seconds to `/api/ingest/sensor` over HTTPS:

| Sensor | Pin | Interface | Output Fields |
|---|---|---|---|
| **DHT22** | `GPIO4` | Digital | `airTemperature` (`°C`), `humidity` (`%`) |
| **Capacitive Soil Moisture v2.0** | `GPIO34` (`ADC1`) | Analog (10-sample avg) | `soilMoistureRaw`, calibrated `soilMoisture` (`%`) |
| **YL-83 Rain Sensor (`A0`)** | `GPIO35` (`ADC1`) | Analog | `rainRaw`, `rainDetected`, `rainIntensity` (`%`) |
| **DS18B20 Probe** | `GPIO15` | OneWire (`4.7kΩ` pull-up) | `soilTemperature` (`°C`) |
| **BH1750 Light Sensor** | `GPIO21` / `GPIO22` | I2C (`0x23` / `0x5C` scan) | `lightIntensity` (`lux`) |

See [`firmware/esp32/README.md`](firmware/esp32/README.md) for wiring notes, `arduino_secrets.h.example` setup, and ADC calibration.

---

## API & Cloud Deployment

Live production services are defined in [`render.yaml`](render.yaml) and documented in [`DEPLOYMENT.md`](DEPLOYMENT.md):

- **Backend API (`Render Node.js`):** `https://smartagri-o2gw.onrender.com`
- **AI Inference (`Render Docker`):** `https://smartagri-ai-78su.onrender.com`

| Service | Endpoint | Purpose |
|---|---|---|
| **AI Service** | `GET /healthz`, `GET /crops`, `GET /diseases`, `GET /produce` | Model health checks, thresholds, and supported catalog metadata |
| **AI Service** | `POST /predict/plant-disease` (`file`, optional `expected_crop`) | Multipart 14-crop leaf disease classification + `diagnostics` |
| **AI Service** | `POST /predict/produce` (`file`, optional `expected_produce`) | Multipart 14-produce Healthy vs. Rotten check + `diagnostics` |
| **Backend** | `POST /api/auth/*`, `POST /api/ingest/sensor`, `GET /api/sensor/*` | Auth, ESP32 sensor ingestion, and live telemetry queries |
| **Backend** | `POST /api/crop/upload`, `GET /api/crop/history`, `PATCH /api/crop/history/:imageId` | Cloudinary image upload, MongoDB Atlas analysis persistence & re-analysis |

---

## Repository Layout

```text
SmartAgri/
├── ai-service/            # FastAPI inference app, SavedModels, OOD prototypes, diagnostics & training scripts
├── backend/               # Express + TypeScript REST API, Socket.IO, MongoDB models, Cloudinary & FCM alerts
├── frontend/              # React 19 + Tailwind + Vite dashboard & Capacitor 8 Android wrapper
├── firmware/esp32/        # Arduino ESP32 firmware, pinout guide & gitignored Wi-Fi secrets template
├── datasets/              # Leakage-safe train/validation/test CSV manifests, audit & download scripts (no raw GB images)
├── reports/               # Confusion matrices, training curves, OOD benchmarks & stabilization reports
├── .github/workflows/     # GitHub Actions CI pipeline (frontend, backend + Mongo, AI service pytest)
├── SmartAgri-App.apk      # Prebuilt debug APK synced with production Render configuration
├── DEPLOYMENT.md          # Cloud deployment architecture & Render environment checklist
└── render.yaml            # Render Blueprint infrastructure specification
```

---

## Local Setup & Android Build

### 1. AI Service (`ai-service/`)
```powershell
cd ai-service
pip install -r requirements.txt
pytest -v test_plant_disease_api.py test_produce_api.py
python -m uvicorn main:app --host 0.0.0.0 --port 8000
```

### 2. Backend Server (`backend/`)
Copy [`backend/.env.example`](backend/.env.example) to `backend/.env` and populate MongoDB, JWT, and Cloudinary values:
```powershell
cd backend
npm install
npm run build
npm test        # Requires local MongoDB on 127.0.0.1:27017 for cropHealth.test.ts
npm run dev
```

### 3. Frontend & Android APK (`frontend/`)
```powershell
cd frontend
npm install
npx tsc --noEmit
npm run lint
npm run build
npx cap sync android
cd android
.\gradlew.bat assembleDebug --no-daemon
# Install directly via ADB:
adb install -r app\build\outputs\apk\debug\app-debug.apk
```
A prebuilt APK targeting the live Render endpoints is also available at [`SmartAgri-App.apk`](SmartAgri-App.apk).

---

## Known Limitations & Safety

1. **Green / Unripe Mandarin Citrus & Cluttered Hand Backgrounds:** Real smartphone captures of green-yellow unripe Indian mandarins or cluttered hand-and-bag frames can remain `uncertain` (`low_confidence`) because the Kaggle citrus split consists mainly of ripe orange-skinned fruit. Uncertain responses are preserved rather than forced into wrong predictions.
2. **Cross-Mode Boundary (`~6.7%` edge overlap on 118 OOD probes):** Under `ood_cos_min = 0.58`, `93.28%` of PlantVillage leaf & asset OOD probes were blocked on Produce mode, though occasional spotted foliage (e.g., `Tomato___Early_blight` scoring `0.6005`) can overlap cucumber/pepper embeddings. Always scan foliage in **Leaf Disease Detection** and harvested items in **Fruit & Vegetable Detection**.
3. **Partial Leaf Disease Coverage:** `Blueberry`, `Raspberry`, and `Soybean` include only `Healthy` leaf training samples, while `Orange` and `Squash` include only diseased leaf classes. UI notices display these dataset bounds automatically.
4. **Advisory Scope Only:** AI predictions provide decision support and never substitute for laboratory pathology testing or food-safety inspection.

---

## Datasets & License

- **Source Code License:** [MIT License](LICENSE)
- **Leaf Dataset:** PlantVillage (`54,305` images across `38` classes)
- **Fruit & Vegetable Dataset:** [Kaggle — Fruit and Vegetable Disease (Healthy vs Rotten)](https://www.kaggle.com/dsv/8463025) (`CC0: Public Domain`)
- **Additional Potato Tuber Domain Calibration:** `IBP-4` Segmentation Potato Tuber Dataset (`Apache 2.0`)
