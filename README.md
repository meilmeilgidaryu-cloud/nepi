# nepi

**Piano-SSM XL (44.1 kHz, Multi-Head)** 기반 실시간 피아노 신디사이저

- Windows x64 **Standalone** (`.exe`)
- Windows x64 **VST3** (`.vst3`)
- 연도별 Multi-Head 가중치 + 필수 런타임을 원터치로 설치하는 **통합 Windows 인스톨러**

이 프로젝트는 **로컬에 Visual Studio / JUCE / CMake를 설치하지 않고**,  
**GitHub 저장소 + GitHub Actions (`windows-latest`)만으로** 전체 빌드·패키징이 가능하도록 설계되었습니다.

---

## 저장소 구조

```text
nepi/
├── .github/workflows/build-windows.yml
├── src/                   # JUCE 플러그인 + Piano-SSM 엔진 스켈레톤
├── models/                # 가중치 (CI에서 플레이스홀더/실모델 수집)
├── installer/             # Inno Setup 통합 인스톨러
├── CMakeLists.txt         # FetchContent(JUCE) + ONNX Runtime 자동 다운로드
├── VERSION
└── README.md
```

---

## 개발 원칙 (중요)

1. 로컬 개발 도구 **설치 금지** (VS, JUCE, CMake, 컴파일러 등).
2. 모든 컴파일·테스트·패키징은 **GitHub Actions (`windows-latest`)** 에서만 수행.
3. 모든 변경은 저장소에 **즉시 커밋**한다.
4. 빌드 에러 로그를 붙여넣으면, 수정이 필요한 **파일 전체 코드**로 바로 고친다.

---

## GitHub Actions 빌드 가이드

### 자동 / 수동

- `main` push → 자동 빌드
- **Actions → Build Windows → Run workflow** 로 수동 실행

### 파이프라인 순서

1. Multi-Head 가중치 플레이스홀더 + ONNX Runtime 수집
2. CMake 구성 및 Release 빌드 (Standalone / VST3 / SmokeTest)
3. `PianoSSM_SmokeTest.exe` (44.1 kHz + 헤드 로드 검증)
4. pluginval VST3 검증
5. Inno Setup → `Piano-SSM-XL-Setup-Win64.exe`
6. Artifacts 업로드 (+ workflow_dispatch 시 draft Release)

### 빌드 실패 시

Actions 로그를 채팅에 붙여넣으면 저장소에 즉시 수정 반영합니다.

---

## 현재 진행 단계

| 단계 | 내용 | 상태 |
|------|------|------|
| **0** | 폴더 구조 + `.gitignore` + `README.md` | ✅ 완료 |
| **1** | CMake + JUCE 스켈레톤 + GitHub Actions 전체 파이프라인 | ✅ 완료 (CI 검증 대기) |
| 2 | Piano-SSM XL Multi-Head 추론 엔진 통합 | 대기 |
| 3 | Standalone / VST3 실제 오디오·MIDI 처리 | 대기 |
| 4 | 실가중치 다운로드 + 인스톨러 고도화 | 대기 |
| 5 | 최종 패키징·릴리스 자동화 | 대기 |

---

## 모델 정보

- 기반: **Piano-SSM XL Multi-Head** (44.1 kHz)
- 원본: [domdal/piano-ssm](https://github.com/domdal/piano-ssm)

---

## 라이선스

(추후 결정) — 원본 Piano-SSM / MAESTRO 라이선스 준수 필요.
