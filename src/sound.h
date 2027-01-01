/* SPDX-License-Identifier: MIT */
#pragma once
#include "music.h"
#include <fw89/app.h>

struct sound {
	int job, retries;
	struct player *player;
	enum cue pending;
	bool muted, music;
};

void sound_stop(struct sound *sound);
void sound_update(struct sound *sound, fw89_app *app, enum cue cue);
