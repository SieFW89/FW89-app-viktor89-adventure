/* SPDX-License-Identifier: MIT */
#include "sound.h"
#include <fw89/audio.h>
#include <fw89/work.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>

static struct fw89_playback playback;
static const struct fw89_work_definition *work;
static void *context;
static unsigned frames, drains, closes;
static bool canceled;
static struct fw89_audio_stream { int dummy; } stream;

int fw89_audio_get_playback(struct fw89_playback *out) {
	*out = playback;
	return 0;
}
int fw89_work_start(fw89_app *app, const struct fw89_work_definition *def, void *data) {
	assert(!app && !context);
	work = def;
	context = data;
	canceled = false;
	return 1;
}
void fw89_work_cancel(int id) {
	assert(id == 1);
	canceled = true;
}
bool fw89_work_is_canceled(int id) {
	assert(id == 1);
	return canceled;
}
int fw89_audio_stream_open(unsigned rate, unsigned channels, fw89_audio_stream **out) {
	assert(rate == RATE && channels == 1);
	*out = &stream;
	return 0;
}
size_t fw89_audio_stream_queued_frames(fw89_audio_stream *s) {
	assert(s == &stream);
	return 0;
}
int fw89_audio_stream_write(fw89_audio_stream *s, const int16_t *pcm, size_t n) {
	assert(s == &stream && pcm && n);
	if (n > 71)
		n = 71;
	frames += n;
	assert(frames < RATE);
	return n;
}
int fw89_audio_stream_finish(fw89_audio_stream *s) {
	assert(s == &stream);
	drains++;
	return 0;
}
int fw89_audio_stream_close(fw89_audio_stream *s) {
	assert(s == &stream);
	closes++;
	return 0;
}

static void run(void) {
	frames = 0;
	assert(work->run(1, context) == 0);
	if (!canceled)
		work->done(0, context);
	work->release(context);
	context = NULL;
}

int main(void) {
	static int16_t loop[LOOP], out[LOOP];
	struct synth synth = {.music = true};
	music_mix(&synth, QUIET, loop, LOOP);
	music_mix(&synth, QUIET, out, 101);
	music_mix(&synth, QUIET, out + 101, LOOP - 101);
	assert(!memcmp(loop, out, sizeof(loop)) && loop[1000]);
	for (int i = GRAB; i <= FANFARE; i++) {
		synth = (struct synth){.music = true};
		music_mix(&synth, i, out, LOOP);
		assert(memcmp(loop, out, sizeof(loop)) && out[1000]);
		assert(finished(&synth) == (i == HOLD || i == FANFARE));
		for (int j = 0; j < LOOP; j++)
			assert(out[j] > -10000 && out[j] < 10000);
		assert(out[LOOP - 100] == (finished(&synth) ? 0 : loop[LOOP - 100]));
		synth = (struct synth){0};
		music_mix(&synth, i, out, LOOP);
		assert(out[1000] && finished(&synth) && !synth.position);
		assert(!out[LOOP - 100]);
	}
	struct sound sound = {.muted = true};
	sound_update(&sound, NULL, BEGIN);
	assert(!context);
	sound.muted = false;
	playback.state = FW89_PLAYBACK_PLAYING;
	sound_update(&sound, NULL, BEGIN);
	playback.state = FW89_PLAYBACK_PAUSED;
	sound_update(&sound, NULL, RESUME);
	assert(!context);
	playback.state = FW89_PLAYBACK_STOPPED;
	sound_update(&sound, NULL, QUIET);
	assert(context);
	run();
	assert(!sound.player && drains == 1 && frames >= STEP && frames < STEP + 512);
	sound_update(&sound, NULL, QUIET);
	assert(!context);
	sound_update(&sound, NULL, CATCH);
	run();
	assert(!sound.player && drains == 2 && frames >= STEP && frames < STEP + 512);
	drains = 0;
	sound.music = true;
	sound_update(&sound, NULL, BEGIN);
	sound_update(&sound, NULL, HOLD);
	run();
	assert(!sound.player && drains == 1 && frames >= 2 * STEP && frames < 2 * STEP + 512);
	sound_update(&sound, NULL, RESUME);
	sound_update(&sound, NULL, FANFARE);
	run();
	assert(!sound.job && drains == 2 && frames >= 6 * STEP && frames < 6 * STEP + 512);
	sound_update(&sound, NULL, BEGIN);
	sound_stop(&sound);
	run();
	assert(!sound.player && !frames && closes == 1);
	puts("Effects-only default, optional loop, cues, playback guard, mute, partial writes and cleanup OK.");
}
