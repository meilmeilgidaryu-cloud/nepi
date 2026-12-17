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
├── .github/workflows/     # GitHub Actions 빌드 파이프라인
├── cmake/                 # CMake 헬퍼
├── src/                   # JUCE 플러그인 + Piano-SSM 추론 엔진
├── third_party/           # Piano-SSM 헤더온리 코드
├── models/                # 가중치 자리 (실제 파일은 Git에 없음)
├── installer/             # Inno Setup 통합 인스톨러
├── resources/             # 아이콘 등
├── CMakeLists.txt
└── README.md
```

---

## 개발 원칙 (중요)

1. 로컬 개발 도구 **설치 금지** (VS, JUCE, CMake, 컴파일러 등).
2. 모든 컴파일·테스트·패키징은 **GitHub Actions (`windows-latest`)** 에서만 수행.
3. 파일은 GitHub 커넥터 / 웹 UI / 간단한 `git push`로만 올린다.
4. 빌드 에러가 나면 로그를 붙여넣고, **수정이 필요한 파일 전체 코드**를 받는다.
5. 모든 변경사항은 즉시 저장소에 반영한다.

---

## GitHub Actions 빌드 가이드

### 자동 빌드 (권장)

- `main` 브랜치에 push하면 자동으로 빌드가 실행됩니다.
- 또는 **Release**를 만들면 산출물(Standalone / VST3 / Installer)이 자동 업로드됩니다.

### 수동 빌드 실행 방법

1. GitHub 저장소 페이지 → **Actions** 탭
2. 왼쪽에서 `Build Windows` (또는 해당 workflow 이름) 선택
3. 오른쪽 **Run workflow** 버튼 클릭
4. 브랜치 선택 후 실행

빌드가 성공하면 **Artifacts** 또는 **Release**에 다음이 올라갑니다:

- `nepi-Standalone-x64.exe`
- `nepi.vst3` (폴더)
- `nepi-Setup-x64.exe` (통합 인스톨러)

### 빌드 실패 시

1. Actions 로그에서 에러 부분을 복사
2. 이슈나 채팅에 붙여넣기
3. 수정이 필요한 파일의 **전체 코드**를 받아서 저장소에 즉시 반영

---

## 현재 진행 단계

| 단계 | 내용 | 상태 |
|------|------|------|
| **0** | 폴더 구조 + `.gitignore` + `README.md` | ✅ 완료 |
| 1 | CMake + JUCE 기본 스켈레톤 + GitHub Actions 초안 | 대기 |
| 2 | Piano-SSM XL Multi-Head 추론 엔진 통합 | 대기 |
| 3 | Standalone / VST3 실제 오디오·MIDI 처리 | 대기 |
| 4 | 가중치 다운로드 + 통합 인스톨러 | 대기 |
| 5 | 최종 패키징·릴리스 자동화 | 대기 |

---

## 모델 정보

- 기반: **Piano-SSM XL Multi-Head** (44.1 kHz)
- 원본 논문/코드: [domdal/piano-ssm](https://github.com/domdal/piano-ssm)
- Multi-Head는 MAESTRO 연도별 특성을 처리하기 위해 사용

---

## 라이선스

(추후 결정)

원본 Piano-SSM 및 MAESTRO 데이터셋 라이선스를 반드시 준수해야 합니다.
