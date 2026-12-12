idf_component_register(SRCS "main.c" "mulaw.c" "rec_buffer.c" "waveform.c" "mic_dsp.c" "debounce.c" "effects.c"
                            "audio_io.c" "buttons.c" "display.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_driver_i2s esp_driver_i2c esp_driver_gpio esp_lcd esp_timer esp_driver_usb_serial_jtag)

# ROBOT 보코더가 20ms 프레임 안에 넉넉히 끝나도록 효과 코드만 -O2로 컴파일한다
set_source_files_properties(effects.c PROPERTIES COMPILE_OPTIONS "-O2")
