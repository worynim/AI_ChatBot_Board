# Pocket ESP AI 코드 분석 (I2S · AI API · STT · 하드웨어)

> 대상: `POCKET-ESP-AI-PROJECT` (XiaoZhi ESP32 오픈소스 펌웨어 + 커스텀 보드 `pocket-wall-e-c3`)
> 목적: 다른 프로젝트에 기술을 응용하기 위한 참고 문서. 경로는 이 문서 기준 상대경로.

---

## 0. 한눈에 보기

| 항목 | 내용 |
| --- | --- |
| 기반 프로젝트 | [xiaozhi-esp32](xiaozhi-esp32) (ESP-IDF 5.5.2, C++) |
| 커스텀 보드 | [boards/pocket-wall-e-c3](xiaozhi-esp32/main/boards/pocket-wall-e-c3) |
| MCU | ESP32-C3 SuperMini (4MB Flash, PSRAM 없음, I2S 컨트롤러 1개) |
| 마이크 | INMP441 (I2S 디지털 MEMS 마이크) |
| 스피커 앰프 | MAX98357A (I2S DAC + Class-D 앰프) |
| 디스플레이 | SSD1306 0.96" OLED 128×64 (I2C) |
| 웨이크워드 | **"Hi ESP"** – ESP-SR WakeNet9s, **기기 내부(로컬)** 에서 처리 |
| STT / LLM / TTS | **기기에서 하지 않음.** 음성을 Opus로 압축해 서버로 보내고 서버가 처리 |
| 통신 | WebSocket 또는 MQTT(제어) + UDP(음성, AES 암호화) |

### 핵심 포인트 (가장 중요한 오해 정리)

- **STT는 ESP32에서 돌지 않는다.** 기기는 "웨이크워드 감지 → 마이크 PCM 녹음 → Opus 인코딩 → 서버 전송"만 한다.
- 서버(기본값 `https://api.tenclass.net/xiaozhi/ota/`에서 받은 접속 정보)가 **ASR(STT) → LLM → TTS**를 수행하고,
  결과를 JSON 텍스트(`stt`, `llm`, `tts`)와 Opus 음성 바이너리로 돌려준다.
- 따라서 펌웨어 안에는 OpenAI/Gemini 같은 **AI API 키나 HTTP 호출 코드가 없다.** "AI API"는 곧 **XiaoZhi 서버 프로토콜**이다.
- 자신의 AI(예: Claude, Whisper 등)를 붙이려면 ① 이 프로토콜을 구현하는 서버를 직접 두거나(커뮤니티 오픈소스 서버 구현이 존재) ② 기기 펌웨어에서 직접 HTTP API를 호출하도록 바꿔야 한다(4장 참고).

---

## 1. 전체 데이터 흐름

```
[INMP441] --I2S 24kHz/32bit--> PocketAudioCodec::Read()  (DC 제거 + AGC, 16bit로 변환)
     --> AudioService::AudioInputTask (10ms 단위 읽기, 24k→16k 리샘플)
     --> LiteAudioEngine::Feed
            ├─ (대기 중) EspWakeWord → WakeNet "Hi ESP" 감지 → 이벤트
            └─ (대화 중) 60ms(960샘플) 프레임으로 묶음
     --> audio_encode_queue_ --> OpusCodecTask (Opus 16kHz mono 60ms 인코딩)
     --> audio_send_queue_  --> Application --> Protocol::SendAudio --> [서버]

[서버] 처리: STT → LLM → TTS
     <-- JSON: {"type":"stt","text":...} / {"type":"llm","emotion":...} / {"type":"tts","state":...}
     <-- Binary: Opus 음성 (서버 hello에서 지정, 기본 24kHz 60ms)
     --> audio_decode_queue_ --> OpusCodecTask (디코딩) --> audio_playback_queue_
     --> AudioOutputTask --> NoAudioCodec::Write (볼륨 적용, 32bit) --I2S--> [MAX98357A] --> 스피커
```

FreeRTOS 태스크 3개 + 큐 4개로 입출력·코덱·네트워크를 분리한 구조가 핵심이다.
([audio/README.md](xiaozhi-esp32/main/audio/README.md), [audio_service.cc](xiaozhi-esp32/main/audio/audio_service.cc))

| 태스크 | 역할 |
| --- | --- |
| `AudioInputTask` | 코덱에서 PCM 읽기 → 엔진(웨이크워드/업링크)에 공급 |
| `OpusCodecTask` | 업링크 PCM 인코딩, 다운링크 Opus 디코딩 |
| `AudioOutputTask` | 디코딩된 PCM을 코덱으로 출력 |

| 상수 ([audio_service.h](xiaozhi-esp32/main/audio/audio_service.h)) | 값 |
| --- | --- |
| `OPUS_FRAME_DURATION_MS` | 60 |
| `MAX_SEND_PACKETS_IN_QUEUE` / `MAX_DECODE_PACKETS_IN_QUEUE` | 2400/60 = 40 (약 2.4초) |
| `AUDIO_POWER_TIMEOUT_MS` | 15000 (15초 무활동 시 I2S 채널 off) |

---

## 2. I2S 구현

### 2.1 핵심: I2S 1개로 마이크+스피커 동시 사용 (Full-duplex, 클럭 공유)

ESP32-C3에는 I2S 컨트롤러가 **1개**뿐이다. 그래서 INMP441과 MAX98357A가 **BCLK·WS(LRCLK)를 공유**하고
데이터 선만 분리(마이크 `DIN`, 스피커 `DOUT`)한다. 같은 클럭을 쓰므로 **입력/출력 샘플레이트가 반드시 같아야 한다**
(`static_assert`로 강제).

설정 위치: [pocket-wall-e-c3/config.h](xiaozhi-esp32/main/boards/pocket-wall-e-c3/config.h)

```c
#define AUDIO_INPUT_SAMPLE_RATE 24000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000
#define AUDIO_I2S_GPIO_BCLK GPIO_NUM_2   // 공유
#define AUDIO_I2S_GPIO_WS   GPIO_NUM_3   // 공유
#define AUDIO_I2S_GPIO_DOUT GPIO_NUM_1   // → MAX98357A DIN
#define AUDIO_I2S_GPIO_DIN  GPIO_NUM_8   // ← INMP441 SD
```

### 2.2 채널 생성 (`NoAudioCodecDuplex`)

[codecs/no_audio_codec.cc](xiaozhi-esp32/main/audio/codecs/no_audio_codec.cc) — ESP-IDF 5.x 신규 I2S 드라이버(`driver/i2s_std.h`) 사용.

```c
// 한 번의 호출로 TX/RX 채널을 같은 포트에 생성 → full-duplex
i2s_chan_config_t chan_cfg = {
    .id = I2S_NUM_0, .role = I2S_ROLE_MASTER,
    .dma_desc_num = 6, .dma_frame_num = 240,   // AUDIO_CODEC_DMA_*
    .auto_clear_after_cb = true,
};
i2s_new_channel(&chan_cfg, &tx_handle_, &rx_handle_);

i2s_std_config_t std_cfg = {
  .clk_cfg  = { .sample_rate_hz = 24000, .clk_src = I2S_CLK_SRC_DEFAULT,
                .mclk_multiple = I2S_MCLK_MULTIPLE_256 },
  .slot_cfg = { .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,  // 32bit 슬롯
                .slot_mode = I2S_SLOT_MODE_MONO,
                .slot_mask = I2S_STD_SLOT_LEFT,              // 왼쪽 채널만
                .ws_width = 32, .ws_pol = false, .bit_shift = true /* Philips */ },
  .gpio_cfg = { .mclk = I2S_GPIO_UNUSED, .bclk = 2, .ws = 3, .dout = 1, .din = 8 },
};
i2s_channel_init_std_mode(tx_handle_, &std_cfg);
i2s_channel_init_std_mode(rx_handle_, &std_cfg);
```

설정 포인트:

| 항목 | 값 | 이유 |
| --- | --- | --- |
| 모드 | Philips(Standard) I2S, Master | INMP441·MAX98357A 모두 표준 I2S, MCLK 불필요 |
| 비트폭 | 32bit 슬롯 | INMP441은 24bit 데이터를 32bit 슬롯에 실어 보냄 |
| 슬롯 | MONO / LEFT | INMP441 `L/R = GND` → 왼쪽 채널 출력. MAX98357A는 SD핀 미연결 시 기본 (L+R)/2 |
| 샘플레이트 | 24kHz | 서버 TTS 출력(24kHz)과 일치 → 출력 리샘플 불필요. 입력은 소프트웨어로 16kHz 변환 |
| BCLK | 24000 × 32bit × 2ch = 1.536MHz | |

> 참고: 마이크/스피커를 별도 I2S 포트로 쓰는 `NoAudioCodecSimplex`(I2S 2개 있는 ESP32/S3용),
> PDM 마이크용 `NoAudioCodecSimplexPdm`도 같은 파일에 있다. ESP32-S3로 옮기면 Simplex를 쓰는 게 더 자유롭다.

### 2.3 마이크 읽기 + 신호처리 (`PocketAudioCodec::Read`)

[pocket_wall_e_c3.cc](xiaozhi-esp32/main/boards/pocket-wall-e-c3/pocket_wall_e_c3.cc) — 이 보드에서 직접 추가한 부분. **다른 프로젝트에 그대로 가져다 쓰기 좋은 코드.**

1. **32bit → 작업 범위로 시프트**: `raw >> 14` (기본 구현은 `>> 12`. 14로 키워 감도를 낮추고 AGC로 보정)
2. **DC 제거 1차 하이패스 필터** (고정소수점 Q15)
   `y[n] = x[n] - x[n-1] + a·y[n-1]`, `a = 32604/32768 ≈ 0.995` → 차단주파수 약 19Hz @24kHz
3. **블록 단위 AGC** (Q12 고정소수점, 4096 = 1.0배)
   - 목표 피크 14000 (≈ -7.4 dBFS), 게인 범위 0.5배 ~ 6배
   - 게인을 줄일 때 빠르게(새 값 3/4 반영, attack), 키울 때 느리게(1/8 반영, release)
4. **int16 클리핑** 후 반환

```cpp
const int32_t input = raw[i] >> 14;
const int32_t hp = input - prev_in + (int32_t)(((int64_t)prev_out * 32604) >> 15);
...
int32_t target = (14000LL << 12) / peak;            // 목표 게인
target = clamp(target, 2048, 24576);                // 0.5x ~ 6x
gain = (target < gain) ? (gain + target*3)/4        // 빠른 감소
                       : (gain*7 + target)/8;       // 느린 증가
out = clamp(((int64_t)hp * gain) >> 12, INT16_MIN, INT16_MAX);
```

### 2.4 스피커 쓰기 (`NoAudioCodec::Write`)

- 16bit PCM × `volume_factor`(0~65536) → 32bit로 확장해 `i2s_channel_write`
- 볼륨 곡선: `factor = (volume/100)^2 × 65536` (제곱 곡선 → 귀에 자연스러운 음량 변화)
- 볼륨은 NVS(`audio/output_volume`)에 저장, 기본 70

### 2.5 리샘플링

[audio_service.cc](xiaozhi-esp32/main/audio/audio_service.cc) — `esp_audio_effects`의 `esp_ae_rate_cvt` 사용

- 입력: 코덱 24kHz → **16kHz** (WakeNet과 서버 업링크 모두 16kHz 요구)
- 출력: 서버 hello의 `sample_rate`가 코덱 출력과 다르면 디코딩 후 자동 리샘플

### 2.6 응용 시 체크리스트

- INMP441 `L/R` 핀 상태와 `slot_mask`를 반드시 맞출 것 (GND=LEFT, VDD=RIGHT)
- 클럭 공유 시 입/출력 샘플레이트 동일해야 함
- `i2s_channel_enable/disable`는 `EnableInput/EnableOutput`에서 수행, 15초 무활동이면 꺼짐
- 녹음이 너무 작으면 시프트 값(`>> 14`)과 AGC 목표값을 조정

---

## 3. STT (음성 인식) 구현

### 3.1 기기 쪽: 웨이크워드만 로컬 처리

| 단계 | 코드 | 설명 |
| --- | --- | --- |
| 엔진 선택 | [audio_service.cc](xiaozhi-esp32/main/audio/audio_service.cc) `Initialize` | S3/P4 → `AfeAudioEngine`(AEC/VAD 포함), **C3 → `LiteAudioEngine`** (AEC·VAD 없음) |
| 웨이크워드 | [wake_words/esp_wake_word.cc](xiaozhi-esp32/main/audio/wake_words/esp_wake_word.cc) | ESP-SR WakeNet, `DET_MODE_95`, 모델은 `model` 파티션에서 로드 |
| 모델 선택 | [config.json](xiaozhi-esp32/main/boards/pocket-wall-e-c3/config.json) | `CONFIG_SR_WN_WN9S_HIESP=y` (WakeNet9s "Hi ESP") |
| 업링크 | [engines/lite_audio_engine.cc](xiaozhi-esp32/main/audio/engines/lite_audio_engine.cc) | 대화 상태면 원본 PCM을 60ms(960샘플)씩 묶어 인코더로 |

WakeNet 사용 패턴 (다른 프로젝트에 응용 가능):

```cpp
srmodel_list_t* models = esp_srmodel_init("model");
char* name = esp_srmodel_filter(models, ESP_WN_PREFIX, nullptr);
esp_wn_iface_t* wn = (esp_wn_iface_t*)esp_wn_handle_from_name(name);
model_iface_data_t* wd = wn->create(name, DET_MODE_95);
int chunk = wn->get_samp_chunksize(wd);    // 16kHz mono int16
// chunk 단위로 계속 넣기
if (wn->detect(wd, buf) > 0) { /* 감지 */ }
```

### 3.2 Opus 인코딩 설정

`AS_OPUS_ENC_CONFIG()` ([audio_service.h](xiaozhi-esp32/main/audio/audio_service.h)):
16kHz, mono, 16bit, 60ms 프레임, bitrate AUTO, VBR on, **DTX on**(무음 시 패킷 절약), complexity 0(C3 CPU 부담 최소).

### 3.3 서버 쪽: 실제 STT

- 기기가 Opus 프레임을 계속 보내면 서버가 ASR 수행 후 `{"type":"stt","text":"..."}`를 보낸다.
- 기기는 이 텍스트를 받아 화면 표시만 한다 ([application.cc](xiaozhi-esp32/main/application.cc) `OnIncomingJson`).
- 발화 종료 판단: C3는 로컬 VAD가 없으므로 `listen` 모드 `"auto"`일 때 **서버 VAD**가 끊는다. `"manual"`은 버튼으로 stop.
- `"realtime"` 모드(말하는 중 끼어들기)는 AEC가 필요해 C3 Lite 엔진에서는 사실상 불가.

### 3.4 웨이크워드 → 대화 시작 시퀀스

[application.cc](xiaozhi-esp32/main/application.cc) `HandleWakeWordDetectedEvent` / `BeginWakeWordInvoke` / `ContinueWakeWordInvoke`

```
WakeNet 감지 → 상태 Idle→Connecting → OpenAudioChannel()(서버 연결+hello 교환)
 → (옵션) 웨이크워드 음성 전송 + {"type":"listen","state":"detect","text":"Hi ESP"}
 → {"type":"listen","state":"start","mode":"auto"} → Listening 상태(업링크 시작)
 → 서버 stt → llm(emotion) → tts start → Opus 수신/재생(Speaking) → tts stop → 다시 Listening
```

말하는 도중 웨이크워드를 다시 말하면 `abort` 메시지로 TTS를 끊고 다시 듣기로 전환한다.

---

## 4. AI API (서버 통신 프로토콜)

### 4.1 접속 정보 획득 (OTA 체크)

[ota.cc](xiaozhi-esp32/main/ota.cc), 기본 URL: [Kconfig.projbuild](xiaozhi-esp32/main/Kconfig.projbuild) `CONFIG_OTA_URL`

1. 부팅 시 OTA URL로 HTTP 요청 (NVS `ota_url`이 있으면 우선)
2. 응답 JSON에서 다음을 NVS에 저장
   - `websocket`: `url`, `token`, `version` → WebSocket 사용
   - `mqtt`: 브로커 정보, `publish_topic` 등 → MQTT+UDP 사용
   - `activation`: 기기 등록 코드(화면·음성으로 숫자 안내)
   - `firmware`: 새 버전 URL
3. [application.cc](xiaozhi-esp32/main/application.cc) `InitializeProtocol`: mqtt 설정 있으면 MQTT, 아니면 websocket, 둘 다 없으면 MQTT

> **자체 서버로 바꾸려면** `CONFIG_OTA_URL`을 내 서버로 바꾸고, 그 서버가 `websocket.url`을 내려주면 된다.

### 4.2 WebSocket 프로토콜

[protocols/websocket_protocol.cc](xiaozhi-esp32/main/protocols/websocket_protocol.cc), 상세 명세: [docs/websocket.md](xiaozhi-esp32/docs/websocket.md)

**연결 헤더**

| 헤더 | 값 |
| --- | --- |
| `Authorization` | `Bearer <token>` (token에 공백 없으면 자동으로 Bearer 붙임) |
| `Protocol-Version` | 1/2/3 |
| `Device-Id` | MAC 주소 |
| `Client-Id` | 보드 UUID |

**Hello 교환** (10초 내 서버 hello 없으면 실패)

```json
// 기기 → 서버
{"type":"hello","version":1,"features":{"mcp":true},"transport":"websocket",
 "audio_params":{"format":"opus","sample_rate":16000,"channels":1,"frame_duration":60}}
// 서버 → 기기
{"type":"hello","transport":"websocket","session_id":"xxx",
 "audio_params":{"sample_rate":24000,"frame_duration":60}}
```

**기기 → 서버 텍스트 메시지** ([protocol.cc](xiaozhi-esp32/main/protocols/protocol.cc))

| 메시지 | 의미 |
| --- | --- |
| `{"type":"listen","state":"detect","text":"<wake word>"}` | 웨이크워드 감지 알림 |
| `{"type":"listen","state":"start","mode":"auto|manual|realtime"}` | 녹음 시작 |
| `{"type":"listen","state":"stop"}` | 녹음 종료 |
| `{"type":"abort","reason":"wake_word_detected"}` | TTS 중단 요청 |
| `{"type":"mcp","payload":{JSON-RPC 2.0}}` | MCP 응답 |

**서버 → 기기 텍스트 메시지** ([application.cc](xiaozhi-esp32/main/application.cc))

| type | 필드 | 기기 동작 |
| --- | --- | --- |
| `stt` | `text` | 사용자 발화 텍스트 표시 |
| `llm` | `emotion` | 표정(눈 애니메이션) 변경 |
| `tts` | `state`: `start` / `sentence_start`(+`text`) / `stop` | Speaking 전환 / 자막 / Listening 또는 Idle 복귀 |
| `mcp` | `payload` | 기기 도구 호출 (볼륨 등) |
| `system` | `command:"reboot"` | 재부팅 |
| `alert` | `status`,`message`,`emotion` | 경고 표시 + 진동음 |

**바이너리(음성) 프레임**

| 버전 | 구조 |
| --- | --- |
| v1 | Opus payload 그대로 |
| v2 | `BinaryProtocol2`: version(2) type(2) reserved(4) timestamp(4) payload_size(4) + payload (빅엔디안) |
| v3 | `BinaryProtocol3`: type(1) reserved(1) payload_size(2) + payload |

### 4.3 MQTT + UDP 프로토콜

[protocols/mqtt_protocol.cc](xiaozhi-esp32/main/protocols/mqtt_protocol.cc), 명세: [docs/mqtt-udp.md](xiaozhi-esp32/docs/mqtt-udp.md)

- 제어 JSON은 MQTT(`publish_topic`)로, 음성은 **UDP**로 분리 → 지연 감소
- hello 응답의 `udp.server/port/key/nonce`로 UDP 채널 구성
- 음성 패킷은 nonce 헤더(길이·타임스탬프·시퀀스 포함) + **AES 암호화** payload (mbedTLS PSA API)

### 4.4 MCP (서버 LLM이 기기 기능 호출)

[mcp_server.cc](xiaozhi-esp32/main/mcp_server.cc), [docs/mcp-protocol.md](xiaozhi-esp32/docs/mcp-protocol.md)

- 기기가 MCP 서버 역할. LLM이 `tools/call`로 기기 기능 실행
- 기본 도구: `self.get_device_status`, `self.audio_speaker.set_volume`, `self.screen.set_brightness` 등
- 새 기능 추가 예:

```cpp
McpServer::GetInstance().AddTool("self.led.set", "Turn LED on/off",
    PropertyList({Property("on", kPropertyTypeBoolean)}),
    [](const PropertyList& p) -> ReturnValue {
        gpio_set_level(GPIO_NUM_X, p["on"].value<bool>());
        return true;
    });
```

### 4.5 다른 AI 서비스로 응용하는 방법 (선택지)

| 방법 | 장점 | 단점 |
| --- | --- | --- |
| A. 펌웨어 유지 + 자체 중계 서버 구현 (위 WebSocket 명세대로) | 펌웨어 수정 최소, 서버에서 STT/LLM/TTS 자유 선택 | 서버 운영 필요 |
| B. 펌웨어에서 직접 HTTP로 STT/LLM/TTS API 호출 | 서버 불필요 | C3 RAM 부족, TLS·JSON·스트리밍 부담 큼, API 키를 기기에 저장해야 함(보안) |

C3급 MCU에서는 **A 방식(중계 서버)** 이 현실적이다. 기기는 "I2S + Opus + WebSocket" 클라이언트로만 두는 구조.

---

## 5. 하드웨어 연결

### 5.1 배선표 ([README.md](README.md), [config.h](xiaozhi-esp32/main/boards/pocket-wall-e-c3/config.h))

| 장치 | 모듈 핀 | ESP32-C3 SuperMini | 비고 |
| --- | --- | ---: | --- |
| OLED SSD1306 | SDA | GPIO10 | I2C, 내부 풀업 사용 |
| OLED SSD1306 | SCL | GPIO9 | 1MHz, 주소 0x3C |
| OLED SSD1306 | VCC / GND | 3.3V / GND | |
| INMP441 | SCK (BCLK) | GPIO2 | **스피커와 공유** |
| INMP441 | WS (LRCLK) | GPIO3 | **스피커와 공유** |
| INMP441 | SD (데이터) | GPIO8 | 마이크 → MCU |
| INMP441 | L/R | GND | 왼쪽 채널 |
| INMP441 | VDD / GND | 3.3V / GND | |
| MAX98357A | BCLK | GPIO2 | 공유 |
| MAX98357A | LRC | GPIO3 | 공유 |
| MAX98357A | DIN | GPIO1 | MCU → 앰프 |
| MAX98357A | VIN / GND | **5V** / GND | 출력 여유 위해 5V |
| MAX98357A | SD, GAIN | 미연결 | 기본: 켜짐, 9dB, (L+R)/2 |
| 기능 버튼 | 한쪽 | GPIO0 | 반대쪽은 GND (내부 풀업) |

**모든 모듈 GND 공통 연결 필수.**

### 5.2 결선도

```
                 ESP32-C3 SuperMini
               ┌───────────────────┐
  OLED SDA ────┤ GPIO10            │
  OLED SCL ────┤ GPIO9             │
               │                   │
          ┌────┤ GPIO2  (BCLK)     │
          │ ┌──┤ GPIO3  (WS/LRC)   │
          │ │  │ GPIO8  (I2S DIN) ├──── INMP441 SD
          │ │  │ GPIO1  (I2S DOUT)├──── MAX98357A DIN
          │ │  │ GPIO0            ├──── 버튼 ──── GND
          │ │  │ 3V3 ─────────────┼──── OLED VCC, INMP441 VDD
          │ │  │ 5V  ─────────────┼──── MAX98357A VIN
          │ │  │ GND ─────────────┼──── 모든 모듈 GND, INMP441 L/R
          │ │  └───────────────────┘
          │ └──── INMP441 WS ──── MAX98357A LRC
          └────── INMP441 SCK ─── MAX98357A BCLK

  MAX98357A OUT+/OUT- ──── 스피커 (4~8Ω)
```

### 5.3 버튼 동작 ([pocket_wall_e_c3.cc](xiaozhi-esp32/main/boards/pocket-wall-e-c3/pocket_wall_e_c3.cc))

| 동작 | 결과 |
| --- | --- |
| 짧게 누름 (부팅 중) | Wi-Fi 설정 모드 진입 |
| 짧게 누름 (평상시) | 대화 시작/종료 토글 (`ToggleChatState`) |
| 길게 누름 | Wi-Fi 설정 모드 진입 |

### 5.4 하드웨어 주의사항

- **GPIO8**: 일부 C3 SuperMini에서 온보드 LED와 연결 + 부팅 스트래핑 핀. 마이크 노이즈가 있으면 보드 리비전 확인.
- **GPIO2**도 스트래핑 핀이다. 부팅 실패 시 BCLK 핀 선택 재검토.
- OLED 주소가 틀리거나 미연결이면 `ESP_ERROR_CHECK`로 재부팅 루프 → Wi-Fi AP가 안 뜸.
- OLED는 `esp_lcd_panel_invert_color(true)`로 색 반전 상태.
- OLED는 PCB에 거꾸로 실장되어 `DISPLAY_MIRROR_X/Y = true`로 180도 회전.
- 4MB Flash 파티션([partitions/v2/4m.csv](xiaozhi-esp32/partitions/v2/4m.csv)): `factory` 앱 2.94MB + `assets` 1MB. **OTA 파티션 없음** → 원격 펌웨어 업데이트 불가, USB로 재플래시.

---

## 6. 빌드/플래시 요약

```bash
# 빌드 (ESP-IDF 터미널, 자세한 내용은 BUILD_GUIDE.md)
cd xiaozhi-esp32
python3 scripts/release.py pocket-wall-e-c3 --name pocket-wall-e-c3-pocket-esp-ai-by-huy-vector-en
#   → boards/pocket-wall-e-c3/config.json 의 sdkconfig_append 적용
```

```bash
# 플래시
python3 -m esptool --chip esp32c3 -p /dev/cu.usbmodemXXXX -b 460800 write_flash 0x0 build/merged-binary.bin
```

C3 메모리 절약용 sdkconfig 옵션 (`config.json`): 크기 최적화(`-Os`), IPv6 off, WPA3/Enterprise off, Wi-Fi RX 버퍼 소폭 축소(static 8 / dynamic 16 / BA 6, 기본값 10/32/6), newlib nano printf.

---

## 7. 새 보드를 만들 때 수정할 파일

[docs/custom-board.md](xiaozhi-esp32/docs/custom-board.md) 참고. 최소 구성:

| 파일 | 내용 |
| --- | --- |
| `main/boards/<name>/config.h` | 핀·샘플레이트 정의 |
| `main/boards/<name>/config.json` | 타깃 칩, sdkconfig 추가 옵션(웨이크워드, 파티션, 언어) |
| `main/boards/<name>/<name>.cc` | `WifiBoard` 상속, `GetAudioCodec()`·`GetDisplay()` 구현, `DECLARE_BOARD(...)` |
| `main/CMakeLists.txt`, `main/Kconfig.projbuild` | 보드 등록 |

---

## 8. 주요 파일 색인

| 주제 | 파일 |
| --- | --- |
| 보드(핀/코덱/버튼/OLED 초기화) | [boards/pocket-wall-e-c3/pocket_wall_e_c3.cc](xiaozhi-esp32/main/boards/pocket-wall-e-c3/pocket_wall_e_c3.cc) |
| OLED 눈 애니메이션 UI | [boards/pocket-wall-e-c3/pocket_oled_display.cc](xiaozhi-esp32/main/boards/pocket-wall-e-c3/pocket_oled_display.cc) |
| I2S 드라이버 래퍼 | [audio/codecs/no_audio_codec.cc](xiaozhi-esp32/main/audio/codecs/no_audio_codec.cc) |
| 코덱 추상 클래스 | [audio/audio_codec.h](xiaozhi-esp32/main/audio/audio_codec.h) |
| 오디오 파이프라인(태스크/큐/Opus/리샘플) | [audio/audio_service.cc](xiaozhi-esp32/main/audio/audio_service.cc) |
| 웨이크워드 | [audio/wake_words/esp_wake_word.cc](xiaozhi-esp32/main/audio/wake_words/esp_wake_word.cc) |
| C3용 경량 엔진 | [audio/engines/lite_audio_engine.cc](xiaozhi-esp32/main/audio/engines/lite_audio_engine.cc) |
| 상태 머신·서버 메시지 처리 | [application.cc](xiaozhi-esp32/main/application.cc) |
| WebSocket 프로토콜 | [protocols/websocket_protocol.cc](xiaozhi-esp32/main/protocols/websocket_protocol.cc) |
| MQTT+UDP 프로토콜 | [protocols/mqtt_protocol.cc](xiaozhi-esp32/main/protocols/mqtt_protocol.cc) |
| 서버 접속 정보(OTA) | [ota.cc](xiaozhi-esp32/main/ota.cc) |
| MCP 도구 | [mcp_server.cc](xiaozhi-esp32/main/mcp_server.cc) |
| 프로토콜 명세 문서 | [docs/websocket.md](xiaozhi-esp32/docs/websocket.md), [docs/mqtt-udp.md](xiaozhi-esp32/docs/mqtt-udp.md), [docs/mcp-protocol.md](xiaozhi-esp32/docs/mcp-protocol.md) |
