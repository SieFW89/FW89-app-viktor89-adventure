/* SPDX-License-Identifier: MIT */
#include "game.h"
#include "sound.h"
#include <fw89/fw89.h>
#include <fw89/package.h>
#include <fw89/timer.h>
#include <stdlib.h>
#include <string.h>

struct adventure {
	struct game game;
	struct sound sound;
	fw89_element image;
	int width, height, timer;
	bool ru;
	uint16_t frame[WIDTH * HEIGHT];
};

static void render(struct adventure *a) {
	draw(&a->game, a->frame, a->ru);
	if (a->width == WIDTH && a->height == HEIGHT)
		return;
	/* Shrinking in place always reads at or ahead of the write cursor. */
	for (int y = 0; y < a->height; ++y)
		for (int x = 0; x < a->width; ++x)
			a->frame[y * a->width + x] =
			        a->frame[(y * HEIGHT / a->height) * WIDTH + x * WIDTH / a->width];
}

static void build(fw89_screen *s) {
	struct adventure *a = fw89_screen_data(s);
	a->ru = !strcmp(fw89_language_current_code(), "ru");
	static const char *const labels[][2] = {[INTRO] = {"Play", "Играть"},
	        [RUN] = {"Pause", "Пауза"},
	        [PAUSE] = {"Resume", "Дальше"},
	        [WIN] = {"Again", "Ещё раз"}};
	fw89_screen_set_layout(s, FW89_SCREEN_LAYOUT_NO_PADDING);
	fw89_screen_set_title(s, a->sound.muted ?
	        (a->ru ? "Без звука · " FW89_APP_TITLE : "Muted · " FW89_APP_TITLE) :
	        a->sound.music ? (a->ru ? "Музыка · " FW89_APP_TITLE : "Music · " FW89_APP_TITLE) :
	        FW89_APP_TITLE);
	fw89_screen_set_softkeys(s, labels[a->game.mode][a->ru],
	        a->game.mode == RUN ? FW89_ICON_STAR : FW89_ICON_PLAY, a->ru ? "Выход" : "Exit");
	fw89_element root = fw89_screen_set_panel(s, FW89_GAP_0);
	fw89_panel_get_inner_size(s, &a->width, &a->height);
	if (a->width > WIDTH)
		a->width = WIDTH;
	if (a->height > HEIGHT)
		a->height = HEIGHT;
	render(a);
	a->image = fw89_panel_add_image(
	        s, root, FW89_ELEMENT_ALIGN_CENTER, a->frame, a->width, a->height, a->width);
}

static void update(fw89_screen *s, enum mode before) {
	struct adventure *a = fw89_screen_data(s);
	enum cue cue = a->game.cue;
	a->game.cue = QUIET;
	if (a->game.mode == PAUSE)
		cue = HOLD;
	else if (before != RUN && a->game.mode == RUN)
		cue = before == PAUSE ? RESUME : BEGIN;
	sound_update(&a->sound, fw89_screen_app(s), cue);
	if (before != a->game.mode) {
		if (a->game.mode != RUN) {
			fw89_timer_stop(a->timer);
			a->timer = 0;
		}
		fw89_app_set_keep_screen_on(fw89_screen_app(s), a->game.mode == RUN);
		fw89_screen_rebuild(s);
	} else {
		render(a);
		fw89_element_redraw_image(s, a->image);
	}
}

static void advance(void *context) {
	struct adventure *a = fw89_screen_data(context);
	unsigned ticks = a->game.ticks;
	advance_to(&a->game, fw89_uptime_ms());
	if (ticks == a->game.ticks)
		return;
	update(context, RUN);
}

static bool key(fw89_screen *s, const struct fw89_key *k) {
	struct adventure *a = fw89_screen_data(s);
	struct game *g = &a->game;
	enum mode before = g->mode;
	if (k->type != FW89_KEY_PRESS && k->type != FW89_KEY_REPEAT)
		return false;
	int n = fw89_key_digit(k);
	if (n == 0 || k->code == FW89_KEY_CODE_STAR) {
		if (k->type == FW89_KEY_PRESS) {
			if (n == 0)
				a->sound.muted = !a->sound.muted;
			else
				a->sound.music = !a->sound.music;
			sound_stop(&a->sound);
			if (g->mode == RUN && (n == 0 || a->sound.music))
				sound_update(&a->sound, fw89_screen_app(s), RESUME);
			fw89_screen_rebuild(s);
		}
		return true;
	}
	bool action = k->role == FW89_KEY_ROLE_SOFT_LEFT;
	bool select = action || k->role == FW89_KEY_ROLE_CENTER || n == 5;
	bool arrow = k->role >= FW89_KEY_ROLE_UP && k->role <= FW89_KEY_ROLE_RIGHT;
	if (!select && (before != RUN || (!arrow && (n < 1 || n > 9))))
		return false;
	if (select && k->type != FW89_KEY_PRESS)
		return true;
	uint32_t now = fw89_uptime_ms();
	advance_to(g, now);
	if (before != g->mode) {
		/* A tick just won the game. This press belongs to the previous round. */
		update(s, before);
		return true;
	}
	if (select) {
		if (before != RUN) {
			a->timer = fw89_timer_start_foreground(fw89_screen_app(s), TICK_MS, advance, s);
			if (a->timer <= 0)
				return true;
			if (before == PAUSE)
				g->mode = RUN;
			else
				start(g, now ^ g->rng);
			g->last_ms = now;
		} else if (action)
			g->mode = PAUSE;
		else
			pulse(g);
	} else if (n >= 1 && n <= 9)
		move(g, (n - 1) % 3 - 1, (n - 1) / 3 - 1);
	else
		move(g, (k->role == FW89_KEY_ROLE_RIGHT) - (k->role == FW89_KEY_ROLE_LEFT),
		        (k->role == FW89_KEY_ROLE_DOWN) - (k->role == FW89_KEY_ROLE_UP));
	update(s, before);
	return true;
}

static void destroy(fw89_screen *s) {
	struct adventure *a = fw89_screen_data(s);
	fw89_timer_stop(a->timer);
	sound_stop(&a->sound);
	fw89_app_set_data(fw89_screen_app(s), NULL);
	free(a);
}

static int create(fw89_app *app) {
	static const struct fw89_screen_definition screen = {
	        .id = "game", .build = build, .key = key, .destroy = destroy};
	struct adventure *a = calloc(1, sizeof(*a));
	if (!a)
		return -1;
	if (fw89_screen_push(app, &screen, a)) {
		fw89_app_set_data(app, a);
		return 0;
	}
	free(a);
	return -1;
}

static void background(fw89_app *app) {
	struct adventure *a = fw89_app_data(app);
	if (a)
		sound_stop(&a->sound);
}

static void foreground(fw89_app *app) {
	struct adventure *a = fw89_app_data(app);
	if (a && a->game.mode == RUN)
		sound_update(&a->sound, app, RESUME);
}

const struct fw89_app_definition adventure_app = {.id = FW89_APP_NAME,
        .name = FW89_APP_TITLE,
        .icon = FW89_ICON_GAME_CONTROLLER,
        .create = create,
        .pause = background,
        .resume = foreground};
FW89_APP(FW89_APP_NAME, FW89_APP_VERSION, adventure_app);
FW89_TITLE(FW89_APP_TITLE);
