# Pocket ESP AI 제작 가이드

이 문서를 따라 하면 PCB 조립부터 펌웨어 업로드, 첫 대화까지 할 수 있습니다.

> 조립이 끝난 보드에 펌웨어만 올리려면 더 쉬운 **[STARTER.md](STARTER.md)** 를 보세요.

1. [부품 준비](#1-부품-준비)
2. [PCB 조립](#2-pcb-조립)
3. [배선 확인](#3-배선-확인)
4. [펌웨어 업로드 — 쉬운 방법 (추천)](#4-펌웨어-업로드--쉬운-방법-추천)
5. [펌웨어 빌드 환경 설치](#5-펌웨어-빌드-환경-설치)
6. [펌웨어 빌드](#6-펌웨어-빌드)
7. [ESP32-C3에 업로드](#7-esp32-c3에-업로드)
8. [첫 실행 및 설정](#8-첫-실행-및-설정)
9. [문제 해결](#9-문제-해결)

---

## 1. 부품 준비

회로도와 전체 부품 목록(BOM)은 저장소의 [`_Hardware/`](../_Hardware) 폴더에 있습니다.

- 회로도: [SCH_Schematic_V2_2026-12-07.pdf](../_Hardware/SCH_Schematic_V2_2026-12-07.pdf)
- BOM: [BOM_AI_ChatBot_V2_Schematic_V2_2026-12-06.pdf](../_Hardware/BOM_AI_ChatBot_V2_Schematic_V2_2026-12-06.pdf)

아래는 모듈과 스위치처럼 따로 사야 하는 부품입니다. 칩 부품(저항, 커패시터, LED, 충전 IC, 레귤레이터)은 BOM을 참고하세요.

| 부품 | 수량 | 구매처 | 비고 |
| --- | --- | --- | --- |
| ESP32-C3 SuperMini (4MB Flash) | 1 | [AliExpress](https://www.aliexpress.com/item/1005007170832747.html) | Tenstar, Estardyn 제품 추천 |
| INMP441 마이크 모듈 | 1 | [AliExpress](https://www.aliexpress.com/item/1005012097806013.html) | |
| MAX98357A 앰프 모듈 | 1 | [AliExpress](https://www.aliexpress.com/item/1005008036278204.html) | |
| SSD1306 0.96" OLED 128×64 (I2C, 4핀) | 1 | [AliExpress](https://www.aliexpress.com/item/1005006996785298.html) | 핀 순서 **GND·VCC·SCL·SDA**, 주소 0x3C |
| 스피커 4~8Ω, 3W 이하 | 1 | [AliExpress](https://www.aliexpress.com/item/1005006335969407.html) | |
| 택트 스위치 KH-6X6X8H (SW2) | 1 | [AliExpress](https://www.aliexpress.com/item/1005005845072975.html) | 옵션 **6×6×8mm**. G0 기능 버튼 |
| 택트 스위치 TS342A2P-WZ (SW3) | 1 | | G4 버튼. AI 챗봇에서는 없어도 됨 |
| 전원 스위치 SK22D02G4 (SW1) | 1 | [AliExpress 검색](https://www.aliexpress.com/w/wholesale-SK22D02.html) | **BBM 타입**이어야 함 (MBB 타입 X) |
| 배터리 커넥터 Molex 5267-02 (J1) | 1 | | 핀 간격 2.54mm면 다른 커넥터도 가능 |
| PCB | 1 | 제작자 배포 | |

> 구매 페이지에서 옵션(색상, 핀 납땜 여부, 수량 등)을 확인하고 고르세요.
> OLED는 핀 순서가 **GND·VCC·SCL·SDA**인 I2C 4핀 제품이어야 합니다.
> VCC·GND 순서로 된 제품을 달면 전원이 반대로 들어가 OLED가 망가질 수 있습니다. 7핀 SPI 제품도 맞지 않습니다.

---

## 2. PCB 조립

> ✏️ **TODO (작성자)**: 조립 사진, 케이스

### 2.1 납땜

> ⚠️ **반드시 아래 순서대로 납땜하세요.**
> 모듈들이 서로 겹쳐 올라가는 구조라서, 순서를 바꾸면 먼저 단 부품이 다음 부품의 납땜 자리를 가려 **납땜할 수 없게 됩니다.**
> 순서는 BOM의 "납땜 순서" 열과 같습니다. 같은 번호끼리는 순서가 상관없습니다.

| 순서 | 부품 |
| --- | --- |
| 1 | 칩 부품: 커패시터(C1~C4), 저항(R1, R2), 충전 LED(LED1), 레귤레이터(U1), 충전 IC(U2) |
| 2 | 택트 스위치 (SW2, SW3) |
| 3 | INMP441 마이크 모듈 (MIC1) |
| 4 | MAX98357A 앰프 모듈 (M1) |
| 5 | ESP32-C3 SuperMini (U3) |
| 6 | OLED (OLED1) |
| 7 | 전원 스위치 (SW1) |
| 8 | 배터리 커넥터 (J1) |
| 9 | 스피커 (MAX98357A 모듈의 스피커 단자에 연결) |

> C4는 극성이 있는 탄탈 커패시터입니다. 방향을 확인하고 납땜하세요.
>
> 커패시터 값은 **BOM 기준**입니다: C1~C3 = 4.7uF, C4 = 10uF (탄탈).

### 2.2 조립

✏️

> ⚠️ OLED는 PCB에 **180도 돌려서** 실장하도록 설계되어 있습니다. 펌웨어가 화면을 180도 회전하므로 그대로 조립하면 됩니다.

---

## 3. 배선 확인

PCB 배선은 아래 핀 배치를 기준으로 합니다. 직접 배선하는 경우에도 이 표를 따르세요.

| 장치 | 모듈 핀 | ESP32-C3 | 비고 |
| --- | --- | --- | --- |
| INMP441 | SCK | G2 | MAX98357A BCLK와 공유 |
| INMP441 | WS | G3 | MAX98357A LRC와 공유 |
| INMP441 | SD | G8 | |
| INMP441 | L/R | GND | 왼쪽 채널 |
| INMP441 | VDD / GND | 3.3V / GND | |
| MAX98357A | BCLK | G2 | |
| MAX98357A | LRC | G3 | |
| MAX98357A | DIN | G1 | |
| MAX98357A | VIN / GND | 5V / GND | |
| OLED | SDA | G10 | |
| OLED | SCL | G9 | |
| OLED | VCC / GND | 3.3V / GND | |
| 기능 버튼 | 한쪽 | G0 | 반대쪽 GND |
| 추가 버튼 | 한쪽 | G4 | 반대쪽 GND (기능 미할당) |

**모든 모듈의 GND는 공통으로 연결해야 합니다.**

---

## 4. 펌웨어 업로드 — 쉬운 방법 (추천)

미리 빌드된 펌웨어를 **웹 브라우저로** 올리는 방법입니다. 프로그램 설치가 필요 없고 5분이면 끝납니다.
펌웨어를 직접 고치고 싶은 경우에만 [5장](#5-펌웨어-빌드-환경-설치)부터의 빌드 과정을 따르세요.

### 4.1 준비물

- **Chrome 또는 Edge** 브라우저 (PC, macOS, Linux). Safari와 Firefox는 Web Serial을 지원하지 않아 안 됩니다.
- **데이터 전송이 되는 USB-C 케이블** (충전 전용 케이블은 안 됩니다)

### 4.2 웹 플래셔로 업로드

1. ESP32-C3를 USB로 PC에 연결합니다. 드라이버는 필요 없습니다.
2. 브라우저에서 **[AI ChatBot Board 웹 플래셔](https://worynim.github.io/AI_ChatBot_Board/)** 에 접속합니다.
3. **AI 챗봇**을 고르고 **업로드 시작**을 누릅니다.
4. 포트 선택 창에서 ESP32-C3를 고릅니다. macOS에서는 "USB JTAG/serial debug unit", Windows에서는 "USB 직렬 장치(COMx)"로 보입니다.
   - 목록에 없거나 연결에 실패하면 [7.6 다운로드 모드](#76-업로드가-안-될-때-다운로드-모드로-강제-진입)로 들어간 뒤 다시 누릅니다.
5. 진행 막대가 100%가 될 때까지 기다립니다(약 1분). 끝나면 보드가 자동으로 재부팅됩니다.

- 저장된 Wi-Fi 정보는 그대로 남습니다. 펌웨어를 업데이트할 때도 Wi-Fi를 다시 설정할 필요가 없습니다.
- 처음부터 다시 설정하고 싶으면 **전체 지우기**를 켜고 올립니다.

### 4.3 다른 방법: 펌웨어 파일을 직접 올리기

웹 플래셔에 접속할 수 없을 때 쓰는 방법입니다.
펌웨어 파일 **`pocket-esp-ai-pcb-esp32c3.bin`** 을 [Releases 페이지](https://github.com/worynim/AI_ChatBot_Board/releases)에서 내려받습니다.

1. ESP32-C3를 USB로 PC에 연결합니다.
2. 브라우저에서 [ESP Tool (esptool-js)](https://espressif.github.io/esptool-js/)에 접속합니다.
3. **Baudrate**를 `460800`으로 두고 **Connect**를 누릅니다.
4. 포트 선택 창에서 ESP32-C3를 고릅니다. macOS에서는 "USB JTAG/serial debug unit", Windows에서는 "USB 직렬 장치(COMx)"로 보입니다.
   - 목록에 없으면 [7.6 다운로드 모드](#76-업로드가-안-될-때-다운로드-모드로-강제-진입)로 들어간 뒤 다시 Connect를 누릅니다.
5. (처음 올리거나 문제가 있을 때) **Erase Flash**를 눌러 기존 내용을 지웁니다. 저장된 Wi-Fi 정보도 함께 지워집니다.
6. **Flash Address**에 **`0x0`** 을 입력하고, 파일에 `pocket-esp-ai-pcb-esp32c3.bin`을 고릅니다.
   - 주소를 `0x0`이 아닌 값(예: `0x10000`)으로 쓰면 부팅되지 않습니다.
   - 이 파일은 설정 저장 영역까지 덮어쓰므로, **업데이트할 때도 저장된 Wi-Fi 정보가 지워집니다.** 업로드 후 Wi-Fi를 다시 설정하세요.
7. **Program**을 누르고 진행 막대가 100%가 될 때까지 기다립니다(약 1분).
8. **Disconnect**를 누른 뒤 보드의 RESET 버튼을 누르거나 USB를 뽑았다 다시 꽂습니다.

### 4.4 성공 확인

- OLED에 **눈 애니메이션**이 나타나고, 아래쪽에 상태 문구가 표시됩니다.
- 처음에는 Wi-Fi 정보가 없어서 Wi-Fi 설정 모드로 들어가고, 스피커에서 영어 안내 음성이 나옵니다.
- 이어서 [8. 첫 실행 및 설정](#8-첫-실행-및-설정)을 따라 Wi-Fi를 연결합니다.

> 기기 화면과 안내 음성은 **영어**입니다. AI와의 대화는 한국어로 할 수 있습니다.

---

## 5. 펌웨어 빌드 환경 설치

> 이 장부터는 **펌웨어를 직접 수정하거나 빌드하려는 경우**에만 필요합니다. 업로드만 할 거라면 [4장](#4-펌웨어-업로드--쉬운-방법-추천)으로 충분합니다.

펌웨어는 Espressif의 공식 개발 도구 **ESP-IDF**로 빌드합니다.

| 항목 | 내용 |
| --- | --- |
| 검증된 버전 | **ESP-IDF v6.1** (원본은 v5.5.2로 빌드) |
| 지원 OS | Windows 10/11, macOS, Linux |
| 필요 용량 | 약 5GB (ESP-IDF + 빌드 결과) |
| 첫 빌드 시간 | 10~20분 (PC 성능과 인터넷 속도에 따라 다름) |

설치 방법은 두 가지입니다. **처음이라면 A(VS Code)를 추천합니다.**

### A. VS Code 확장으로 설치 (추천)

1. [Visual Studio Code](https://code.visualstudio.com/)를 설치합니다.
2. VS Code 왼쪽 **확장(Extensions)** 탭에서 `ESP-IDF`를 검색해 **Espressif Systems**의 확장을 설치합니다.
3. `Ctrl+Shift+P`(macOS는 `Cmd+Shift+P`) → `ESP-IDF: Configure ESP-IDF Extension`을 실행합니다.
4. 설치 마법사에서 다음과 같이 고릅니다.
   - 버전: **v6.1**
   - 타겟: **esp32c3** 포함
   - 설치 위치: 경로에 한글·공백이 없는 곳. **Windows에서 사용자 이름이 한글이면** 기본 위치(사용자 폴더)에서 오류가 나므로 `C:\esp`처럼 짧은 영문 경로로 바꿉니다.
5. 설치가 끝날 때까지 기다립니다(수십 분 걸릴 수 있습니다).
6. 설치 후 `ESP-IDF: Select Current ESP-IDF Version`에서 **v6.1**이 선택되어 있는지 확인합니다.

### B. ESP-IDF 직접 설치 (명령줄 사용자)

[ESP-IDF 공식 설치 문서](https://docs.espressif.com/projects/esp-idf/en/latest/esp32c3/get-started/index.html)를 따라 v6.1을 설치합니다.
Windows는 공식 설치 프로그램(EIM)을 쓰면 **"ESP-IDF 터미널"** 바로가기가 생깁니다.

### 소스 받기

```bash
git clone https://github.com/worynim/AI_ChatBot_Board.git
cd AI_ChatBot_Board/AI-ChatBot
```

이 저장소에는 같은 보드를 쓰는 여러 프로젝트가 들어 있습니다. AI 챗봇 펌웨어는 `AI-ChatBot/` 폴더입니다.
이 문서의 명령은 모두 `AI-ChatBot/` 폴더를 기준으로 합니다.

> ⚠️ 프로젝트 경로에 **한글이나 공백이 없도록** 하세요. 빌드 오류의 흔한 원인입니다.

---

## 6. 펌웨어 빌드

### 6.1 빌드 원리 (먼저 읽어 주세요)

이 프로젝트는 여러 보드를 지원하는 xiaozhi-esp32 소스를 사용합니다.
그래서 **어떤 보드용으로 빌드할지**와 보드별 옵션(웨이크워드, 언어, 메모리 설정 등)을 `sdkconfig` 파일에 넣어야 합니다.

- 보드 설정: `xiaozhi-esp32/main/boards/pocket-wall-e-c3/config.json`
- 이 설정을 `sdkconfig`에 넣고 빌드까지 해 주는 스크립트: `scripts/release.py`

**처음 빌드할 때는 반드시 `release.py`로 빌드해야 합니다.**
VS Code의 빌드 버튼만 누르면 보드 설정이 빠진 기본값으로 빌드되어, 화면이 안 나오거나 정상 동작하지 않습니다.
(`sdkconfig`는 git에 포함되지 않으므로 소스를 처음 받으면 없습니다.)

### 6.2 ESP-IDF 터미널 열기

`release.py`는 ESP-IDF 환경이 잡힌 터미널에서 실행해야 합니다.

| 환경 | 방법 |
| --- | --- |
| VS Code | `Ctrl/Cmd+Shift+P` → `ESP-IDF: Open ESP-IDF Terminal` |
| Windows (EIM 설치) | 시작 메뉴의 **ESP-IDF 6.1 PowerShell** (또는 CMD) |
| macOS / Linux | 설치 폴더의 `export.sh`를 불러옴: `. ~/esp/esp-idf/export.sh` (설치 경로에 맞게) |

제대로 열렸는지 확인합니다. 버전이 출력되면 됩니다.

```bash
idf.py --version
```

### 6.3 첫 빌드 (release.py)

```bash
cd xiaozhi-esp32
python scripts/release.py pocket-wall-e-c3 --name pocket-wall-e-c3-pocket-esp-ai-by-huy-vector-en
```

이 명령이 하는 일:

1. 타겟을 `esp32c3`로 설정하고 `sdkconfig`를 새로 만듭니다.
2. `config.json`의 보드 설정을 `sdkconfig`에 추가합니다.
3. 필요한 라이브러리(`managed_components/`)를 인터넷에서 내려받습니다. **첫 빌드는 인터넷 연결이 필요합니다.**
4. 펌웨어를 빌드하고, 업로드용 단일 파일을 만듭니다.

성공하면 마지막에 다음과 같이 나옵니다.

```
zip bin to releases/v2.4.0_pocket-wall-e-c3-pocket-esp-ai-by-huy-vector-en.zip done
```

빌드 결과물:

| 파일 | 용도 |
| --- | --- |
| `build/merged-binary.bin` | **업로드용 단일 파일** (주소 `0x0`에 씀). 다른 사람에게 배포할 때도 이 파일 하나면 됩니다. |
| `releases/v2.4.0_...zip` | 위 파일을 압축한 것 |
| `build/flash_args` 등 | `idf.py flash`가 사용하는 분할 파일들 |

> ⚠️ `release.py`는 `releases/` 폴더에 같은 이름의 zip이 있으면 **빌드를 건너뜁니다**
> (`Skipping ... because ... already exists`). 다시 빌드하려면 zip을 지우고 실행하세요.
>
> ```bash
> rm releases/*.zip          # Windows PowerShell: Remove-Item releases\*.zip
> ```

### 6.4 코드 수정 후 다시 빌드

| 수정한 파일 | 빌드 방법 |
| --- | --- |
| `.c`, `.cc`, `.h` (예: `config.h` 핀 번호) | VS Code 빌드 버튼, 또는 `idf.py build` |
| `config.json` (웨이크워드, 언어, Wi-Fi 버퍼 등) | releases zip을 지우고 **`release.py`를 다시 실행** |

VS Code에서 빌드할 때:

1. **File → Open Folder**로 `xiaozhi-esp32` 폴더를 엽니다. (저장소 최상위 폴더가 아닙니다. `CMakeLists.txt`가 있는 폴더여야 확장이 인식합니다.)
2. 하단 상태바의 🔧(Build) 버튼을 누릅니다.

> ⚠️ VS Code에서 **`ESP-IDF: Set Espressif Device Target`은 실행하지 마세요.** `sdkconfig`가 초기화되어 보드 설정이 사라집니다. 실수로 실행했다면 5.3을 다시 하세요.

---

## 7. ESP32-C3에 업로드

### 7.1 보드 연결과 포트 확인

ESP32-C3 SuperMini는 칩에 USB가 내장되어 있어 **별도 드라이버가 필요 없습니다.**
**데이터 전송이 되는 USB-C 케이블**로 PC에 연결합니다(충전 전용 케이블은 안 됩니다).

| OS | 포트 이름 | 확인 방법 |
| --- | --- | --- |
| Windows | `COM3`, `COM5` 등 | 장치 관리자 → 포트(COM & LPT) → "USB 직렬 장치" |
| macOS | `/dev/cu.usbmodemXXXX` | 터미널에서 `ls /dev/cu.usbmodem*` |
| Linux | `/dev/ttyACM0` | 터미널에서 `ls /dev/ttyACM*` |

보드를 뺐다 꽂았을 때 **사라졌다 다시 나타나는 포트**가 ESP32-C3입니다.

> Linux에서 권한 오류가 나면: `sudo usermod -aG dialout $USER` 실행 후 로그아웃했다가 다시 로그인하세요.

### 7.2 방법 A — 웹 플래셔 (가장 쉬움)

미리 빌드된 펌웨어를 **Chrome 또는 Edge** 브라우저로 올립니다. 빌드 환경이나 프로그램 설치가 필요 없습니다.

1. 브라우저에서 **[AI ChatBot Board 웹 플래셔](https://worynim.github.io/AI_ChatBot_Board/)** 에 접속합니다.
2. **AI 챗봇**을 고르고 **업로드 시작**을 누른 뒤, 포트 선택 창에서 ESP32-C3를 고릅니다.
3. 진행 막대가 100%가 될 때까지 기다립니다(약 1분). 끝나면 보드가 자동으로 재부팅됩니다.

자세한 순서는 [4.2 웹 플래셔로 업로드](#42-웹-플래셔로-업로드)를 보세요.

> 웹 플래셔는 **배포된 펌웨어**를 올립니다. 내가 직접 수정·빌드한 펌웨어를 올리려면 아래 방법 B~D를 쓰세요.

### 7.3 방법 B — VS Code

1. `xiaozhi-esp32` 폴더를 연 상태에서, 하단 상태바의 🔌(포트) 아이콘을 누르거나
   `ESP-IDF: Select Port to Use (COM, tty, usbserial)`를 실행해 포트를 고릅니다.
2. 처음 업로드할 때 업로드 방식을 물으면 **UART**를 고릅니다.
3. ⚡(Flash) 버튼을 누릅니다. 빌드부터 업로드, 로그 보기까지 한 번에 하려면 🔥(Build, Flash and Monitor) 버튼을 누릅니다.
4. 터미널에 `Hash of data verified.`가 나오고 `Hard resetting...`으로 끝나면 성공입니다.

### 7.4 방법 C — 명령줄 (idf.py)

ESP-IDF 터미널에서:

```bash
cd xiaozhi-esp32
idf.py -p <포트> flash
```

예: `idf.py -p COM5 flash`, `idf.py -p /dev/cu.usbmodem1101 flash`

업로드 후 바로 시리얼 로그를 보려면:

```bash
idf.py -p <포트> flash monitor
```

모니터는 `Ctrl+]`로 종료합니다.

### 7.5 방법 D — 단일 파일(merged-binary.bin)로 업로드

`release.py`로 빌드하면 `build/merged-binary.bin`이 만들어집니다. 이 파일 하나를 주소 `0x0`에 쓰면 됩니다.
웹 브라우저로 올리려면 [4.3](#43-다른-방법-펌웨어-파일을-직접-올리기)과 같은 방법으로 이 파일을 고르세요. 명령줄로 올리려면:

```bash
pip install esptool
python -m esptool --chip esp32c3 -p <포트> -b 460800 write-flash 0x0 build/merged-binary.bin
```

> esptool v4 이하에서는 `write-flash` 대신 `write_flash`를 쓰세요.

이 방법은 저장된 Wi-Fi 정보까지 지웁니다. Wi-Fi 정보를 유지하면서 업데이트하려면 방법 B나 C(`idf.py flash`)를 쓰세요.

VS Code 빌드만 했다면 `merged-binary.bin`이 없습니다. ESP-IDF 터미널에서 `idf.py merge-bin`을 실행하면 만들어집니다.

### 7.6 업로드가 안 될 때: 다운로드 모드로 강제 진입

펌웨어가 부팅 직후 멈추거나 재부팅을 반복하면 USB 포트가 잡히지 않거나 `Failed to connect` 오류가 납니다.
이때는 칩을 다운로드 모드로 강제로 넣습니다.

1. ESP32-C3 SuperMini 보드의 **BOOT 버튼(GPIO9)** 을 누른 채로 (PCB에 실장한 상태에서도 누를 수 있습니다)
2. **RESET 버튼**을 한 번 눌렀다 뗍니다. (또는 BOOT를 누른 채 USB를 꽂습니다.)
3. BOOT 버튼에서 손을 뗍니다.
4. 다시 업로드합니다. 업로드 후에는 RESET을 눌러야 새 펌웨어가 실행됩니다.

> ⚠️ PCB의 기능 버튼(G0)은 BOOT 버튼이 아닙니다. ESP32-C3의 다운로드 모드 핀은 **GPIO9**입니다.
### 7.7 완전 초기화 (선택)

저장된 Wi-Fi 정보와 설정까지 모두 지우고 새로 설치하려면 업로드 전에 플래시를 지웁니다.

```bash
idf.py -p <포트> erase-flash
```

---

## 8. 첫 실행 및 설정

### 8.1 Wi-Fi 연결

1. 처음 켜면 Wi-Fi 정보가 없어 **설정 모드**로 들어갑니다. OLED와 음성으로 안내가 나옵니다.
2. 휴대폰이나 PC에서 **`AI-ChatBot-XXXX`** 이름의 Wi-Fi에 접속합니다. (XXXX는 기기마다 다른 4자리)
3. 설정 페이지가 자동으로 열리지 않으면 브라우저에서 **http://192.168.4.1** 에 접속합니다.
4. 집 Wi-Fi(**2.4GHz**)를 고르고 비밀번호를 입력합니다. ESP32-C3는 5GHz Wi-Fi를 지원하지 않습니다.
5. 기기가 재시작하고 Wi-Fi에 연결됩니다.

Wi-Fi를 바꾸려면 기능 버튼(G0)을 **길게** 눌러 설정 모드로 다시 들어갑니다.

### 8.2 기기 등록 (XiaoZhi 콘솔)

1. Wi-Fi에 연결되면 기기가 **6자리 인증 코드**를 말하고 OLED에 표시합니다.
2. [xiaozhi.me](https://xiaozhi.me)에 가입하고 로그인한 뒤 **콘솔**에서 에이전트를 만듭니다.
3. 에이전트에 **기기 추가**를 하고 6자리 코드를 입력합니다.
4. 에이전트 설정에서 목소리(음색), 대화 언어, 캐릭터 소개(성격·말투)를 바꿀 수 있습니다. 바꾼 뒤에는 기기를 재시작하세요.

### 8.3 사용하기

- **"Hi ESP"** 라고 부르거나 기능 버튼(G0)을 짧게 눌러 대화를 시작합니다.
- AI가 말하는 중에 버튼을 누르면 대답을 멈춥니다.

---

## 9. 문제 해결

| 증상 | 원인과 해결 |
| --- | --- |
| PC에서 포트가 안 보임 | 데이터 케이블인지 확인, USB 허브 대신 PC에 직접 연결, [7.6](#76-업로드가-안-될-때-다운로드-모드로-강제-진입) 다운로드 모드 |
| 웹 업로드 도구에서 Connect를 눌러도 포트 목록이 비어 있음 | Chrome·Edge인지 확인, 케이블·다운로드 모드 확인. 다른 프로그램(VS Code 모니터, 시리얼 터미널)이 포트를 쓰고 있으면 닫기 |
| 업로드는 됐는데 화면이 안 켜지고 반응 없음 | Flash Address를 `0x0`으로 썼는지 확인. Erase Flash 후 다시 업로드 |
| `Failed to connect to ESP32-C3` | [7.6](#76-업로드가-안-될-때-다운로드-모드로-강제-진입) 다운로드 모드로 진입 후 재시도 |
| `idf.py: command not found` | ESP-IDF 터미널이 아닌 일반 터미널. [6.2](#62-esp-idf-터미널-열기) 참고 |
| `Skipping ... already exists` 후 빌드 안 됨 | `releases/` 폴더의 zip 삭제 후 재실행 |
| 빌드는 되는데 화면이 안 나오고 이상하게 동작 | 보드 설정 없이 빌드됨. [6.3](#63-첫-빌드-releasepy) `release.py`로 다시 빌드 |
| 계속 재부팅하고 Wi-Fi 설정 모드가 안 뜸 | OLED 미연결 또는 배선 오류 (OLED 초기화 실패 시 재부팅). OLED 배선과 주소(0x3C) 확인 |
| OLED 화면 깨짐·노이즈 | I2C 1MHz 사용 중. SDA/SCL에 2.2k~4.7kΩ 풀업 추가, 또는 `pocket_wall_e_c3.cc`의 `scl_speed_hz`를 `400 * 1000`으로 |
| 화면이 거꾸로 나옴 | `config.h`의 `DISPLAY_MIRROR_X/Y`를 `false`로 (OLED를 정방향으로 실장한 경우) |
| AI 대답이 끊김 | 공유기와 거리, 2.4GHz 신호 세기 확인. 허브 대신 PC 직접 연결 또는 충분한 5V 전원 사용 |
| 마이크가 반응을 안 함 | INMP441 L/R이 GND인지, SD가 G8인지 확인. G8은 일부 SuperMini에서 온보드 LED와 연결되어 있음 |
| 경로 관련 빌드 오류 | 프로젝트 경로에 한글·공백 제거 |

시리얼 로그(`idf.py -p <포트> monitor` 또는 VS Code의 Monitor)를 보면 대부분의 원인을 알 수 있습니다.
