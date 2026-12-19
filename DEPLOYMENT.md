# SmartAgri Production Deployment Architecture

SmartAgri is deployed on **Render** (`render.yaml`) alongside **MongoDB Atlas**, **Cloudinary**, **Firebase Cloud Messaging (FCM)**, and the compiled **Capacitor Android APK**.

---

## Live Cloud Topology

| Component | Platform / Artifact | Role |
| :--- | :--- | :--- |
| **Node.js Backend API** | Render Web Service (`https://smartagri-o2gw.onrender.com`) | Auth (`JWT`), ESP32 ingestion (`/api/ingest/sensor`), Socket.IO telemetry, Cloudinary image uploads, MongoDB Atlas persistence, `/api/predict/*` proxy |
| **Python AI Inference Service** | Render Docker Service (`https://smartagri-ai-78su.onrender.com`) | FastAPI + TensorFlow 2.18 CPU serving both `plant_disease_ood_savedmodel` (38 leaf classes) and `produce_ood_savedmodel` (28 produce classes) with `cos1280` OOD gates & serialized `_infer_lock` |
| **Database & Media Storage** | MongoDB Atlas + Cloudinary | User accounts, sensor time-series, disease/produce scan history, & secure image hosting |
| **Android Mobile Client** | `SmartAgri-App.apk` (`frontend/android/.../app-debug.apk`) | Native Capacitor Android app targeting the live Render endpoints via `frontend/.env.production` |

---

## Required Render Environment Variables

Configure secrets **strictly inside the Render Dashboard** (never commit `.env` or credential files):

### `smartagri-o2gw` (Node.js Backend)
- `NODE_ENV=production`
- `PORT=10000`
- `MONGODB_URI` — MongoDB Atlas connection string
- `JWT_SECRET` — Signing key for API authentication tokens
- `CLOUDINARY_CLOUD_NAME`, `CLOUDINARY_API_KEY`, `CLOUDINARY_API_SECRET` — Media upload credentials
- `AI_SERVICE_URL=https://smartagri-ai-78su.onrender.com`
- `CORS_ORIGINS=capacitor://localhost,http://localhost`
- `DEVICE_SECRET` *(optional)* — Shared header (`X-Device-Key`) for ESP32 sensor authentication
- Secret file: `serviceAccountKey.json` (`FIREBASE_SERVICE_ACCOUNT_PATH=./serviceAccountKey.json`) for FCM notifications

### `smartagri-ai-78su` (FastAPI Docker Service)
- Built from [`ai-service/Dockerfile`](ai-service/Dockerfile) (`tensorflow/tensorflow:2.18.0`), bundling both SavedModels, OOD prototypes, calibrated thresholds, and disease/produce knowledge JSONs.
- Low-memory runtime defaults (`TF_ENABLE_ONEDNN_OPTS=0`, `OMP_NUM_THREADS=1`, `MALLOC_ARENA_MAX=2`, serialized `_infer_lock`, periodic `gc.collect()`).

---

## Health & Endpoint Verification

```bash
# AI Service health & loaded model status
curl https://smartagri-ai-78su.onrender.com/healthz

# Supported catalogs
curl https://smartagri-ai-78su.onrender.com/crops
curl https://smartagri-ai-78su.onrender.com/produce

# Backend health check
curl https://smartagri-o2gw.onrender.com/api/health
```

---

## Rebuilding the Android APK

```powershell
cd frontend
npm install
npm run build        # Bakes .env.production Render URLs into dist/
npx cap sync android
cd android
.\gradlew.bat assembleDebug --no-daemon
adb install -r app\build\outputs\apk\debug\app-debug.apk
```
