#pragma once

// 무전기 동작 설정

#define WALKIE_WIFI_CHANNEL 1  // 모든 기기가 쓰는 고정 Wi-Fi 채널 (ESP-NOW)
#define WALKIE_GROUP_COUNT  8  // 그룹 번호 개수 (GPIO4 버튼으로 순환 변경)

#define WALKIE_SAMPLE_RATE   16000                      // 마이크/스피커 공통 (I2S 클럭 공유)
#define WALKIE_FRAME_SAMPLES 320                        // 20ms
#define WALKIE_ADPCM_BYTES   (WALKIE_FRAME_SAMPLES / 2) // 160

#define WALKIE_SPEAKER_VOLUME 40  // 0..100
