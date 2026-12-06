# Release Notes

펌웨어 기반: xiaozhi-esp32 v2.4.0 / 보드: `pocket-wall-e-c3` / 빌드 환경: ESP-IDF v6.1

## 2026-12-06 — PCB 버전 첫 공개

원본 Pocket ESP AI(Huy Vector, 브레드보드 배선)를 전용 PCB에 맞게 바꾼 버전입니다.

### 변경

- **핀 재배치** (PCB 배선에 맞춤)

  | 기능 | 이전 | 변경 |
  | --- | --- | --- |
  | I2S WS (LRC) | G1 | **G3** |
  | I2S DOUT (MAX98357A DIN) | G3 | **G1** |
  | OLED SDA | G21 | **G10** |
  | OLED SCL | G20 | **G9** |
  | 기능 버튼 | G10 | **G0** |
  | I2S BCLK / DIN | G2 / G8 | 변경 없음 |

- **OLED 화면 180도 회전**: PCB에 OLED가 거꾸로 실장되어 `DISPLAY_MIRROR_X/Y = true`로 설정 (SSD1306 하드웨어 미러, CPU 부담 없음).
- **OLED I2C 클럭 400kHz → 1MHz**: 화면 전송 시간 약 23ms → 약 10ms로 줄여 CPU 여유 확보.
- **기기 이름 변경**
  - 보드 이름(`BOARD_NAME`): `pocket-esp-ai-by-huy-vector` → `AI-ChatBot`
  - Wi-Fi 설정용 이름: `Xiaozhi-XXXX` → `AI-ChatBot-XXXX`
  - 공유기에 표시되는 이름(DHCP hostname): `pocket-wall-e-XXXX` → `AI-ChatBot-XXXX`
- **Wi-Fi 수신 버퍼 확대**: 음성 재생 끊김 완화.

  | 설정 | 이전 | 변경 | ESP-IDF 기본값 |
  | --- | --- | --- | --- |
  | `ESP_WIFI_STATIC_RX_BUFFER_NUM` | 4 | 8 | 10 |
  | `ESP_WIFI_DYNAMIC_RX_BUFFER_NUM` | 6 | 16 | 32 |
  | `ESP_WIFI_RX_BA_WIN` | 4 | 6 | 6 |

- **문서**: README.md, BUILD_GUIDE.md, RELEASE_NOTES.md 추가. ANALYSIS_KO.md, 보드 README의 배선표 갱신.
- **삭제**: 원본 펌웨어(`firmware/`, 이전 핀 배치용), 원본 개발자 환경 전용 스크립트(`BUILD-FIRMWARE.command`, `FLASH-FIRMWARE.command`), 원본 베트남어 설명서(`README-VI.md`). 빌드·업로드는 BUILD_GUIDE.md를 따르세요.

### 배포 파일

| 파일 | 내용 |
| --- | --- |
| `pocket-esp-ai-pcb-esp32c3.bin` | 업로드용 단일 펌웨어 (주소 `0x0`) |

SHA-256: `2c7227ecb2ec48bf206f827373e5a0020c82ffb56df16f86e510903caeddffe3`

### 알려진 사항

- G4 버튼은 배선만 되어 있고 기능은 아직 할당되지 않았습니다.
- OLED 1MHz는 SSD1306 사양(400kHz)을 넘는 설정입니다. 화면 깨짐이 있으면 SDA/SCL에 2.2k~4.7kΩ 풀업을 추가하거나 400kHz로 되돌리세요.
