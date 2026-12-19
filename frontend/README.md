# SmartAgri Frontend & Mobile App (React + Capacitor Android)

Responsive precision agriculture web application and native Capacitor Android app built with **React 19**, **TypeScript**, **Vite**, **Tailwind CSS**, **TanStack Query**, **Recharts**, and **Capacitor 8**.

---

## Key Modules

- **Live Farm Telemetry (`src/pages/Dashboard.tsx`):** Real-time Socket.IO stream for ESP32 soil moisture (raw ADC), soil/air temperature, humidity, ambient lux, and rainfall intensity.
- **Dual-Mode Crop & Produce Scanner (`src/pages/CropHealth.tsx`, `src/pages/PlantDiseaseDetection.tsx`):**
  - Mode switcher (`DetectionModeSwitch.tsx`) between **Leaf Disease Detection** (14 crops / 38 classes) and **Fruit & Vegetable Detection** (14 produce categories / Healthy vs. Rotten).
  - Native Capacitor Camera capture & client normalization (`src/services/cameraService.ts`, bounded to `1024px` max dimension without double re-encoding).
  - Rich diagnostic cards (`src/components/DiseaseResultCard.tsx`) showing confidence, severity/visible condition, `crop_verification` cross-check feedback, `diagnostics` explanations on uncertain/OOD/rejected captures, and scan history replay.
- **Analytics, Weather, Notifications & Device Settings:** Yield advisory integration, alerts, push notifications via `@capacitor/push-notifications`, and ESP32 sensor device pairing.

---

## Scripts & Mobile Build

```powershell
# Install dependencies
npm install

# Type-check & lint
npx tsc --noEmit
npm run lint

# Local development server
npm run dev

# Build production bundle (uses .env.production Render URLs) & sync Android APK project
npm run build
npx cap sync android

# Compile debug Android APK
cd android
.\gradlew.bat assembleDebug --no-daemon
# APK output: android/app/build/outputs/apk/debug/app-debug.apk
```
