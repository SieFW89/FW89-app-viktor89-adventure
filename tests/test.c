/* SPDX-License-Identifier: MIT */
#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check(const struct game *g) {
	int sum = 0, visible = 0, gap = -PITCH;
	for (int i = 0; i < COUNT; i++) {
		int d = g->digit[i];
		assert(d >= 0 && d <= 9);
		if (i & 1)
			d *= 2;
		sum += d > 9 ? d - 9 : d;
		if (g->gap[i] < 0)
			continue;
		assert(g->gap[i] >= gap + PITCH);
		gap = g->gap[i];
		visible++;
	}
	assert(sum % 10 == 0 && visible == g->left);
	assert((g->mode == WIN) == !visible);
	assert(g->x >= 13 && g->x <= WIDTH - 14 && g->y >= 68 && g->y <= HEIGHT - 23);
}

static void escape(struct game *g) {
	int pass = g->pass;
	for (int i = 0; i < 140 && g->pass == pass; i++)
		tick(g);
	assert(g->pass == pass + 1);
	check(g);
}

/* Use only game controls to chase a visible digit. */
static void chase(struct game *g) {
	int best = 100000, dx = 0, dy = 0;
	for (int i = 0; i < COUNT; i++) {
		if (g->gap[i] < 0)
			continue;
		struct point p = segment(g, i);
		if (p.x < 0 || p.x >= WIDTH)
			continue;
		int x = p.x - g->x, y = p.y - g->y, d = x * x + y * y;
		if (d < best) {
			best = d;
			dx = x;
			dy = y;
		}
	}
	if (best <= 46 * 46)
		pulse(g);
	if (best < 100000 && g->ticks % 2 == 0)
		move(g, (dx > 8) - (dx < -8), (dy > 8) - (dy < -8));
	tick(g);
	check(g);
}

static void check_frame(const struct game *g) {
	static uint16_t en[WIDTH * HEIGHT], ru[WIDTH * HEIGHT];
	draw(g, en, false);
	draw(g, ru, true);
	assert(memcmp(en, ru, sizeof(en)) != 0);
	draw(g, ru, false);
	assert(memcmp(en, ru, sizeof(en)) == 0);
}

int main(void) {
	struct game intro = {0};
	check_frame(&intro);
	start(&intro, 89);
	pulse(&intro);
	for (int i = RECHARGE; i > 0; i--) {
		pulse(&intro);
		assert(intro.charge == i);
		check_frame(&intro);
		tick(&intro);
	}
	assert(!intro.charge);
	struct game g;
	start(&g, 42);
	for (int i = 0; i < 12; i++)
		escape(&g);
	assert(g.left == COUNT);
	struct game paused = g;
	paused.mode = PAUSE;
	check_frame(&paused);
	struct game copy = paused;
	tick(&paused);
	move(&paused, 1, 1);
	pulse(&paused);
	assert(!memcmp(&copy, &paused, sizeof(copy)));
	for (int i = 0; i < COUNT - 1; i++)
		g.gap[i] = -1;
	g.left = 1;
	g.lane = 169;
	escape(&g);
	assert(g.left == 2);
	unsigned longest = 0;
	for (int n = 0; n < 1000; n++) {
		start(&g, n);
		struct game initial = g;
		while (g.mode == RUN && g.ticks < 700)
			chase(&g);
		assert(g.mode == WIN && !memcmp(g.digit, initial.digit, sizeof(g.digit)));
		if (!n)
			check_frame(&g);
		if (g.ticks > longest)
			longest = g.ticks;
		tick(&g);
		assert(g.mode == WIN && !g.left);
	}
	printf("1000 wins, longest %u ticks. Check digit, pause, bounds and regrowth OK.\n", longest);
}
