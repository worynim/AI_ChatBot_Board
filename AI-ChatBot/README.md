# Pocket ESP AI (ESP32-C3 PCB 버전)

ESP32-C3 SuperMini 하나로 만드는 **손바닥 크기 AI 음성 비서**입니다.
"Hi ESP"라고 부르면 대화를 시작하고, OLED에는 움직이는 눈이 표시됩니다.

오픈소스 [xiaozhi-esp32](xiaozhi-esp32) 펌웨어와 Huy Vector의 *Pocket ESP AI* 보드 설정을 바탕으로,
전용 PCB에 맞게 핀 배치와 설정을 바꾼 버전입니다.

## 주요 기능

- 웨이크워드 **"Hi ESP"** (기기 내부에서 인식)
- 음성 인식(STT) · AI 대답(LLM) · 음성 합성(TTS)은 XiaoZhi 서버에서 처리
- 128×64 OLED에 눈 애니메이션과 상태 표시
- INMP441 마이크 + MAX98357A 앰프로 동시 녹음·재생 (I2S 1개 공유)
- 버튼으로 대화 시작/종료, Wi-Fi 설정 모드 진입

## 하드웨어

| 부품 | 모델 |
| --- | --- |
| MCU | ESP32-C3 SuperMini (4MB Flash) |
| 마이크 | INMP441 (I2S MEMS) |
| 앰프 | MAX98357A (I2S Class-D) + 스피커 4~8Ω |
| 디스플레이 | SSD1306 0.96" OLED 128×64 (I2C) |
| 버튼 | 택트 스위치 (G0, G4) |

### 핀 배치

| 기능 | ESP32-C3 | 연결 |
| --- | --- | --- |
| I2S BCLK | G2 | INMP441 SCK, MAX98357A BCLK |
| I2S WS | G3 | INMP441 WS, MAX98357A LRC |
| I2S DIN (마이크) | G8 | INMP441 SD |
| I2S DOUT (스피커) | G1 | MAX98357A DIN |
| OLED SDA | G10 | |
| OLED SCL | G9 | I2C 1MHz |
| 기능 버튼 | G0 | 반대쪽 GND |
| 추가 버튼 | G4 | 반대쪽 GND (기능 미할당) |

- OLED는 PCB에 180도 돌려 실장되어 있어 펌웨어에서 화면을 180도 회전합니다.
- INMP441 L/R → GND, OLED·INMP441 → 3.3V, MAX98357A → 5V. 모든 GND 공통.

## 버튼 동작 (G0)

| 동작 | 결과 |
| --- | --- |
| 짧게 누름 | 대화 시작/종료 (AI가 말하는 중이면 중단) |
| 길게 누름 | Wi-Fi 설정 모드 |
| 부팅 중 짧게 누름 | Wi-Fi 설정 모드 |

업로드가 안 될 때 쓰는 다운로드 모드는 G0 버튼이 아니라 **SuperMini 보드의 BOOT 버튼(GPIO9)** 으로 진입합니다.
자세한 방법은 가이드를 참고하세요.

## 시작하기

제작, 펌웨어 빌드, 업로드, 첫 설정까지의 전체 과정은 **[BUILD_GUIDE.md](BUILD_GUIDE.md)** 를 참고하세요.

**빌드 없이 업로드 (추천)**: [Releases](https://github.com/worynim/AI_ChatBot_Board/releases)에서 `pocket-esp-ai-pcb-esp32c3.bin`을 내려받아
Chrome/Edge의 [ESP Tool](https://espressif.github.io/esptool-js/)로 주소 `0x0`에 씁니다. ([가이드 4장](BUILD_GUIDE.md#4-펌웨어-업로드--쉬운-방법-추천))

직접 빌드 (ESP-IDF 터미널에서):

```bash
cd xiaozhi-esp32
python scripts/release.py pocket-wall-e-c3 --name pocket-wall-e-c3-pocket-esp-ai-by-huy-vector-en
idf.py -p <포트> flash
```

## 폴더 구성

| 경로 | 내용 |
| --- | --- |
| `xiaozhi-esp32/` | 펌웨어 전체 소스 (ESP-IDF 프로젝트) |
| `xiaozhi-esp32/main/boards/pocket-wall-e-c3/` | 이 기기의 보드 설정 (`config.h` 핀, `config.json` 빌드 옵션) |
| `BUILD_GUIDE.md` | 제작·빌드·업로드 가이드 |
| `RELEASE_NOTES.md` | 변경 이력 |
| `ANALYSIS_KO.md` | 펌웨어 구조 분석 (I2S, 서버 프로토콜 등) |

## 크레딧 · 라이선스

- 펌웨어: [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) — MIT License ([LICENSE](xiaozhi-esp32/LICENSE))
- 원본 보드 설정 및 OLED 눈 UI: Pocket ESP AI by Huy Vector
- OLED 눈 애니메이션은 [FluxGarage RoboEyes](https://github.com/FluxGarage/RoboEyes)의 동작을 참고한 LVGL 구현
