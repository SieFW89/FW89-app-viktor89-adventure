/* SPDX-License-Identifier: MIT */
#pragma once
#include "music.h"
#include <stdint.h>
#include <stdbool.h>

enum {
	WIDTH = 240,
	HEIGHT = 246,
	COUNT = 15,
	PITCH = 15,
	RECHARGE = 23,
	TICK_MS = 100
};
enum mode {
	INTRO,
	RUN,
	PAUSE,
	WIN
};
struct point {
	int x, y;
};
struct game {
	enum mode mode;
	enum cue cue;
	uint32_t rng, last_ms;
	int digit[COUNT], gap[COUNT], left, pass, distance, direction, phase, lane;
	int x, y, dx, dy, steps, face, grab, charge, flash;
	unsigned ticks;
	struct point spark[COUNT];
	unsigned hit[COUNT];
};
void start(struct game *g, uint32_t seed);
void move(struct game *g, int dx, int dy);
void pulse(struct game *g);
void tick(struct game *g);
void advance_to(struct game *g, uint32_t now);
struct point segment(const struct game *g, int i);
/* pixels must hold WIDTH * HEIGHT pixels. Output dimensions may only shrink. */
void draw(const struct game *g, uint16_t *pixels, bool ru, int width, int height);
