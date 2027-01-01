/* SPDX-License-Identifier: MIT */
#include "sound.h"
#include <fw89/audio.h>
#include <fw89/work.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <unistd.h>

/* Only the UI completion callback touches the owner. Cancellation suppresses it. */
struct player {
	struct sound *owner;
	fw89_app *app;
	bool music;
	atomic_int cue;
};

static int play(int id, void *context) {
	struct player *player = context;
	struct synth synth = {.music = player->music};
	fw89_audio_stream *stream;
	int rc = fw89_audio_stream_open(RATE, 1, &stream);
	if (rc < 0)
		return rc;
	int16_t pcm[512];
	int offset = 512;
	while (!fw89_work_is_canceled(id)) {
		if (offset == 512) {
			if (!atomic_load(&player->cue) && finished(&synth))
				return fw89_audio_stream_finish(stream);
			if (fw89_audio_stream_queued_frames(stream) >= 2048) {
				usleep(8000);
				continue;
			}
			music_mix(&synth, atomic_exchange(&player->cue, QUIET), pcm, 512);
			offset = 0;
		}
		rc = fw89_audio_stream_write(stream, pcm + offset, 512 - offset);
		if (rc < 0)
			break;
		if (!rc)
			usleep(8000);
		offset += rc;
	}
	fw89_audio_stream_close(stream);
	return rc < 0 ? rc : 0;
}

static void done(int status, void *context) {
	struct player *player = context;
	player->owner->job = 0;
	player->owner->player = NULL;
	/* A new cue can arrive while the previous stream finishes. */
	enum cue next = atomic_load(&player->cue);
	if (!status && next)
		sound_update(player->owner, player->app, next);
}

void sound_stop(struct sound *sound) {
	if (sound->job > 0)
		fw89_work_cancel(sound->job);
	sound->job = sound->retries = 0;
	sound->pending = QUIET;
	sound->player = NULL;
}

void sound_update(struct sound *sound, fw89_app *app, enum cue cue) {
	if (sound->muted)
		return;
	if (cue == BEGIN || cue == RESUME) {
		sound_stop(sound);
		/* A previous stream may still be draining just after a quick restart. */
		sound->retries = 6;
	}
	if (sound->player) {
		if (cue)
			atomic_store(&sound->player->cue, cue);
		return;
	}
	if (cue) {
		sound->pending = cue;
		/* Retry short effects on the next tick if a previous cue is draining. */
		if (cue != BEGIN && cue != RESUME)
			sound->retries = (cue == FANFARE || cue == HOLD) ? 1 : 2;
	}
	if (!sound->retries)
		return;
	sound->retries--;
	struct fw89_playback playback;
	if (fw89_audio_get_playback(&playback) < 0 || playback.state != FW89_PLAYBACK_STOPPED)
		return;
	sound->retries = 0;
	struct player *player = calloc(1, sizeof(*player));
	if (!player)
		return;
	player->owner = sound;
	player->app = app;
	player->music = sound->music;
	atomic_init(&player->cue, sound->pending);
	sound->pending = QUIET;
	static const struct fw89_work_definition work = {
	        .run = play, .done = done, .release = free};
	int job = fw89_work_start(app, &work, player);
	if (job <= 0) {
		free(player);
		return;
	}
	sound->job = job;
	sound->player = player;
}
