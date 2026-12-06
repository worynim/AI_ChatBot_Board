# Pocket Walkie-Talkie 구현 계획

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** ESP32-C3 SuperMini 여러 대가 공유기 없이 ESP-NOW로 음성을 주고받는 PTT 무전기를 만든다. 그룹 번호 8개를 지원한다.

**Architecture:** 마이크 PCM(16kHz)을 20ms 단위로 IMA-ADPCM으로 압축한다. 그룹 번호와 디코더 상태를 담은 헤더를 붙여 Wi-Fi 채널 1에서 ESP-NOW broadcast로 보낸다. 수신 측은 같은 그룹의 패킷만 큐에 쌓았다가 디코딩해 스피커로 재생한다. 하드웨어와 무관한 로직(ADPCM, 패킷, 마이크 DSP, 디바운스)은 순수 C 모듈로 분리해 PC(호스트)에서 테스트한다.

**Tech Stack:** ESP-IDF 6.1 (C), `esp_driver_i2s`(std mode, full-duplex), `esp_wifi` + `esp_now`, `esp_lcd`(SSD1306), FreeRTOS, 호스트 테스트는 macOS `cc` + `make`.

**Spec:** [README.md](../../../README.md)의 "결정 사항"과 "설계 시 제약"

## 확인 필요한 제안 (구현 전 사용자 확인)

이 계획에서 아래 항목은 제가 정한 **제안**입니다. 사용자가 확인한 뒤에 구현을 시작합니다.

1. **음성 압축: IMA-ADPCM 16kHz** (4:1 압축, 약 68kbps). 원시 PCM(256kbps)은 ESP-NOW broadcast로 보내기에는 대역폭이 빠듯하고, Opus는 C3에서 CPU와 플래시 부담이 큽니다.
2. **PTT 동작:** GPIO0 버튼을 누르고 있는 동안만 송신합니다. 송신 중에는 수신 음성을 재생하지 않습니다.
3. **그룹 번호 저장:** 마지막으로 쓴 그룹 번호를 NVS에 저장해 재부팅 후에도 유지합니다.
4. **암호화 없음:** 같은 펌웨어를 쓰고 같은 그룹에 있는 기기는 누구나 수신할 수 있습니다.
5. **OLED 표시:** 그룹 번호를 크게 표시하고, 상태(`TX` / `RX` / `IDLE`)를 함께 표시합니다.

## Global Constraints

- ESP-IDF 6.1, 타깃 `esp32c3`, 언어 C. 환경 활성화: `source ~/.espressif/tools/activate_idf_v6.1.sh`
- Wi-Fi 채널 `WALKIE_WIFI_CHANNEL = 1`, 그룹 개수 `WALKIE_GROUP_COUNT = 8` ([main/walkie_config.h](../../../main/walkie_config.h))
- 핀은 [main/board_config.h](../../../main/board_config.h)만 사용한다. 버튼은 누르면 LOW다(내부 풀업).
- I2S는 마이크와 앰프가 클럭을 공유하므로 입력/출력 샘플레이트가 같다: `WALKIE_SAMPLE_RATE = 16000`
- 프레임 길이: 20ms = `WALKIE_FRAME_SAMPLES = 320` 샘플이고, ADPCM으로 압축하면 160바이트다.
- ESP-NOW 패킷 하나는 `ESP_NOW_MAX_DATA_LEN`(250바이트)을 넘지 않는다.
- 호스트에서 테스트하는 모듈(`adpcm`, `packet`, `mic_dsp`, `debounce`)은 ESP-IDF 헤더를 include하지 않는다.
- 이 폴더는 아직 git 저장소가 아니다. 커밋 단계는 두지 않는다. 커밋은 사용자 승인 후에만 한다.
- 각 Task가 끝나면 README를 현재 상태에 맞게 갱신한다.

## Review Focus

1. **패킷 유실:** 중간 패킷이 빠져도 다음 패킷이 정상 소리로 재생되어야 한다. 각 패킷에 디코더 상태를 담아서 해결한다 → Task 2 `test_packet_decodes_independently`
2. **다른 ESP-NOW 기기의 패킷:** 채널 1의 무관한 ESP-NOW 패킷은 무시해야 한다 → Task 2 `test_parse_rejects_*`
3. **시퀀스 번호 wrap:** 65535 다음 0으로 넘어가도 정상 처리되어야 한다 → Task 2 `test_seq_wraps`
4. **OLED 미연결/고장:** 화면이 없어도 무전기 기능은 동작해야 한다(재부팅 루프 금지) → Task 6 Step 3, Task 7 수동 검증
5. **수신 중 그룹 변경:** 그룹을 바꾸면 이전 그룹 음성은 즉시 멈춰야 한다 → Task 7 수동 검증

---

## File Structure

| 파일 | 책임 |
| --- | --- |
| `main/walkie_config.h` (수정) | 무전기 상수 (채널, 그룹, 샘플레이트, 프레임, 볼륨) |
| `main/adpcm.c/.h` | IMA-ADPCM 인코드/디코드 (순수 C) |
| `main/packet.c/.h` | 음성 패킷 직렬화/검증, 그룹 순환 (순수 C) |
| `main/mic_dsp.c/.h` | INMP441 32bit → 16bit 변환, DC 제거, AGC (순수 C) |
| `main/debounce.c/.h` | 버튼 디바운스 (순수 C) |
| `main/audio_io.c/.h` | I2S full-duplex 초기화, 읽기/쓰기 |
| `main/radio.c/.h` | Wi-Fi/ESP-NOW 초기화, broadcast 송신, 수신 콜백 |
| `main/display.c/.h` | SSD1306 초기화, 그룹/상태 화면 |
| `main/buttons.c/.h` | 버튼 폴링 태스크, 이벤트 큐 |
| `main/main.c` (수정) | 송신/재생 태스크, 상태 관리, NVS 그룹 저장 |
| `test/host/Makefile`, `test/host/test_*.c`, `test/host/check.h` | 호스트 단위 테스트 |

---

### Task 1: 호스트 테스트 환경 + IMA-ADPCM

**Files:**
- Modify: `main/walkie_config.h`
- Create: `main/adpcm.h`, `main/adpcm.c`
- Create: `test/host/check.h`, `test/host/Makefile`, `test/host/test_adpcm.c`

**Interfaces:**
- Produces:
  ```c
  // walkie_config.h 추가
  #define WALKIE_SAMPLE_RATE   16000
  #define WALKIE_FRAME_SAMPLES 320                        // 20ms
  #define WALKIE_ADPCM_BYTES   (WALKIE_FRAME_SAMPLES / 2) // 160

  // adpcm.h
  typedef struct { int16_t predictor; uint8_t step_index; } adpcm_state_t;
  void adpcm_encode(adpcm_state_t *st, const int16_t *pcm, size_t n, uint8_t *out); // out: n/2 바이트, 첫 샘플이 하위 니블
  void adpcm_decode(adpcm_state_t *st, const uint8_t *in, size_t n, int16_t *pcm);  // n = 샘플 수
  ```
  `check.h`: `CHECK(cond)` 매크로는 실패하면 파일, 라인, 조건을 출력하고 실패 카운터를 올린다. `CHECK_SUMMARY()`는 실패가 있으면 `return 1`, 없으면 `return 0`이다.
  `Makefile`: `make -C test/host`는 `test_*.c`를 각각 `../../main/*.c`(하드웨어 모듈 제외)와 함께 `cc -std=c11 -Wall -Werror -I../../main`으로 빌드하고 모두 실행한다. 하나라도 실패하면 non-zero로 끝난다.

- [ ] **Step 1: 실패하는 테스트 작성** (`test/host/test_adpcm.c`)
  - `test_frame_size`: 320샘플을 인코딩하면 출력이 정확히 160바이트다(161번째 바이트 sentinel이 그대로 남아 있다).
  - `test_sine_roundtrip`: 1kHz 사인파(진폭 8000) 320샘플을 인코딩/디코딩한다. 첫 32샘플을 뺀 SNR ≥ 20dB.
  - `test_silence`: 0 입력을 디코딩하면 모든 샘플이 |x| ≤ 16이다.
  - `test_clamp`: ±32767 구형파를 인코딩/디코딩해도 크래시가 없고, step_index는 0..88 범위를 지킨다.
- [ ] **Step 2: 실패 확인** — `make -C test/host` → 링크 에러(`adpcm_encode` undefined)
- [ ] **Step 3: 구현** — 표준 IMA-ADPCM(step 테이블 89개, index 테이블 16개). 예측값은 int16 범위로, step_index는 0..88로 클램프한다.
- [ ] **Step 4: 통과 확인** — `make -C test/host` → 모든 테스트 PASS, exit 0

---

### Task 2: 음성 패킷 포맷 + 그룹 순환

**Files:**
- Create: `main/packet.h`, `main/packet.c`, `test/host/test_packet.c`

**Interfaces:**
- Consumes: `adpcm_state_t`, `WALKIE_ADPCM_BYTES`, `WALKIE_GROUP_COUNT`
- Produces:
  ```c
  #define PACKET_MAGIC0 'W'
  #define PACKET_MAGIC1 'T'
  #define PACKET_VERSION 1
  #define PACKET_HEADER_BYTES 9
  #define PACKET_BYTES (PACKET_HEADER_BYTES + WALKIE_ADPCM_BYTES) // 169

  typedef struct {
      uint8_t group;              // 0..WALKIE_GROUP_COUNT-1
      uint16_t seq;
      adpcm_state_t state;        // 이 프레임 첫 샘플 직전의 인코더 상태
      const uint8_t *payload;     // parse 시 입력 버퍼 내부를 가리킴
  } voice_packet_t;

  size_t packet_build(uint8_t *buf, size_t cap, const voice_packet_t *pkt); // 실패 시 0
  bool packet_parse(const uint8_t *buf, size_t len, voice_packet_t *out);
  uint8_t group_next(uint8_t group); // (group + 1) % WALKIE_GROUP_COUNT
  ```
  바이트 배치(리틀엔디언): `[0]'W' [1]'T' [2]version [3]group [4..5]seq [6..7]predictor [8]step_index [9..168]ADPCM`

- [ ] **Step 1: 실패하는 테스트 작성** (`test/host/test_packet.c`)
  - `test_build_parse_roundtrip`: group=5, seq=1234, state={-1200, 40}을 build한 뒤 parse하면 필드가 같고, 길이는 169다.
  - `test_build_rejects_small_buffer`: cap=168이면 0을 반환한다.
  - `test_parse_rejects_bad_magic`, `test_parse_rejects_bad_version`, `test_parse_rejects_wrong_length`(168, 170), `test_parse_rejects_group_out_of_range`(group=8) → 모두 false
  - `test_seq_wraps`: seq=65535 roundtrip이 정상이다.
  - `test_packet_decodes_independently`: 1kHz 사인 3프레임을 연속 인코딩해 패킷 3개를 만든다. 3번째 패킷만 그 헤더 state로 디코딩한 결과가 1→2→3 순서로 디코딩한 3번째 프레임 결과와 같다.
  - `test_group_next`: 0→1, 6→7, 7→0
- [ ] **Step 2: 실패 확인** — `make -C test/host` → 링크 에러
- [ ] **Step 3: 구현** — `packet.c`에 위 함수 구현
- [ ] **Step 4: 통과 확인** — `make -C test/host` → PASS

---

### Task 3: 마이크 DSP (DC 제거 + AGC)

기존 `POCKET-ESP-AI-PROJECT/.../pocket_wall_e_c3.cc`의 `PocketAudioCodec::Read` 로직을 C로 옮긴다.

**Files:**
- Create: `main/mic_dsp.h`, `main/mic_dsp.c`, `test/host/test_mic_dsp.c`

**Interfaces:**
- Produces:
  ```c
  typedef struct { int32_t prev_in, prev_out, gain_q12; } mic_dsp_t;
  void mic_dsp_init(mic_dsp_t *d);                       // gain_q12 = 4096
  void mic_dsp_process(mic_dsp_t *d, const int32_t *raw, int16_t *out, size_t n);
  ```
  값은 원본과 같다: `raw >> 14`, 고역통과 계수 32604(Q15), 목표 피크 14000, 게인 범위 2048..24576(Q12), 게인을 내릴 때는 `(g + t*3)/4`, 올릴 때는 `(g*7 + t)/8`.

- [ ] **Step 1: 실패하는 테스트 작성**
  - `test_dc_removed`: 상수 raw(=1000<<14) 3200샘플을 처리하면 마지막 320샘플 평균 |mean| < 50이다.
  - `test_no_overflow`: 최대 진폭 구형파(raw = ±(1<<30))를 넣어도 출력이 int16 범위이고 크래시가 없다.
  - `test_gain_bounded`: 어떤 입력에도 처리 후 `gain_q12`가 2048..24576 범위에 있다.
- [ ] **Step 2: 실패 확인** — `make -C test/host` → 링크 에러
- [ ] **Step 3: 구현**
- [ ] **Step 4: 통과 확인** — `make -C test/host` → PASS

---

### Task 4: 오디오 I/O (I2S full-duplex) — 하드웨어

**Files:**
- Modify: `main/walkie_config.h` (`#define WALKIE_SPEAKER_VOLUME 70  // 0..100`)
- Create: `main/audio_io.h`, `main/audio_io.c`
- Modify: `main/main.c` (임시 검증 코드), `main/CMakeLists.txt`

**Interfaces:**
- Consumes: `mic_dsp_*`, `board_config.h` 핀, `WALKIE_SAMPLE_RATE`
- Produces:
  ```c
  esp_err_t audio_io_init(void);
  int audio_io_read(int16_t *pcm, size_t n);        // 블로킹, mic_dsp 적용, 읽은 샘플 수
  int audio_io_write(const int16_t *pcm, size_t n); // 블로킹, 볼륨 적용 후 32bit로 출력
  ```
  I2S 설정은 기존 `NoAudioCodecDuplex`와 같다. `i2s_new_channel(&cfg, &tx, &rx)`, std mode, 32bit, MONO, `I2S_STD_SLOT_LEFT`, `auto_clear_after_cb = true`(쓰지 않는 동안 0 출력). DMA는 `dma_frame_num = 320`, `dma_desc_num = 4`로 둔다.
  `main/CMakeLists.txt`의 `REQUIRES`에 `esp_driver_i2s`를 추가한다. `SRCS`에는 지금까지 만든 모듈을 모두 넣는다.

- [ ] **Step 1: 구현** — `audio_io.c`
- [ ] **Step 2: 임시 검증 코드** — `app_main`에서 1kHz 톤을 0.5초 출력한 뒤, 1초마다 마이크 RMS를 `ESP_LOGI`로 출력한다.
- [ ] **Step 3: 빌드** — `idf.py build` → 성공
- [ ] **Step 4: 실기 확인(사용자)** — `idf.py -p PORT flash monitor`. 부팅할 때 톤이 들리고, 말하면 RMS가 조용할 때보다 확실히 커지는지 확인한다.

---

### Task 5: ESP-NOW 라디오 — 하드웨어

**Files:**
- Create: `main/radio.h`, `main/radio.c`
- Modify: `main/main.c` (임시 검증 코드), `main/CMakeLists.txt` (`esp_wifi`, `nvs_flash`, `esp_netif`, `esp_event`)

**Interfaces:**
- Produces:
  ```c
  typedef void (*radio_rx_cb_t)(const uint8_t *data, int len); // Wi-Fi 태스크 컨텍스트에서 호출됨
  esp_err_t radio_init(radio_rx_cb_t cb); // NVS 초기화 포함, STA 모드, 채널 고정, broadcast peer 추가
  esp_err_t radio_send(const uint8_t *data, size_t len); // FF:FF:FF:FF:FF:FF로 전송
  ```
  STA 모드로 동작하고 AP에는 연결하지 않는다. `esp_wifi_set_channel(WALKIE_WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE)`, 지연을 줄이기 위해 `esp_wifi_set_ps(WIFI_PS_NONE)`. broadcast peer는 `channel = WALKIE_WIFI_CHANNEL`, `encrypt = false`로 추가한다.

- [ ] **Step 1: 구현** — `radio.c`
- [ ] **Step 2: 임시 검증 코드** — 1초마다 `"ping <n>"`을 보내고, 받은 내용과 길이를 로그로 출력한다.
- [ ] **Step 3: 빌드** — `idf.py build` → 성공
- [ ] **Step 4: 실기 확인(사용자, 기기 2대)** — 두 기기의 모니터 로그에 상대방 ping이 보이는지 확인한다.

---

### Task 6: 디스플레이 + 버튼 — 하드웨어

**Files:**
- Create: `main/display.h`, `main/display.c`, `main/debounce.h`, `main/debounce.c`, `main/buttons.h`, `main/buttons.c`, `test/host/test_debounce.c`
- Modify: `main/CMakeLists.txt` (`esp_lcd`, `esp_driver_i2c`, `esp_driver_gpio`)

**Interfaces:**
- Produces:
  ```c
  // debounce.h (순수 C)
  typedef enum { DEBOUNCE_NONE, DEBOUNCE_PRESSED, DEBOUNCE_RELEASED } debounce_event_t;
  typedef struct { bool stable; uint8_t count; } debounce_t;   // stable=false: 안 눌림
  debounce_event_t debounce_update(debounce_t *d, bool raw_pressed); // 같은 값이 3회 연속이면 상태 변경

  // buttons.h
  typedef enum { BTN_PTT_DOWN, BTN_PTT_UP, BTN_GROUP } button_event_t; // GROUP: GPIO4를 누른 순간
  esp_err_t buttons_init(QueueHandle_t events); // 10ms 주기 폴링 태스크

  // display.h
  typedef enum { WALKIE_IDLE, WALKIE_TX, WALKIE_RX } walkie_state_t;
  esp_err_t display_init(void);  // 실패해도 abort하지 않고 에러 반환
  void display_show(uint8_t group, walkie_state_t state); // init 실패 시 no-op, 화면에는 group+1(1..8) 표시
  ```
  디스플레이 설정은 기존 `PocketWallEC3Board::InitializeDisplay`와 같다(0x3C, 1MHz, invert_color, `esp_lcd_panel_mirror(true, true)`). 128×64 1bpp 프레임버퍼(1024바이트, SSD1306 페이지 형식)에 그린 뒤 `esp_lcd_panel_draw_bitmap`으로 전송한다. 글꼴은 숫자와 `CH TXRIDLE` 문자만 담은 내장 5×7 비트맵을 쓴다. 그룹 번호는 4배 확대해 그린다.

- [ ] **Step 1: 실패하는 테스트 작성** (`test/host/test_debounce.c`)
  - `test_press_after_three`: raw=true를 2회 넣으면 NONE, 3회째에 PRESSED가 나온다.
  - `test_glitch_ignored`: true, true, false, true, true를 넣으면 PRESSED가 나오지 않는다.
  - `test_release`: 눌린 상태에서 false를 3회 넣으면 RELEASED가 나온다.
- [ ] **Step 2: 실패 확인 → 구현 → 통과 확인** — `make -C test/host`
- [ ] **Step 3: display/buttons 구현** — `ESP_ERROR_CHECK`를 쓰지 말고, 에러가 나면 로그만 남기고 반환한다.
- [ ] **Step 4: 빌드** — `idf.py build` → 성공

---

### Task 7: 무전기 통합 (main.c)

**Files:**
- Modify: `main/main.c` (임시 검증 코드 제거), `main/CMakeLists.txt`
- Modify: `README.md` (현재 상태, 사용법)

**Interfaces:**
- Consumes: Task 1–6의 모든 공개 함수
- 동작:
  - **NVS:** 키 `"group"`(namespace `"walkie"`)에서 그룹을 읽는다. 없거나 범위를 벗어나면 0을 쓴다. GROUP 이벤트가 오면 `group_next` 후 저장한다.
  - **tx_task:** 마이크를 항상 20ms씩 읽는다(I2S 데이터가 쌓여 오래된 소리가 나가지 않게). PTT를 누르고 있을 때만 인코딩 → `packet_build` → `radio_send`한다. 인코더 state는 PTT를 누를 때 `{0, 0}`으로 초기화한다. 각 프레임을 인코딩하기 직전의 state를 패킷 헤더에 넣는다. seq는 계속 증가시킨다.
  - **수신 콜백:** `packet_parse` 실패, 다른 그룹, 송신 중인 경우는 버린다. 통과한 패킷은 169바이트 그대로 큐(깊이 8)에 `xQueueSend(..., 0)`로 넣는다. 큐가 가득 차면 버린다.
  - **play_task:** 큐에 3개 이상 쌓이면 재생을 시작한다(60ms 지터 버퍼). 꺼낸 패킷을 헤더 state로 디코딩해 `audio_io_write`로 출력한다. 100ms 동안 패킷이 없으면 재생을 멈추고 다시 3개가 쌓일 때까지 기다린다.
  - **PTT 시작 또는 그룹 변경:** 수신 큐를 비운다(`xQueueReset`).
  - **화면:** 상태가 바뀌거나 그룹이 바뀔 때만 `display_show`를 호출한다. PTT를 누른 동안은 TX, 마지막 수신 후 200ms 이내면 RX, 그 외에는 IDLE이다.

- [ ] **Step 1: 구현**
- [ ] **Step 2: 호스트 테스트 + 빌드** — `make -C test/host` → PASS, `idf.py build` → 성공
- [ ] **Step 3: 실기 확인(사용자, 기기 2대)**
  - 같은 그룹: A의 PTT를 누르고 말하면 B에서 들리고, B 화면에 RX가 표시된다. 놓으면 0.2초 안에 IDLE이 된다.
  - 다른 그룹: B의 그룹을 바꾸면 A의 소리가 즉시 멈추고, 이후 A가 말해도 들리지 않는다.
  - 재부팅 후 그룹 번호가 유지된다.
  - 두 기기의 PTT를 동시에 누르면 서로 들리지 않지만, 재부팅이나 멈춤은 없다.
  - OLED 커넥터를 뺀 상태로 부팅해도 무전기 기능은 동작한다.
- [ ] **Step 4: README 갱신** — 현재 상태, 버튼 사용법, 패킷 포맷 요약
