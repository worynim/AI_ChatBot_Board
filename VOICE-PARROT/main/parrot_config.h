#pragma once

// 앵무새 동작 설정

#define PARROT_SAMPLE_RATE   16000  // 마이크/스피커 공통 (I2S 클럭 공유)
#define PARROT_FRAME_SAMPLES 320    // 20ms

// 녹음은 RAM에 μ-law 8비트로 저장한다 (1초 = 16000바이트).
// C3는 큰 연속 메모리를 잡기 어려워서 1초짜리 조각으로 나눠 잡는다
#define PARROT_MAX_SECONDS   10
#define PARROT_CHUNK_SAMPLES PARROT_SAMPLE_RATE

#define PARROT_MIN_SAMPLES   (PARROT_SAMPLE_RATE / 5)   // 0.2초보다 짧은 녹음은 무시 (버튼 실수)
#define PARROT_TRIM_SAMPLES  (PARROT_SAMPLE_RATE / 20)  // 앞뒤 50ms를 잘라 버튼 딸깍 소리를 뺀다
#define PARROT_FADE_SAMPLES  (PARROT_SAMPLE_RATE / 200) // 재생 앞뒤 5ms 페이드 (뚝 소리 방지)

#define PARROT_SPEAKER_VOLUME 100 // 0..100 (100 = 1.0배, 클리핑 없는 최대)

#define PARROT_FACE_DELAY_MS 3000  // READY에서 이만큼 아무 일이 없으면 앵무새 얼굴을 보여준다
#define PARROT_IDLE_SLEEP_S  60    // READY에서 이만큼 버튼을 안 누르면 라이트 슬립

#define PARROT_NORMALIZE_PEAK    30000       // 재생 전에 녹음의 최대 진폭을 이 크기로 맞춘다
#define PARROT_NORMALIZE_MAX_Q12 (4096 * 4)  // 최대 4배까지만 키운다 (조용한 녹음의 잡음 과증폭 방지)
