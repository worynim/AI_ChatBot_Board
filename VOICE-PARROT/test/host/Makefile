# 하드웨어와 무관한 순수 C 모듈만 호스트에서 테스트한다.
MAIN := ../../main
PURE := $(wildcard $(addprefix $(MAIN)/,mulaw.c rec_buffer.c waveform.c mic_dsp.c debounce.c effects.c))
TESTS := $(patsubst %.c,build/%,$(wildcard test_*.c))
CFLAGS := -std=c11 -Wall -Werror -I$(MAIN)

.PHONY: all clean
all: $(TESTS)
	@set -e; for t in $(TESTS); do ./$$t; done

build/%: %.c $(PURE) check.h
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $< $(PURE) -lm

clean:
	rm -rf build
