/* SPDX-License-Identifier: MIT */
#include "game.h"

static unsigned roll(struct game *g, unsigned bound) {
	uint32_t v = g->rng;
	v ^= v << 13;
	v ^= v >> 17;
	v ^= v << 5;
	g->rng = v;
	return v % bound;
}

static void next_pass(struct game *g) {
	if (g->left < COUNT) {
		/* Restore one missing position of this very same number. */
		int missing = roll(g, COUNT - g->left);
		for (int i = 0; i < COUNT; i++) {
			if (g->gap[i] < 0 && !missing--) {
				g->gap[i] = 0;
				g->left++;
				g->flash = 14;
				g->cue = REGROW;
				break;
			}
		}
	}
	int n = 0;
	for (int i = 0; i < COUNT; i++)
		if (g->gap[i] >= 0)
			g->gap[i] = n++ * PITCH;
	g->pass++;
	g->direction = -g->direction;
	g->distance = 0;
	g->phase = roll(g, 160);
	g->lane = 121 + roll(g, 49);
}

void start(struct game *g, uint32_t seed) {
	*g = (struct game){.mode = RUN,
	        .rng = seed ? seed : 1,
	        .left = COUNT,
	        .x = 53,
	        .y = 149,
	        .direction = 1,
	        .face = 1};
	/* Fictional number with a Luhn check digit. No device identifiers. */
	int sum = 0;
	for (int i = 0; i < COUNT - 1; i++) {
		int d = g->digit[i] = roll(g, 10);
		if (i & 1)
			d *= 2;
		sum += d > 9 ? d - 9 : d;
	}
	g->digit[COUNT - 1] = (10 - sum % 10) % 10;
	next_pass(g);
}

static int wave(int t) {
	int p = t % 160;
	return (p < 80 ? p : 160 - p) - 40;
}

struct point segment(const struct game *g, int i) {
	int pos = g->distance - g->gap[i];
	/* The line wriggles as it travels, so waiting at one crossing cannot catch it all. */
	int t = 640 + g->phase + pos + g->distance / 2;
	int y = g->lane + wave(t) + wave(t / 2) / 4;
	return (struct point){g->direction > 0 ? pos - 8 : WIDTH + 7 - pos, y};
}

static int clamp(int x, int lo, int hi) {
	return x < lo ? lo : x > hi ? hi : x;
}

static void collect(struct game *g, int radius) {
	for (int i = 0; i < COUNT; i++) {
		if (g->gap[i] < 0)
			continue;
		struct point p = segment(g, i);
		int dx = g->x - p.x, dy = g->y - p.y;
		if (p.x < 0 || p.x >= WIDTH || dx * dx + dy * dy > radius * radius)
			continue;
		g->hit[i] = g->ticks + 1;
		g->spark[i] = p;
		g->gap[i] = -1;
		g->grab = 3;
		g->cue = CATCH;
		if (!--g->left) {
			g->mode = WIN;
			g->cue = FANFARE;
			return;
		}
	}
}

void pulse(struct game *g) {
	if (g->mode != RUN || g->charge)
		return;
	g->charge = RECHARGE;
	g->grab = 4;
	if (!g->cue)
		g->cue = GRAB;
	collect(g, 46);
}

static void step(struct game *g) {
	int speed = g->dx && g->dy ? 7 : 10;
	g->x = clamp(g->x + speed * g->dx, 13, WIDTH - 14);
	g->y = clamp(g->y + speed * g->dy, 68, HEIGHT - 23);
	g->steps--;
	collect(g, 18);
}

void move(struct game *g, int dx, int dy) {
	if (g->mode != RUN || (!dx && !dy))
		return;
	if (dx)
		g->face = dx;
	g->dx = dx;
	g->dy = dy;
	g->steps = 3;
	step(g);
}

void tick(struct game *g) {
	if (g->mode != RUN)
		return;
	g->ticks++;
	if (g->charge)
		g->charge--;
	if (g->flash)
		g->flash--;
	if (g->grab)
		g->grab--;
	bool running = g->steps != 0;
	if (running)
		step(g);
	if (g->mode == WIN)
		return;
	g->distance += 4 + (g->left < 9) + (g->left < 5);
	/* Close holes smoothly; a swallowed digit never teleports its neighbours. */
	int target = 0, last = 0;
	for (int i = 0; i < COUNT; i++) {
		if (g->gap[i] < 0)
			continue;
		int delta = g->gap[i] - target;
		g->gap[i] -= delta > 3 ? 3 : delta;
		last = g->gap[i];
		target += PITCH;
	}
	/* Check both sides of the movement, but never feed an idle player. */
	if (running)
		collect(g, 18);
	if (g->mode == RUN && g->distance > WIDTH + 16 + last)
		next_pass(g);
}

void advance_to(struct game *g, uint32_t now) {
	if (g->mode != RUN)
		return;
	/* A short stall costs frames, but a call must not play the game in our absence. */
	if (now - g->last_ms > 500)
		g->last_ms = now;
	while (g->mode == RUN && now - g->last_ms >= TICK_MS) {
		g->last_ms += TICK_MS;
		tick(g);
	}
}
