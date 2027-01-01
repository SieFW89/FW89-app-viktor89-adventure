/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum cue { QUIET, GRAB, CATCH, REGROW, BEGIN, RESUME, HOLD, FANFARE };
enum { RATE = 44100, STEP = RATE / 8, LOOP = 32 * STEP };
struct synth {
	unsigned position, elapsed;
	enum cue cue;
	bool music;
};

void music_mix(struct synth *s, enum cue cue, int16_t *pcm, size_t count);
bool finished(const struct synth *s);
