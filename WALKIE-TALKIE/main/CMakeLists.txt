idf_component_register(SRCS "main.c" "adpcm.c" "packet.c" "mic_dsp.c" "debounce.c"
                            "audio_io.c" "radio.c" "buttons.c" "display.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_driver_i2s esp_driver_i2c esp_driver_gpio esp_lcd
                                esp_wifi esp_netif esp_event nvs_flash)
