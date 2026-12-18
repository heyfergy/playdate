#include <math.h>
#include <string.h>
#include "game.h"

// 8x8 dither patterns: 8 rows of pixels followed by 8 rows of mask.
static LCDPattern gray50 = {
	0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55,
	0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};
static LCDPattern gray75 = { // mostly white
	0xFF, 0xDD, 0xFF, 0x77, 0xFF, 0xDD, 0xFF, 0x77,
	0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

#define GRAY50 ((LCDColor)(uintptr_t)gray50)
#define GRAY75 ((LCDColor)(uintptr_t)gray75)

static const float PI_F = 3.14159265f;
static LCDFont* font = NULL;

void render_init(Game* g)
{
	const char* err = NULL;
	font = g->pd->graphics->loadFont("/System/Fonts/Asheville-Sans-14-Bold.pft", &err);
	if (font == NULL)
		g->pd->system->error("Couldn't load font: %s", err ? err : "unknown");
	else
		g->pd->graphics->setFont(font);
}

static void draw_text(PlaydateAPI* pd, const char* s, int x, int y)
{
	pd->graphics->drawText(s, strlen(s), kASCIIEncoding, x, y);
}

static void draw_text_centered(PlaydateAPI* pd, const char* s, int y)
{
	int w = pd->graphics->getTextWidth(font, s, strlen(s), kASCIIEncoding, 0);
	draw_text(pd, s, (SCREEN_W - w) / 2, y);
}

static unsigned int hash_u32(int i)
{
	unsigned int h = (unsigned int)i * 2654435761u;
	h ^= h >> 13;
	h *= 0x5bd1e995u;
	h ^= h >> 15;
	return h;
}

static int world_to_screen_x(const Game* g, float worldX)
{
	return (int)(worldX - g->player.x) + PLAYER_SCREEN_X;
}

// ---------------------------------------------------------------- background

static void draw_city(Game* g)
{
	PlaydateAPI* pd = g->pd;
	const int blockW = 36;
	const int groundY = ROAD_TOP - 10;
	float scroll = g->player.x * 0.35f;
	int first = (int)floorf(scroll / blockW) - 1;
	int offset = (int)(scroll - (float)(first * blockW));

	for (int i = 0; i < SCREEN_W / blockW + 3; i++)
	{
		int idx = first + i;
		unsigned int h = hash_u32(idx);
		int height = 30 + (int)(h % 60);
		int w = blockW - (int)((h >> 8) % 6);
		int x = i * blockW - offset;
		int top = groundY - height;

		pd->graphics->fillRect(x, top, w, height, GRAY50);
		pd->graphics->drawRect(x, top, w, height, kColorBlack);

		// windows
		for (int wy = top + 5; wy < groundY - 8; wy += 10)
			for (int wx = x + 5; wx < x + w - 6; wx += 9)
				if (hash_u32(idx * 97 + wx * 7 + wy) % 3 != 0)
					pd->graphics->fillRect(wx, wy, 4, 5, kColorWhite);
	}

	// sidewalk
	pd->graphics->fillRect(0, groundY, SCREEN_W, ROAD_TOP - groundY, kColorWhite);
	pd->graphics->drawLine(0, groundY, SCREEN_W, groundY, 1, kColorBlack);
	int slab = (int)fmodf(g->player.x, 24.0f);
	for (int x = -slab; x < SCREEN_W; x += 24)
		pd->graphics->drawLine(x, groundY, x - 6, ROAD_TOP, 1, kColorBlack);
}

static void draw_road(Game* g)
{
	PlaydateAPI* pd = g->pd;

	pd->graphics->fillRect(0, ROAD_TOP, SCREEN_W, ROAD_BOTTOM - ROAD_TOP, GRAY75);
	pd->graphics->drawLine(0, ROAD_TOP, SCREEN_W, ROAD_TOP, 3, kColorBlack);
	pd->graphics->drawLine(0, ROAD_BOTTOM, SCREEN_W, ROAD_BOTTOM, 3, kColorBlack);

	// dashed lane dividers
	int dash = (int)fmodf(g->player.x, 40.0f);
	for (int l = 0; l < LANE_COUNT - 1; l++)
	{
		int y = (int)lane_base_y((float)l) + LANE_SPACING / 2;
		for (int x = -dash; x < SCREEN_W; x += 40)
			pd->graphics->fillRect(x, y, 20, 2, kColorWhite);
	}

	// verge below the road (kept white so the status line is readable)
	pd->graphics->fillRect(0, ROAD_BOTTOM + 2, SCREEN_W, SCREEN_H - ROAD_BOTTOM - 2, kColorWhite);

	// start and finish lines (checkered)
	float lines[2] = { 0.0f, g->trackLength };
	for (int k = 0; k < 2; k++)
	{
		int sx = world_to_screen_x(g, lines[k]);
		if (sx < -20 || sx > SCREEN_W + 20)
			continue;
		for (int y = ROAD_TOP + 2, row = 0; y < ROAD_BOTTOM; y += 6, row++)
		{
			pd->graphics->fillRect(sx + ((row & 1) ? 6 : 0), y, 6, 6, kColorBlack);
			pd->graphics->fillRect(sx + ((row & 1) ? 0 : 6), y, 6, 6, kColorWhite);
		}
	}
}

// ---------------------------------------------------------------- objects

static void draw_pothole(Game* g, const TrackObject* o)
{
	int sx = world_to_screen_x(g, o->x);
	if (sx < -40 || sx > SCREEN_W + 40)
		return;
	int y = (int)lane_base_y((float)o->lane);
	g->pd->graphics->fillEllipse(sx, y - 4, (int)o->len, 8, 0.0f, 360.0f, kColorBlack);
	g->pd->graphics->drawEllipse(sx - 2, y - 6, (int)o->len + 4, 12, 1, 0.0f, 360.0f, GRAY50);
}

static void draw_ramp_lane(Game* g, const TrackObject* o, int lane)
{
	int sx = world_to_screen_x(g, o->x);
	if (sx < -100 || sx > SCREEN_W + 20)
		return;
	int base = (int)lane_base_y((float)lane);
	int len = (int)o->len;
	int h = (int)o->height;
	int pts[] = { sx, base, sx + len, base - h, sx + len, base };
	g->pd->graphics->fillPolygon(3, pts, GRAY50, kPolygonFillNonZero);
	g->pd->graphics->drawLine(sx, base, sx + len, base - h, 2, kColorBlack);
	g->pd->graphics->drawLine(sx + len, base - h, sx + len, base, 2, kColorBlack);
}

// ---------------------------------------------------------------- scooter

typedef struct { float x, y, c, s; } Xform;

static void xf_point(const Xform* t, float lx, float ly, int* outX, int* outY)
{
	// local coordinates: x forward, y up. Screen y grows downward.
	*outX = (int)(t->x + lx * t->c - ly * t->s);
	*outY = (int)(t->y - (lx * t->s + ly * t->c));
}

static void xf_line(PlaydateAPI* pd, const Xform* t, float x1, float y1, float x2, float y2, int w)
{
	int ax, ay, bx, by;
	xf_point(t, x1, y1, &ax, &ay);
	xf_point(t, x2, y2, &bx, &by);
	pd->graphics->drawLine(ax, ay, bx, by, w, kColorBlack);
}

static void xf_circle(PlaydateAPI* pd, const Xform* t, float cx, float cy, int r, LCDColor color)
{
	int x, y;
	xf_point(t, cx, cy, &x, &y);
	pd->graphics->fillEllipse(x - r, y - r, r * 2, r * 2, 0.0f, 360.0f, color);
}

static void draw_scooter(Game* g)
{
	PlaydateAPI* pd = g->pd;
	Player* p = &g->player;

	float baseY = lane_base_y(p->lane);

	// Crash blink
	if (p->crashTimer > 0 && (p->crashTimer / 3) % 2 == 0)
		return;

	// Shadow while in the air
	if (p->z > 1.0f)
	{
		int w = 34 - (int)(p->z * 0.3f);
		if (w < 12) w = 12;
		pd->graphics->fillEllipse(PLAYER_SCREEN_X - w / 2, (int)baseY - 3, w, 6, 0.0f, 360.0f, GRAY50);
	}

	float pitch = p->pitch;
	if (p->wobbleTimer > 0)
		pitch += sinf((float)p->wobbleTimer * 1.3f) * 6.0f;

	float rad = pitch * PI_F / 180.0f;
	Xform t = { (float)PLAYER_SCREEN_X, baseY - p->z, cosf(rad), sinf(rad) };

	// Body: rounded rear cowl in the vintage scooter style
	float cowl[][2] = { {-21, 8}, {-20, 14}, {-15, 18}, {-3, 18}, {0, 12}, {-2, 7}, {-14, 5} };
	int n = (int)(sizeof(cowl) / sizeof(cowl[0]));
	int pts[2 * 7];
	for (int i = 0; i < n; i++)
		xf_point(&t, cowl[i][0], cowl[i][1], &pts[i * 2], &pts[i * 2 + 1]);
	pd->graphics->fillPolygon(n, pts, kColorBlack, kPolygonFillNonZero);

	xf_line(pd, &t, -2, 7, 9, 7, 3);    // floorboard
	xf_line(pd, &t, 9, 7, 12, 23, 4);   // leg shield / steering column
	xf_line(pd, &t, 12, 4, 15, 9, 2);   // front fork
	xf_line(pd, &t, 10, 24, 16, 25, 2); // handlebar
	xf_circle(pd, &t, 16, 22, 2, kColorBlack); // headlamp

	// Rider
	xf_line(pd, &t, -7, 19, -2, 31, 4);  // torso
	xf_circle(pd, &t, 0, 36, 4, kColorBlack); // helmet
	xf_line(pd, &t, -2, 30, 12, 25, 2);  // arm
	xf_line(pd, &t, -5, 19, 4, 15, 3);   // thigh
	xf_line(pd, &t, 4, 15, 5, 8, 3);     // shin

	// Wheels (small, like the real thing)
	xf_circle(pd, &t, -13, 5, 5, kColorBlack);
	xf_circle(pd, &t, -13, 5, 2, kColorWhite);
	xf_circle(pd, &t, 14, 5, 5, kColorBlack);
	xf_circle(pd, &t, 14, 5, 2, kColorWhite);
}

// ---------------------------------------------------------------- HUD

static void format_time(char* buf, int len, int frames)
{
	int cs = (frames * 100) / 30;
	int m = cs / 6000;
	int s = (cs / 100) % 60;
	int c = cs % 100;
	// avoid pulling in printf for floats
	buf[0] = '\0';
	if (len < 9) return;
	buf[0] = (char)('0' + (m % 10));
	buf[1] = ':';
	buf[2] = (char)('0' + s / 10);
	buf[3] = (char)('0' + s % 10);
	buf[4] = '.';
	buf[5] = (char)('0' + c / 10);
	buf[6] = (char)('0' + c % 10);
	buf[7] = '\0';
}

static void draw_hud(Game* g)
{
	PlaydateAPI* pd = g->pd;
	Player* p = &g->player;
	char buf[48];
	char* s = NULL;

	pd->graphics->fillRect(0, 0, SCREEN_W, 22, kColorWhite);
	pd->graphics->drawLine(0, 22, SCREEN_W, 22, 1, kColorBlack);

	// Time
	format_time(buf, sizeof(buf), g->raceFrames);
	draw_text(pd, buf, 4, 3);

	// Speed (km/h-ish)
	pd->system->formatString(&s, "%d km/h", (int)(p->speed * 9.0f));
	if (s) { draw_text(pd, s, 82, 3); pd->system->realloc(s, 0); s = NULL; }

	// Rev meter
	int meterX = 170, meterW = 80;
	pd->graphics->drawRect(meterX, 6, meterW, 10, kColorBlack);
	int fill = (int)((meterW - 4) * (p->rpm > 1.0f ? 1.0f : p->rpm));
	pd->graphics->fillRect(meterX + 2, 8, fill, 6, (p->rpm > 0.9f) ? kColorBlack : GRAY50);

	if (g->crankMode == CRANK_GEARS)
	{
		pd->system->formatString(&s, "G%d", p->gear);
		if (s) { draw_text(pd, s, meterX + meterW + 6, 3); pd->system->realloc(s, 0); s = NULL; }
	}

	// Progress bar
	int barX = 290, barW = 104;
	pd->graphics->drawLine(barX, 11, barX + barW, 11, 1, kColorBlack);
	pd->graphics->fillRect(barX + barW - 2, 6, 3, 10, kColorBlack);
	float prog = p->x / g->trackLength;
	if (prog > 1.0f) prog = 1.0f;
	pd->graphics->fillEllipse(barX + (int)(prog * barW) - 3, 8, 7, 7, 0.0f, 360.0f, kColorBlack);

	// Crank mode label
	static const char* modeLabels[CRANK_MODE_COUNT] = {
		"Crank: wind to rev", "Crank: shift gears", "Crank: lean in air"
	};
	draw_text(pd, modeLabels[g->crankMode], 4, 222);

	if (g->crankDocked && g->state != RACE_FINISHED)
	{
		const char* hint = (g->crankMode == CRANK_GEARS) ? "Docked: auto gears" : "Docked: hold A";
		int w = pd->graphics->getTextWidth(font, hint, strlen(hint), kASCIIEncoding, 0);
		draw_text(pd, hint, SCREEN_W - w - 4, 222);
	}
	else if (g->crankMode == CRANK_GEARS && p->redlineFrames > 8 && p->gear < 4)
	{
		draw_text(pd, "SHIFT UP!", SCREEN_W - 90, 222);
	}
}

static void draw_overlay(Game* g)
{
	PlaydateAPI* pd = g->pd;

	if (g->state == RACE_COUNTDOWN)
	{
		int n = g->countdownFrames / 30 + 1;
		char buf[2] = { (char)('0' + n), '\0' };
		pd->graphics->fillRect(170, 60, 60, 36, kColorWhite);
		pd->graphics->drawRect(170, 60, 60, 36, kColorBlack);
		draw_text_centered(pd, buf, 70);
		draw_text_centered(pd, "Rev it up!", 102);
		return;
	}

	if (g->state == RACE_FINISHED)
	{
		char t[16], b[16];
		char* s = NULL;
		format_time(t, sizeof(t), g->raceFrames);
		format_time(b, sizeof(b), g->bestFrames);
		pd->graphics->fillRect(90, 40, 220, 80, kColorWhite);
		pd->graphics->drawRect(90, 40, 220, 80, kColorBlack);
		pd->graphics->drawRect(92, 42, 216, 76, kColorBlack);
		draw_text_centered(pd, "FINISH!", 48);
		pd->system->formatString(&s, "Time %s   Best %s", t, b);
		if (s) { draw_text_centered(pd, s, 70); pd->system->realloc(s, 0); }
		draw_text_centered(pd, "Press A to race again", 94);
		return;
	}

	if (g->messageTimer > 0)
	{
		int w = pd->graphics->getTextWidth(font, g->message, strlen(g->message), kASCIIEncoding, 0);
		int x = (SCREEN_W - w) / 2;
		pd->graphics->fillRect(x - 6, 30, w + 12, 22, kColorWhite);
		pd->graphics->drawRect(x - 6, 30, w + 12, 22, kColorBlack);
		draw_text(pd, g->message, x, 33);
	}
}

// ---------------------------------------------------------------- frame

void render_game(Game* g)
{
	PlaydateAPI* pd = g->pd;
	pd->graphics->clear(kColorWhite);

	draw_city(g);
	draw_road(g);

	// Draw back to front, one lane at a time, so near things overlap far things.
	int playerLane = (int)(g->player.lane + 0.5f);
	for (int lane = 0; lane < LANE_COUNT; lane++)
	{
		for (int i = 0; i < g->objectCount; i++)
		{
			const TrackObject* o = &g->objects[i];
			if (o->type == OBJ_POTHOLE && o->lane == lane) draw_pothole(g, o);
			else if (o->type == OBJ_RAMP) draw_ramp_lane(g, o, lane);
		}
		if (lane == playerLane)
			draw_scooter(g);
	}

	draw_hud(g);
	draw_overlay(g);
}
