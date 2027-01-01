/* SPDX-License-Identifier: MIT */
#include "game.h"
#include <stdlib.h>
#include "captions.h"
#include "font.h"

#define RGB(n) ((((n) >> 8) & 0xf800) | (((n) >> 5) & 0x7e0) | (((n) >> 3) & 31))
enum {
	NIGHT = RGB(0x0b102b),
	INK = RGB(0x070b21),
	AQUA = RGB(0x54f8dd),
	GOLD = RGB(0xffc448),
	WHITE = RGB(0xfffada),
	ROSE = RGB(0xff5476),
	BLUE = RGB(0x324579)
};
static uint16_t *screen;
static int screen_width, screen_height;

static uint16_t mix(unsigned a, unsigned b, int t) {
	unsigned u = 255 - t;
	return (((a >> 11) * u + (b >> 11) * t) / 255 << 11) |
	       ((((a >> 5 & 63) * u + (b >> 5 & 63) * t) / 255) << 5) |
	       (((a & 31) * u + (b & 31) * t) / 255);
}

static void box(int x, int y, int w, int h, uint16_t color) {
	int r = x + w, b = y + h;
	if (r > screen_width)
		r = screen_width;
	if (b > screen_height)
		b = screen_height;
	if (x < 0)
		x = 0;
	if (y < 0)
		y = 0;
	for (; y < b; y++)
		for (int i = x; i < r; i++)
			screen[y * screen_width + i] = color;
}

static void panel(int x, int y, int w, int h, uint16_t color) {
	box(x + 2, y, w - 4, h, color);
	box(x, y + 2, w, h - 4, color);
	box(x + 1, y + 1, w - 2, h - 2, color);
}

static void caption(int id, bool ru, int x, int y, uint16_t color) {
	const struct caption *c = &captions[id][ru];
	x -= c->w / 2;
	y -= c->h / 2;
	for (int j = 0; j < c->h; j++)
		for (int i = 0; i < c->w; i++) {
			int a = c->alpha[j * c->w + i];
			if (!a || (unsigned)(x + i) >= WIDTH || (unsigned)(y + j) >= HEIGHT)
				continue;
			uint16_t *p = screen + (y + j) * WIDTH + x + i;
			*p = mix(*p, color, a);
		}
}

static void actor(int x, int y, int pose, int frame, int scale) {
	int face = pose & 1 ? -1 : 1;
	bool grabbing = pose / 2 == 1;
	static const int swing[] = {0, 2, 3, 2, 0, -2, -3, -2};
	int phase = frame & 7;
	int stride = pose < 2 ? swing[phase] * face : 0;
	int lift = grabbing ? 4 - abs(3 - phase) : 0;
	y -= (pose < 2 ? abs(stride) / 2 : phase < 4) * scale;
#define TILE(dx, dy, w, h, color) \
	box(x + (dx) * scale, y + (dy) * scale, (w) * scale, (h) * scale, color)
	TILE(-1, -15, 2, 6, AQUA);
	TILE(-2 + swing[phase] / 2, -17, 4, 4, ROSE);
	TILE(-10, -10, 20, 14, INK);
	TILE(-9, -11, 18, 13, GOLD);
	TILE(-8, -11, 16, 2, WHITE);
	TILE(-7 + face, -8, 14, 8, NIGHT);
	for (int k = -1; k <= 1; k += 2) {
		TILE(2 * face + 4 * k - 1, -6, 2, pose >= 4 && phase == 7 ? 1 : 4, AQUA);
		TILE(k * (5 + stride) - 3, 10, 6, 4, BLUE);
		TILE(k * (5 + stride) - 3, 12, 6, 2, AQUA);
		TILE(10 * k - 2, grabbing ? 1 - lift : 4 + k * stride, 4, 6, grabbing ? WHITE : ROSE);
	}
	TILE(-7, 3, 14, 7, GOLD);
	TILE(-4, 4, 8, 5, INK);
	TILE(-2, 5, 4, 3, grabbing ? ROSE : AQUA);
#undef TILE
}

static void digit(int n, int x, int y, int scale, uint16_t ink) {
	static const char *bits[] = {"75557", "26227", "71747", "71717", "55711", "74717", "74757",
	        "71122", "75757", "75717"};
	for (int j = 0; j < 5; j++)
		for (int i = 0; i < 3; i++)
			if ((bits[n][j] - '0') & (4 >> i))
				box(x + i * scale, y + j * scale, scale, scale, ink);
}

static void number(int n, int x, int y, uint16_t ink) {
	if (n > 9)
		number(n / 10, x - 8, y, ink);
	digit(n % 10, x, y, 2, ink);
}

static void star(int x, int y, int r, uint16_t color) {
	box(x - r, y, 2 * r + 1, 1, color);
	box(x, y - r, 1, 2 * r + 1, color);
}

/* Skyline above a tiled neon rooftop. The little window lights are deterministic. */
static void city(int horizon) {
	for (int y = 0; y < horizon; y++)
		box(0, y, WIDTH, 1, mix(NIGHT, RGB(0xb64379), y * 255 / horizon));
	for (int i = 0; i < 46; i++)
		star(i * 83 % 240, i * i * 7 % (horizon - 24), i % 7 == 0, i % 4 ? RGB(0xa08bd5) : WHITE);
	int radius = horizon > 80 ? 22 : 14;
	for (int j = -radius; j <= radius; j++) {
		int x = radius;
		while (x * x + j * j > radius * radius)
			x--;
		if (j < 0 || j % 4)
			box(188 - x, horizon - 24 + j, 2 * x + 1, 1,
			        mix(WHITE, ROSE, (j + radius) * 125 / radius));
	}
	for (int i = 0; i < 22; i++) {
		int h = 8 + (i * 37 % 23), x = i * 12;
		box(x, horizon - h, 11, h, RGB(0x452661));
	}
	for (int i = 0; i < 15; i++) {
		int h = 10 + (i * 19 + 4) % 19 + (i * 11) % 15, x = i * 17 - 4;
		box(x, horizon - h, 16, h, NIGHT);
		if (i % 3 == 1) {
			box(x + 5, horizon - h - 9, 2, 9, NIGHT);
			box(x + 5, horizon - h - 10, 2, 2, ROSE);
		}
		for (int j = 3; j < h - 1; j += 5)
			for (int k = 2; k < 15; k += 4)
				if ((i * 11 + j + 3 * k) % 5 < 3)
					box(x + k, horizon - h + j, 2, 2, (i + j + k) % 3 ? BLUE : GOLD);
	}
	box(0, horizon, WIDTH, HEIGHT - horizon, RGB(0x141b3e));
	box(0, horizon, WIDTH, 2, RGB(0x954a99));
	for (int j = 0; j < HEIGHT - horizon; j += 19) {
		box(0, horizon + j + 2, WIDTH, 1, RGB(0x232e56));
		for (int x = j % 43; x < WIDTH; x += 43)
			box(x, horizon + j + 3, 1, 18, RGB(0x1e284d));
	}
	box(0, HEIGHT - 6, WIDTH, 6, INK);
	for (int x = 2; x < WIDTH; x += 12)
		box(x, HEIGHT - 5, 8, 2, BLUE);
}

static void bead(int n, int x, int y, bool head) {
	uint16_t fill = head ? GOLD : AQUA;
	panel(x - 7, y - 7, 15, 18, INK);
	panel(x - 6, y - 7, 13, 16, head ? RGB(0xd25b25) : RGB(0x168897));
	panel(x - 6, y - 8, 13, 15, fill);
	box(x - 4, y - 8, 9, 1, WHITE);
	digit(n, x - 3, y - 5, 2, INK);
	if (head) {
		for (int k = -1; k <= 1; k += 2) {
			panel(x + 3 * k - 3, y - 13, 6, 7, INK);
			box(x + 3 * k - 2, y - 12, 4, 5, WHITE);
			box(x + 3 * k - 1, y - 11, 2, 3, INK);
		}
	}
}

static void banner(void) {
	static const uint8_t letters[][7] = {{17, 17, 17, 17, 17, 10, 4}, {31, 4, 4, 4, 4, 4, 31},
	        {17, 18, 20, 24, 20, 18, 17}, {31, 4, 4, 4, 4, 4, 4}, {14, 17, 17, 17, 17, 17, 14},
	        {30, 17, 17, 30, 20, 18, 17}, {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 2, 12},
	        {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 17, 17, 17, 30},
	        {31, 16, 16, 30, 16, 16, 31}, {17, 25, 25, 21, 19, 19, 17},
	        {17, 17, 17, 17, 17, 17, 14}};
	static const int order[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 10, 11, 3, 12, 5, 10};
	for (int pass = 0; pass <= 1; pass++)
		for (int i = 0; i < 17; i++) {
			int size = i < 8 ? 4 : 2;
			int x = i < 8 ? 26 + 24 * i : 50 + 16 * (i - 8);
			int y = i < 8 ? 11 : 49;
			for (int j = 0; j < 7; j++)
				for (int k = 0; k < 5; k++)
					if (letters[order[i]][j] & (16 >> k))
						box(x + k * size, y + j * size + (pass ? 0 : 3), size, size,
						        !pass    ? INK
						        : i >= 8 ? AQUA
						        : j < 2  ? WHITE
						        : j < 5  ? GOLD
						                 : RGB(0xff803f));
		}
}

static void button(int id, bool ru) {
	panel(48, 213, 144, 27, RGB(0xb94f35));
	panel(48, 210, 144, 27, GOLD);
	box(51, 210, 138, 2, WHITE);
	caption(id, ru, 120, 223, INK);
}

static void ring(int x, int y, int r) {
	int i = r, j = 0, error = 1 - r;
	while (i >= j) {
		for (int a = -1; a <= 1; a += 2)
			for (int b = -1; b <= 1; b += 2) {
				box(x + a * i, y + b * j, 2, 2, AQUA);
				box(x + a * j, y + b * i, 2, 2, AQUA);
			}
		j++;
		if (error < 0)
			error += 2 * j + 1;
		else {
			i--;
			error += 2 * (j - i) + 1;
		}
	}
}

static void hud(const struct game *g, bool ru) {
	box(0, 0, WIDTH, 36, INK);
	for (int i = 0; i < COUNT; i++) {
		int x = 8 + i * 15;
		bool eaten = g->gap[i] < 0;
		panel(x, 3, 13, 16, eaten ? RGB(0x125461) : BLUE);
		digit(g->digit[i], x + 4, 6, 2, eaten ? AQUA : WHITE);
		if (eaten)
			box(x + 2, 17, 9, 2, AQUA);
	}
	caption(LAP, ru, 21, 27, WHITE);
	number(g->pass % 1000, 59, 22, GOLD);
	caption(POWER, ru, 94, 27, WHITE);
	for (int i = 0; i < 8; i++)
		box(122 + i * 7, 24, 6, 6, (RECHARGE - g->charge) * 8 >= (i + 1) * RECHARGE ? AQUA : BLUE);
	caption(LEFT, ru, 195, 27, WHITE);
	number(g->left, 226, 22, GOLD);
	if (g->flash) {
		panel(80, 40, 80, 19, INK);
		caption(GROW, ru, 120, 49, ROSE);
	}
}

static void scene(const struct game *g, bool ru, bool compact) {
	if (g->mode == INTRO) {
		city(123);
		banner();
		actor(48, 104, 0, 3, 2);
		static const int curve[] = {0, 5, 11, 13, 8, -2, -7, -4, 2};
		for (int i = 8; i >= 0; i--)
			bead((i * 7 + 8) % 10, 92 + 15 * i, 108 + curve[i], i == 0);
		box(0, 145, WIDTH, HEIGHT - 145, NIGHT);
		if (compact)
			return;
		caption(GOAL, ru, 120, 157, WHITE);
		caption(ESCAPE, ru, 120, 177, WHITE);
		caption(KEYS, ru, 120, 197, AQUA);
		button(PLAY, ru);
		return;
	}
	city(72);
	if (!compact)
		hud(g, ru);
	panel(g->x - 13, g->y + 13, 26, 6, INK);
	int head = -1;
	struct point prev = {0};
	for (int i = 0; i < COUNT; i++) {
		if (g->gap[i] < 0)
			continue;
		struct point p = segment(g, i);
		if (head < 0)
			head = i;
		else if (abs(prev.x - p.x) <= PITCH + 2)
			for (int j = 1; j < 8; j++)
				box(prev.x + (p.x - prev.x) * j / 8 - 2, prev.y + (p.y - prev.y) * j / 8 - 2, 5, 5,
				        RGB(0x239ca8));
		prev = p;
	}
	for (int i = COUNT - 1; i >= 0; i--) {
		if (g->gap[i] >= 0) {
			struct point p = segment(g, i);
			bead(g->digit[i], p.x, p.y, i == head);
		} else if (g->hit[i] && g->ticks + 1 - g->hit[i] < 5) {
			int age = g->ticks + 1 - g->hit[i];
			int x = g->spark[i].x, y = g->spark[i].y - age * 4;
			star(x - 7 - age, y, 2, GOLD);
			star(x + age + 6, y - 6, 1, AQUA);
		}
	}
	if (g->charge > RECHARGE - 4)
		ring(g->x, g->y, 46 - 7 * (RECHARGE - g->charge));
	int row = g->grab ? 2 : g->steps ? 0 : 4;
	actor(g->x, g->y, row + (g->face < 0), g->ticks, 1);
	if (g->mode == RUN)
		return;
	bool won = g->mode == WIN;
	panel(9, 48, 222, 155, won ? GOLD : AQUA);
	panel(11, 50, 218, 151, NIGHT);
	if (!compact)
		caption(won ? VICTORY : PAUSED, ru, 120, 70, won ? GOLD : AQUA);
	actor(120, 124, won ? 2 : 4, 3, 2);
	if (won)
		for (int i = 0; i < 18; i++)
			star(i % 2 ? 40 + i * 2 : 204 - i * 2, 94 + i * 23 % 65, i % 3 + 1,
			        i % 3 ? AQUA : GOLD);
	if (compact)
		return;
	caption(won ? FULL : KEYS, ru, 120, 181, WHITE);
	button(won ? AGAIN : MORE, ru);
}

/* Use the display's pixel grid so the scaler cannot erase letter strokes. */
static void glyph(unsigned code, int x, int y, uint16_t color) {
	for (unsigned i = 0; i < sizeof(font) / sizeof(*font); i++) {
		if (font[i].code != code)
			continue;
		for (int col = 0; col < 5; col++)
			for (int row = 0; row < 7; row++)
				if (font[i].col[col] & (1 << row))
					box(x + col, y + row, 1, 1, color);
		return;
	}
}

static void label(const unsigned short *text, int center, int y, uint16_t color) {
	int len = 0;
	while (text[len])
		len++;
	int x = center - 3 * len;
	for (int i = 0; i < len; i++)
		glyph(text[i], x + 6 * i, y, color);
}

static void counter(int n, int x) {
	do {
		glyph('0' + n % 10, x, 13, GOLD);
		x -= 6;
		n /= 10;
	} while (n);
}

static void compact_hud(const struct game *g, bool ru) {
	int mid = screen_width / 2;
	box(0, 0, screen_width, 22, INK);
	for (int i = 0; i < COUNT; i++) {
		int x = mid - 60 + i * 8;
		bool eaten = g->gap[i] < 0;
		box(x, 1, 7, 10, eaten ? RGB(0x125461) : BLUE);
		glyph('0' + g->digit[i], x + 1, 2, eaten ? AQUA : WHITE);
		if (eaten)
			box(x, 10, 7, 1, AQUA);
	}
	label(ru ? u"КРУГ" : u"LAP", mid - 50, 13, WHITE);
	counter(g->pass % 1000, mid - 24);
	label(ru ? u"ЕЩЁ" : u"LEFT", mid + 34, 13, WHITE);
	counter(g->left, mid + 56);
	glyph('5', mid - 14, 13, WHITE);
	for (int i = 0; i < 8; i++)
		box(mid - 6 + i * 3, 14, 2, 5,
		        (RECHARGE - g->charge) * 8 >= (i + 1) * RECHARGE ? AQUA : BLUE);
	if (g->mode == RUN && g->flash) {
		panel(mid - 28, 23, 56, 11, INK);
		label(ru ? u"+1 ЦИФРА" : u"+1 DIGIT", mid, 25, ROSE);
	}
}

static void compact_ui(const struct game *g, bool ru) {
	int mid = screen_width / 2;
	const unsigned short *keys = ru ? u"СТРЕЛКИ-БЕГ  5-ЛОВИ" : u"ARROWS-MOVE  5-GRAB";
	const unsigned short *action;
	if (g->mode != INTRO)
		compact_hud(g, ru);
	if (g->mode == RUN)
		return;
	int y = screen_height * 223 / HEIGHT;
	if (g->mode == INTRO) {
		box(0, y - 40, screen_width, 40, NIGHT);
		label(ru ? u"СОБЕРИ ВСЕ 15 ЦИФР" : u"CATCH ALL 15 DIGITS", mid, y - 38, WHITE);
		label(ru ? u"ПОБЕГ: +1 ЦИФРА" : u"ESCAPE: +1 DIGIT", mid, y - 27, WHITE);
		label(keys, mid, y - 16, AQUA);
		action = ru ? u"ОК  ИГРАТЬ" : u"OK  PLAY";
	} else {
		bool won = g->mode == WIN;
		label(won ? (ru ? u"ПОБЕДА!" : u"VICTORY!") : (ru ? u"ПАУЗА" : u"PAUSED"),
		        mid, screen_height * 70 / HEIGHT - 3, won ? GOLD : AQUA);
		label(won ? (ru ? u"ВСЕ ЦИФРЫ СОБРАНЫ" : u"ALL DIGITS CAUGHT") : keys,
		        mid, screen_height * 181 / HEIGHT - 3, WHITE);
		action = won ? (ru ? u"ОК  ЕЩЁ РАЗ" : u"OK  PLAY AGAIN") : (ru ? u"ОК  ДАЛЬШЕ" : u"OK  RESUME");
	}
	panel(mid - 47, y - 5, 94, 14, RGB(0xb94f35));
	panel(mid - 47, y - 7, 94, 14, GOLD);
	box(mid - 45, y - 7, 90, 1, WHITE);
	label(action, mid, y - 3, INK);
}

void draw(const struct game *g, uint16_t *pixels, bool ru, int width, int height) {
	bool compact = width >= 128 && height >= 120 && (width < 220 || height < 220);
	screen = pixels;
	screen_width = WIDTH;
	screen_height = HEIGHT;
	scene(g, ru, compact);
	if (width == WIDTH && height == HEIGHT)
		return;
	/* Shrinking in place always reads at or ahead of the write cursor. */
	for (int y = 0; y < height; ++y)
		for (int x = 0; x < width; ++x)
			pixels[y * width + x] = pixels[(y * HEIGHT / height) * WIDTH + x * WIDTH / width];
	if (compact) {
		screen_width = width;
		screen_height = height;
		compact_ui(g, ru);
	}
}
