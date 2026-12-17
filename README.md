# nepi

Piano-SSM XL (44.1 kHz Multi-Head) — Windows Standalone + VST3 + installer.

**Build:** GitHub Actions only (`windows-latest`, Ninja + MSVC via `ilammy/msvc-dev-cmd`).

## Stage 1

- `CMakeLists.txt` — JUCE 8.0.6 FetchContent, ONNX Runtime auto SDK, Standalone/VST3/SmokeTest
- `.github/workflows/build-windows.yml` — full CI pipeline

Push to `main` or run **Actions → Build Windows** manually.
