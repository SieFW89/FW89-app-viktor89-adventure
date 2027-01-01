/* SPDX-License-Identifier: MIT */
#include "music.h"

/* Two bars of syncopated plucks over a bouncing bass, at 120 BPM. */
static const unsigned lead[] = {
	659, 0, 494, 587, 0, 740, 0, 494,
	784, 0, 0, 659, 587, 0, 440, 0,
	494, 587, 0, 880, 0, 740, 659, 0,
	0, 440, 494, 0, 587, 0, 370, 494
};
static const unsigned bass[] = {165, 247, 131, 196, 196, 294, 147, 220};

struct phrase {
	unsigned length, notes[6];
};
static const struct phrase effects[] = {
	[GRAB] = {3, {370, 622, 988}},
	[CATCH] = {2, {1047, 1568}},
	[REGROW] = {4, {494, 370, 294, 185}},
	[BEGIN] = {4, {330, 494, 740, 988}},
	[RESUME] = {2, {440, 659}},
	[HOLD] = {2, {659, 440}},
	[FANFARE] = {6, {659, 988, 784, 1175, 988, 1319}}
};

/* Triangle with a short attack and linear decay. */
static int note(unsigned hz, unsigned t, unsigned length) {
	if (!hz)
		return 0;
	int phase = (int)(hz * t % RATE);
	int triangle = (phase < RATE / 2 ? phase : RATE - phase) - RATE / 4;
	int sample = triangle * (int)(length - t) / (int)length;
	return t < 128 ? sample * (int)t / 128 : sample;
}

bool finished(const struct synth *s) {
	bool ending = s->cue == HOLD || s->cue == FANFARE;
	return (!s->music || ending) &&
	        s->elapsed >= effects[s->cue].length * (ending ? STEP : STEP / 2);
}

void music_mix(struct synth *s, enum cue cue, int16_t *pcm, size_t count) {
	if (cue) {
		s->cue = cue;
		s->elapsed = 0;
	}
	const struct phrase *fx = &effects[s->cue];
	bool ending = s->cue == HOLD || s->cue == FANFARE;
	unsigned duration = ending ? STEP : STEP / 2;
	for (size_t i = 0; i < count; i++) {
		unsigned p = s->position;
		int sample = 0;
		if (s->music && !ending) {
			sample = note(lead[p / STEP], p % STEP, STEP) / 6 +
			        note(bass[p / (4 * STEP)], p % (2 * STEP), 2 * STEP) / 5;
			s->position = (p + 1) % LOOP;
		}
		if (s->elapsed < duration * fx->length) {
			unsigned t = s->elapsed++;
			sample += note(fx->notes[t / duration], t % duration, duration) / 2;
		}
		pcm[i] = sample;
	}
}
