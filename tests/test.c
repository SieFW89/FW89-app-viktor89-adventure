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

static void check_size(const struct game *g, int width, int height) {
	static uint16_t en[WIDTH * HEIGHT], ru[WIDTH * HEIGHT];
	draw(g, en, false, width, height);
	draw(g, ru, true, width, height);
	assert(memcmp(en, ru, width * height * sizeof(*en)) != 0);
	draw(g, ru, false, width, height);
	assert(memcmp(en, ru, width * height * sizeof(*en)) == 0);
}

static void check_frame(const struct game *g) {
	check_size(g, WIDTH, HEIGHT);
	check_size(g, 132, 130);
}

static void check_compact(void) {
	static uint16_t frame[WIDTH * HEIGHT];
	struct game g;
	start(&g, 42);
	g.pass = 999;
	g.flash = 1;
	g.gap[0] = -1;
	g.left--;
	for (int ru = 0; ru < 2; ru++) {
		draw(&g, frame, ru, 132, 130);
		uint16_t ink = frame[0], highlight = frame[10 * 132 + 6];
		assert(highlight != ink && highlight != frame[10 * 132 + 14]);
		/* The 15 slots and both counters retain seven full rows. */
		for (int row = 0; row < 7; row++) {
			for (int i = 0; i < COUNT; i++) {
				int x = (2 + row) * 132 + 6 + 8 * i;
				int count = 0;
				for (int j = 1; j <= 5; j++)
					count += frame[x + j] != frame[x];
				assert(count > 0);
			}
			int y = (13 + row) * 132;
			for (int x = 30; x <= 42; x += 6) {
				int count = 0;
				for (int j = 0; j < 5; j++)
					count += frame[y + x + j] != ink;
				assert(count > 0);
			}
			assert(frame[y + 118] != ink); /* 1 in 14 */
		}
		for (int i = 0; i < 8; i++)
			assert(frame[14 * 132 + 60 + i * 3] == highlight);
	}
}

static void check_clock(void) {
	struct game g;
	start(&g, 42);
	g.last_ms = UINT32_MAX - 49;
	advance_to(&g, 49);
	assert(g.ticks == 0);
	advance_to(&g, 270);
	assert(g.ticks == 3 && g.last_ms == 250);
	advance_to(&g, 750);
	assert(g.ticks == 8);
	advance_to(&g, 1251);
	assert(g.ticks == 8 && g.last_ms == 1251);
	advance_to(&g, 1351);
	assert(g.ticks == 9);
	g.mode = PAUSE;
	advance_to(&g, 1751);
	assert(g.ticks == 9 && g.last_ms == 1351);

	g.mode = RUN;
	for (int i = 1; i < COUNT; i++)
		g.gap[i] = -1;
	g.left = 1;
	struct point head = segment(&g, 0);
	g.x = head.x - 10;
	g.y = head.y;
	g.steps = g.dx = 1;
	advance_to(&g, 1851);
	assert(g.mode == WIN && g.ticks == 10 && g.last_ms == 1451);
}

int main(void) {
	check_clock();
	check_compact();
	struct game intro = {0};
	check_frame(&intro);
	start(&intro, 89);
	pulse(&intro);
	assert(intro.cue == GRAB);
	intro.cue = QUIET;
	for (int i = RECHARGE; i > 0; i--) {
		pulse(&intro);
		assert(intro.charge == i && intro.cue == QUIET);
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
	assert(g.left == 2 && g.cue == REGROW);
	g.distance = 10;
	int first = 0;
	while (g.gap[first] < 0)
		first++;
	struct point digit = segment(&g, first);
	g.x = digit.x;
	g.y = digit.y;
	pulse(&g);
	assert(g.left == 1 && g.cue == CATCH);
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
		assert(g.mode == WIN && !g.left && g.cue == FANFARE);
	}
	printf("1000 wins, longest %u ticks. Check digit, pause, bounds and regrowth OK.\n", longest);
}
