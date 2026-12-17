# nepi

**Piano-SSM XL (44.1 kHz, Multi-Head)** 실시간 피아노 신디사이저

| 산출물 | 설명 |
|--------|------|
| Standalone | Windows x64 `.exe` |
| VST3 | Windows x64 `.vst3` |
| Installer | 연도별 Multi-Head 가중치 + 런타임 원터치 설치 `.exe` |

## 개발 원칙

1. **로컬에 Visual Studio / JUCE / CMake를 설치하지 않는다.**
2. 모든 빌드·테스트·패키징은 **GitHub Actions `windows-latest`** 에서만 수행한다.
3. 변경은 저장소에 **즉시 커밋**한다.
4. CI 에러 로그를 주면 **파일 전체 코드**로 바로 수정한다.

## 저장소 구조 (0단계)

```text
nepi/
├── .github/workflows/     # (1단계) build-windows.yml
├── src/                   # 엔진 + JUCE 플러그인 소스
├── models/                # 매니페스트 + 가중치 (대용량은 gitignore)
├── installer/             # Inno Setup 스크립트
├── CMakeLists.txt         # (1단계)
├── VERSION
├── .gitignore
└── README.md
```

## GitHub Actions (1단계 이후)

- `main` push → 자동 빌드
- Actions → **Build Windows** → **Run workflow** 로 수동 실행
- 성공 시 Artifacts에 Standalone / VST3 / 인스톨러 업로드

빌드 도구: **Ninja + MSVC** (`ilammy/msvc-dev-cmd`).  
Visual Studio 제너레이터 버전 하드코딩 없음.

## 진행 단계

| 단계 | 내용 | 상태 |
|------|------|------|
| **0** | 폴더 구조, `.gitignore`, `README` | ✅ 완료 |
| 1 | CMake + JUCE/ORT + Actions 파이프라인 | 대기 |
| 2 | InferenceEngine (ONNX, Multi-Head, 상태 유지) | 대기 |
| 3 | PluginProcessor / Editor (APVTS, UI) | 대기 |
| 4 | 실가중치 + 인스톨러 고도화 | 대기 |
| 5 | 최종 릴리스 자동화 | 대기 |

## 모델

- 기반: Piano-SSM XL Multi-Head, 44.1 kHz
- 참고: [domdal/piano-ssm](https://github.com/domdal/piano-ssm)

## 라이선스

추후 결정 (원본 모델·데이터셋 라이선스 준수).
