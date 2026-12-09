# Pocket Walkie-Talkie

ESP32-C3 SuperMini 기반 PTT(누르고 말하기) 무전기입니다.
공유기 없이 근처 기기끼리 **ESP-NOW**로 음성을 주고받습니다.

하드웨어는 `../AI-ChatBot`과 같은 보드(AI ChatBot Board)이고, GPIO4 버튼을 채널 변경에 씁니다. 회로도와 BOM은 [`../_Hardware`](../_Hardware)에 있습니다.

## 현재 상태

전체 기능을 구현했고 빌드와 호스트 단위 테스트를 통과했습니다. 실제 기기 2대(A, B)로 양방향 통화를 확인했습니다.

알려진 문제:

- 한쪽 방향(B→A)의 수신 신호가 약합니다(-74~-95 dBm, 반대 방향은 -56~-62 dBm). 그래서 1초에 몇 프레임씩 빠지고, 빠진 자리는 20ms 무음으로 짧게 끊겨 들립니다. 기기가 2대뿐이라 송신 쪽과 수신 쪽 중 어느 쪽 문제인지는 아직 가리지 못했습니다.
- 마이크 감도가 모듈마다 다릅니다. 감도가 높은 모듈은 아주 가까이 크게 말하면 원본 신호가 최대치에 닿습니다. 30cm쯤 떨어져서 말할 때는 닿지 않았습니다.

## 사용법

- **GPIO0 버튼(PTT):** 누르고 있는 동안 송신합니다. 송신 중에는 수신 음성을 재생하지 않습니다.
- **GPIO4 버튼(채널):** 누를 때마다 그룹이 1 → 2 → … → 8 → 1 순으로 바뀝니다. 마지막 그룹은 재부팅 후에도 유지됩니다(NVS).
- **OLED:** `CH` 옆에 그룹 번호를 표시하고, 아래에 상태(`TX` / `RX` / `IDLE`)를 표시합니다. OLED가 없어도 무전기 기능은 동작합니다.
- 같은 그룹에 있는 기기는 모두 서로의 음성을 듣습니다. 암호화는 하지 않습니다.

## 하드웨어

| 항목 | 내용 |
| --- | --- |
| MCU | ESP32-C3 SuperMini (4MB Flash, PSRAM 없음, I2S 컨트롤러 1개) |
| 마이크 | INMP441 (I2S, L/R=GND → 왼쪽 채널) |
| 앰프 | MAX98357A (I2S, 5V 전원) |
| 디스플레이 | SSD1306 0.96" 128×64 OLED (I2C, 0x3C) |
| 버튼 | GPIO0 = PTT, GPIO4 = 채널 변경 (반대쪽 GND, 내부 풀업) |

## 배선

핀 정의는 [main/board_config.h](main/board_config.h)에 있습니다.

| 장치 | 모듈 핀 | ESP32-C3 |
| --- | --- | ---: |
| OLED | SDA | GPIO10 |
| OLED | SCL | GPIO9 |
| INMP441 | SCK/BCLK | GPIO2 |
| INMP441 | WS/LRC | GPIO3 |
| INMP441 | SD | GPIO8 |
| INMP441 | L/R | GND |
| MAX98357A | BCLK | GPIO2 |
| MAX98357A | LRC | GPIO3 |
| MAX98357A | DIN | GPIO1 |
| 버튼 1 | 한쪽 | GPIO0 |
| 버튼 2 (채널 변경) | 한쪽 | GPIO4 |

전원: OLED와 INMP441은 3.3V, MAX98357A는 5V입니다. 모든 모듈은 GND를 공유합니다.

## 결정 사항

- 통신: ESP-NOW (공유기 없이 기기끼리 직접 통신), PTT 반이중
- 채널(GPIO4 버튼): **그룹 번호 방식**. 모든 기기가 같은 Wi-Fi 채널을 씁니다.
  음성 패킷에 그룹 번호를 붙이고, 수신하면 내 그룹 번호와 같은 패킷만 재생합니다.
- 그룹 개수 8개, 고정 Wi-Fi 채널 1 ([main/walkie_config.h](main/walkie_config.h))

## 동작 방식

- 마이크: 16kHz → DC 제거와 AGC([main/mic_dsp.c](main/mic_dsp.c)) → 20ms(320샘플)마다 IMA-ADPCM으로 압축(160바이트)
  - 일부 INMP441 호환 모듈은 데이터를 1비트 일찍 내보내 부호 비트가 잘립니다. 부팅할 때 원본 샘플의 bit 8로 이를 감지하면, 수신 I2S의 1비트 지연(`bit_shift`)을 끕니다.
- 패킷(169바이트, [main/packet.h](main/packet.h)): `'W' 'T' version group seq(2) predictor(2) step_index` + ADPCM
  - 패킷마다 디코더 상태가 들어 있어서, 중간 패킷이 빠져도 다음 패킷을 정상적으로 재생합니다.
- 송신: Wi-Fi 채널 1에서 ESP-NOW broadcast(FF:FF:FF:FF:FF:FF)로 보냅니다. broadcast는 재전송이 없어서 같은 패킷을 두 번 연속 보냅니다.
- 수신: 같은 그룹의 패킷만 큐에 넣고, 같은 seq의 사본은 버립니다. 3프레임(60ms)이 쌓이면 재생을 시작하고, 100ms 동안 패킷이 없거나 그룹이 바뀌면 멈춥니다.
  - seq로 빠진 프레임(최대 4개)을 찾아 그만큼 무음을 넣습니다. 늦게 오거나 중복된 패킷은 버립니다.

| 파일 | 역할 |
| --- | --- |
| `main/main.c` | 송신/재생 태스크, 버튼 처리, 상태와 화면 갱신, 그룹 저장 |
| `main/audio_io.c` | I2S full-duplex |
| `main/radio.c` | Wi-Fi/ESP-NOW |
| `main/display.c` | SSD1306 화면 |
| `main/buttons.c`, `main/debounce.c` | 버튼 폴링과 디바운스 |
| `main/adpcm.c`, `main/packet.c`, `main/mic_dsp.c` | 순수 C 로직 (호스트 테스트 대상) |

## 설계 시 제약

- 마이크와 앰프가 BCLK/WS를 공유합니다. 그래서 입력과 출력의 샘플레이트가 같아야 합니다.
- C3에는 AEC(에코 제거)가 없고 RAM도 적습니다. 그래서 반이중(PTT) 방식이 맞습니다.
- GPIO2와 GPIO8은 스트래핑 핀입니다. GPIO8은 일부 보드에서 온보드 LED와 연결돼 있습니다.
- GPIO4는 JTAG 핀(MTMS)과 겸용이지만, 콘솔과 디버깅은 USB-Serial-JTAG를 쓰므로 일반 GPIO로 사용할 수 있습니다.

## 빌드 / 플래시

빌드 없이 올리려면 Chrome/Edge에서 [웹 플래셔](https://worynim.github.io/AI_ChatBot_Board/)에 접속해 **무전기**를 고릅니다.

직접 빌드할 때는 ESP-IDF 6.1 기준입니다 (EIM으로 설치한 환경).

```sh
source ~/.espressif/tools/activate_idf_v6.1.sh
idf.py set-target esp32c3
idf.py build
idf.py -p /dev/cu.usbmodemXXXX flash monitor
```

## 호스트 단위 테스트

하드웨어와 무관한 모듈(`adpcm`, `packet`, `mic_dsp`, `debounce`)은 PC에서 테스트합니다.

```sh
make -C test/host
```
