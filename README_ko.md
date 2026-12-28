# AI ChatBot Board

**한국어** | [English](README.md)

ESP32-C3 SuperMini에 마이크, 스피커, OLED, 버튼 2개를 올린 **작은 오디오 보드**와,
이 보드로 만든 펌웨어 프로젝트들을 모아 둔 저장소입니다.

## 프로젝트

| 폴더 | 내용 | 문서 |
| --- | --- | --- |
| [_Hardware](_Hardware) | 보드 회로도와 BOM | |
| [3d](3d) | 보드 3D 파일(STEP)과 3D 프린팅 케이스 | [케이스 README](3d/case/README.md) |
| [AI-ChatBot](AI-ChatBot) | "Hi ESP"로 부르는 AI 음성 비서 (xiaozhi-esp32 기반) | [README](AI-ChatBot/README.md) · [시작하기](AI-ChatBot/STARTER.md) · [제작 가이드](AI-ChatBot/BUILD_GUIDE.md) |
| [WALKIE-TALKIE](WALKIE-TALKIE) | 공유기 없이 기기끼리 통화하는 ESP-NOW 무전기 (누르고 말하기) | [README](WALKIE-TALKIE/README.md) |
| [VOICE-PARROT](VOICE-PARROT) | 녹음한 목소리를 다람쥐·괴물·로봇·거꾸로·메아리 효과로 들려주는 음성 변조 앵무새 | [README](VOICE-PARROT/README.md) |

## 웹 플래셔 — 빌드 없이 펌웨어 올리기

**https://worynim.github.io/AI_ChatBot_Board/**

Chrome 또는 Edge로 접속해 프로젝트를 고르고 **업로드 시작**을 누르면 됩니다. 프로그램 설치가 필요 없습니다.
기본 업로드는 보드에 저장된 Wi-Fi 설정을 남깁니다.

펌웨어 파일은 [Releases](https://github.com/worynim/AI_ChatBot_Board/releases)에서도 받을 수 있습니다.

## 보드 구성

| 부품 | 모델 |
| --- | --- |
| MCU | ESP32-C3 SuperMini (4MB Flash, PSRAM 없음) |
| 마이크 | INMP441 (I2S) |
| 앰프 | MAX98357A (I2S) + 스피커 4~8Ω |
| 디스플레이 | SSD1306 0.96" OLED 128×64 (I2C, 0x3C) |
| 버튼 | 택트 스위치 2개 (G0, G4), 전원 스위치 |
| 전원 | 1셀 리튬 배터리(커넥터 J1) + TP4056 충전 IC + AP2112K 3.3V 레귤레이터 |

- 회로도: [_Hardware/SCH_Schematic_V2_2026-12-07.pdf](_Hardware/SCH_Schematic_V2_2026-12-07.pdf)
- BOM: [_Hardware/BOM_AI_ChatBot_V2_Schematic_V2_2026-12-06.pdf](_Hardware/BOM_AI_ChatBot_V2_Schematic_V2_2026-12-06.pdf) (원본 `.numbers` 파일도 같은 폴더에 있음)
- 케이스: [3d/case](3d/case/README.md) (배터리 602535와 지름 30mm 스피커가 함께 들어가는 3D 프린팅용)

부품 구매 링크와 납땜 순서는 [제작 가이드](AI-ChatBot/BUILD_GUIDE.md)를 참고하세요.
**납땜은 반드시 가이드(BOM)의 순서대로 해야 합니다.** 순서를 바꾸면 부품이 가려져 납땜할 수 없는 곳이 생깁니다.

### 핀 배치 (모든 프로젝트 공통)

| 기능 | ESP32-C3 | 연결 |
| --- | --- | --- |
| I2S BCLK | G2 | INMP441 SCK, MAX98357A BCLK |
| I2S WS | G3 | INMP441 WS, MAX98357A LRC |
| I2S 입력 (마이크) | G8 | INMP441 SD |
| I2S 출력 (스피커) | G1 | MAX98357A DIN |
| OLED SDA | G10 | |
| OLED SCL | G9 | |
| 버튼 1 | G0 | 반대쪽 GND |
| 버튼 2 | G4 | 반대쪽 GND |

- 마이크와 앰프는 ESP32-C3의 I2S 1개를 같이 씁니다(BCLK·WS 공유).
- OLED는 PCB에 180도 돌려 실장되어 있습니다.
- 버튼 기능은 프로젝트마다 다릅니다. 각 프로젝트의 README를 참고하세요.

## 빌드 환경

모든 프로젝트는 **ESP-IDF**(v6.1에서 확인)로 빌드합니다.
VS Code의 ESP-IDF 확장을 쓸 때는 저장소 최상위가 아니라 **각 프로젝트 폴더**(`CMakeLists.txt`가 있는 폴더)를 엽니다.

| 프로젝트 | VS Code에서 열 폴더 |
| --- | --- |
| AI-ChatBot | `AI-ChatBot/xiaozhi-esp32` |
| WALKIE-TALKIE | `WALKIE-TALKIE` |
| VOICE-PARROT | `VOICE-PARROT` |

## 새 프로젝트 추가하기

1. 저장소 최상위에 새 폴더를 만듭니다. 그 안에서 `git init`은 하지 않습니다.
2. ESP-IDF 프로젝트라면 빌드 결과물을 제외하는 `.gitignore`를 넣습니다.
   ```
   build/
   sdkconfig
   sdkconfig.old
   ```
3. 위 핀 배치를 그대로 쓰고, 프로젝트 폴더에 README.md를 둡니다.
4. 이 문서의 **프로젝트** 표에 한 줄을 추가합니다.
5. 웹 플래셔에 올리려면 아래 **웹 플래셔에 펌웨어 올리기**를 따릅니다.

## 웹 플래셔에 펌웨어 올리기

| 경로 | 내용 |
| --- | --- |
| `firmware/projects.json` | 웹 플래셔에 보일 프로젝트 목록 (직접 편집) |
| `firmware/manifest.json` | 이미지 오프셋·크기·SHA-256 (스크립트가 생성) |
| `firmware/<프로젝트>/` | 업로드할 `.bin` 파일 (스크립트가 복사) |
| `tools/collect-firmware.mjs` | 빌드 결과를 `firmware/`로 모으는 스크립트 |
| `web/` | 웹 플래셔 (Vite + TypeScript + esptool-js) |
| `.github/workflows/deploy-web.yml` | `main`에 push하면 GitHub Pages로 배포 |

1. 프로젝트를 빌드합니다(`idf.py build`). 각 프로젝트의 `build/flash_args`에 적힌 이미지를 그대로 씁니다.
2. 새 프로젝트라면 `firmware/projects.json`에 항목을 추가합니다.
   `id`(폴더 이름), `name`/`nameEn`, `icon`, `order`(목록 순서), `buildDir`, `readme`, `description`/`descriptionEn`, `note`/`noteEn`(선택),
   `version`(선택, 없으면 빌드의 프로젝트 버전).
3. 저장소 최상위에서 펌웨어를 모읍니다.
   ```bash
   node tools/collect-firmware.mjs                      # 전체
   node tools/collect-firmware.mjs --project AI-ChatBot # 한 프로젝트만
   ```
4. `firmware/`의 변경을 커밋하고 push하면 웹 플래셔에 반영됩니다.

웹 플래셔를 내 PC에서 확인하려면:

```bash
cd web
npm install
npm run dev    # http://localhost:5173/AI_ChatBot_Board/
```

## 라이선스

라이선스는 프로젝트마다 다릅니다. AI-ChatBot의 펌웨어는 [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32)의 MIT License를 따릅니다
([LICENSE](AI-ChatBot/xiaozhi-esp32/LICENSE)).
