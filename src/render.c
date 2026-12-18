#include <math.h>
#include <string.h>
#include "game.h"

// 8x8 dither patterns: 8 rows of pixels followed by 8 rows of mask.
static LCDPattern gray50 = {
	0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55,
	0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

#define GRAY50 ((LCDColor)(uintptr_t)gray50)

static LCDFont* font = NULL;

static LCDBitmapTable* scooterTable = NULL;
static LCDBitmapTable* rivalsTable = NULL;
static LCDBitmapTable* carTable = NULL;
static LCDBitmap* rampImg = NULL;
static LCDBitmap* potholeImg = NULL;
static LCDBitmap* roadImg = NULL;
static LCDBitmap* lampImg = NULL;
static LCDBitmap* cloudImg = NULL;
static LCDBitmap* boostImg = NULL;
#define BUILDING_TYPES 3
static LCDBitmap* buildingImgs[BUILDING_TYPES];

#define ROAD_TILE_Y 122 // screen y of the top of images/road.png
#define ROAD_TILE_W 40
#define SIDEWALK_Y ROAD_TILE_Y

static LCDBitmap* load_image(PlaydateAPI* pd, const char* path)
{
	const char* err = NULL;
	LCDBitmap* bmp = pd->graphics->loadBitmap(path, &err);
	if (bmp == NULL)
		pd->system->error("Couldn't load %s: %s", path, err ? err : "unknown");
	return bmp;
}

void render_init(Game* g)
{
	PlaydateAPI* pd = g->pd;
	const char* err = NULL;

	font = pd->graphics->loadFont("/System/Fonts/Asheville-Sans-14-Bold.pft", &err);
	if (font == NULL)
		pd->system->error("Couldn't load font: %s", err ? err : "unknown");
	else
		pd->graphics->setFont(font);

	scooterTable = pd->graphics->loadBitmapTable("images/scooter", &err);
	if (scooterTable == NULL)
		pd->system->error("Couldn't load images/scooter: %s", err ? err : "unknown");

	rivalsTable = pd->graphics->loadBitmapTable("images/rivals", &err);
	if (rivalsTable == NULL)
		pd->system->error("Couldn't load images/rivals: %s", err ? err : "unknown");
	carTable = pd->graphics->loadBitmapTable("images/car", &err);
	if (carTable == NULL)
		pd->system->error("Couldn't load images/car: %s", err ? err : "unknown");

	rampImg = load_image(pd, "images/ramp");
	potholeImg = load_image(pd, "images/pothole");
	roadImg = load_image(pd, "images/road");
	lampImg = load_image(pd, "images/lamp");
	cloudImg = load_image(pd, "images/cloud");
	boostImg = load_image(pd, "images/boost");
	buildingImgs[0] = load_image(pd, "images/building-shop");
	buildingImgs[1] = load_image(pd, "images/building-flats");
	buildingImgs[2] = load_image(pd, "images/building-cafe");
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

static int bitmap_height(PlaydateAPI* pd, LCDBitmap* bmp)
{
	int w = 0, h = 0;
	pd->graphics->getBitmapData(bmp, &w, &h, NULL, NULL, NULL);
	return h;
}

// Calls fn for every slot of a repeating, parallax-scrolled layer that is on screen.
#define FOR_EACH_SLOT(scrollX, slotW, idx, screenX) \
	for (int idx = (int)floorf((scrollX) / (slotW)) - 1, _end = idx + SCREEN_W / (slotW) + 3; idx < _end; idx++) \
		for (int screenX = idx * (slotW) - (int)(scrollX), _once = 1; _once; _once = 0)

// ---------------------------------------------------------------- background

static void draw_city(Game* g)
{
	PlaydateAPI* pd = g->pd;
	float px = g->player.x;

	// Clouds drift slowly far away
	FOR_EACH_SLOT(px * 0.1f, 120, i, x)
	{
		unsigned int h = hash_u32(i + 1000);
		if (h % 2 == 0)
			pd->graphics->drawBitmap(cloudImg, x + (int)(h % 60), 28 + (int)((h >> 4) % 26), kBitmapUnflipped);
	}

	// Buildings at mid distance
	FOR_EACH_SLOT(px * 0.5f, 64, i, x)
	{
		unsigned int h = hash_u32(i);
		LCDBitmap* b = buildingImgs[h % BUILDING_TYPES];
		int bh = bitmap_height(pd, b);
		pd->graphics->drawBitmap(b, x + (int)((h >> 8) % 4), SIDEWALK_Y - bh + 1, kBitmapUnflipped);
	}
}

static void draw_road(Game* g)
{
	PlaydateAPI* pd = g->pd;
	float px = g->player.x;

	FOR_EACH_SLOT(px, ROAD_TILE_W, i, x)
	{
		(void)i;
		pd->graphics->drawBitmap(roadImg, x, ROAD_TILE_Y, kBitmapUnflipped);
	}

	// Street lamps on the sidewalk, moving with the road
	FOR_EACH_SLOT(px, 160, i, x)
	{
		(void)i;
		pd->graphics->drawBitmap(lampImg, x + PLAYER_SCREEN_X, SIDEWALK_Y + 10 - 52, kBitmapUnflipped);
	}

	// start and finish lines (checkered)
	float lines[2] = { 0.0f, g->trackLength };
	for (int k = 0; k < 2; k++)
	{
		int sx = world_to_screen_x(g, lines[k]);
		if (sx < -20 || sx > SCREEN_W + 20)
			continue;
		for (int y = ROAD_TOP + 1, row = 0; y < ROAD_BOTTOM; y += 6, row++)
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
	g->pd->graphics->drawBitmap(potholeImg, sx - 1, y - 6, kBitmapUnflipped);
}

static void draw_ramp_lane(Game* g, const TrackObject* o, int lane)
{
	int sx = world_to_screen_x(g, o->x);
	if (sx < -100 || sx > SCREEN_W + 20)
		return;
	int base = (int)lane_base_y((float)lane);
	g->pd->graphics->drawBitmap(rampImg, sx, base - (int)RAMP_H + 1, kBitmapUnflipped);
}

static void draw_boost_pickup(Game* g, const TrackObject* o)
{
	if (o->hit)
		return;
	int sx = world_to_screen_x(g, o->x);
	if (sx < -20 || sx > SCREEN_W + 20)
		return;
	// Floats above the lane and bobs up and down.
	int bob = (int)(sinf((float)g->raceFrames * 0.2f + o->x) * 2.0f);
	int y = (int)lane_base_y((float)o->lane) - 22 + bob;
	g->pd->graphics->fillEllipse(sx + 3, (int)lane_base_y((float)o->lane) - 3, 10, 4, 0.0f, 360.0f, GRAY50);
	g->pd->graphics->drawBitmap(boostImg, sx, y, kBitmapUnflipped);
}

// ---------------------------------------------------------------- scooter

// Table frames (see tools/scooter_art.py): 0-1 upright, 2-3 tucked.
#define FRAME_TUCKED 2
#define SPRITE_SIZE 48
#define SPRITE_AXLE_ROW 41   // row of both axles
#define SPRITE_GROUND_ROW 47 // row where the tyres touch the road
#define SPRITE_REAR_AXLE_X 10

// Draws a 48x48 scooter-and-rider frame centred on screenX with its tyres on groundY.
static void draw_rider_bitmap(PlaydateAPI* pd, LCDBitmap* bmp, int screenX, int groundY, float pitch, bool wheelie)
{
	const int left = screenX - SPRITE_SIZE / 2;
	if (fabsf(pitch) < 1.0f)
	{
		// Unrotated: draw pixel-perfect.
		pd->graphics->drawBitmap(bmp, left, groundY - SPRITE_GROUND_ROW, kBitmapUnflipped);
	}
	else if (wheelie)
	{
		// Wheelie: pivot on the back tyre's contact patch. Playdate rotates clockwise.
		const float cx = SPRITE_REAR_AXLE_X + 1.0f, cy = (float)SPRITE_GROUND_ROW;
		pd->graphics->drawRotatedBitmap(bmp, left + (int)cx, groundY, -pitch,
			cx / SPRITE_SIZE, cy / SPRITE_SIZE, 1.0f, 1.0f);
	}
	else
	{
		// In the air or crashing: rotate around the middle of the axle line.
		const int dy = SPRITE_GROUND_ROW - SPRITE_AXLE_ROW;
		pd->graphics->drawRotatedBitmap(bmp, screenX, groundY - dy, -pitch,
			0.5f, (float)SPRITE_AXLE_ROW / SPRITE_SIZE, 1.0f, 1.0f);
	}
}

static void draw_speed_lines(Game* g, int groundY)
{
	PlaydateAPI* pd = g->pd;
	for (int i = 0; i < 5; i++)
	{
		int y = groundY - 8 - i * 7;
		int len = 14 + (int)((g->raceFrames * 7 + i * 13) % 20);
		int x = PLAYER_SCREEN_X - 30 - (int)((g->raceFrames * 11 + i * 29) % 40);
		pd->graphics->drawLine(x - len, y, x, y, 1, kColorBlack);
	}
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

	int frame = (p->speed > 0.1f) ? ((int)(p->x / 8.0f) & 1) : 0;
	if (p->tucked)
		frame += FRAME_TUCKED;
	LCDBitmap* bmp = pd->graphics->getTableBitmap(scooterTable, frame);
	if (bmp == NULL)
		return;

	int groundY = (int)(baseY - p->z);
	if (p->boostTimer > 0)
		draw_speed_lines(g, groundY);

	draw_rider_bitmap(pd, bmp, PLAYER_SCREEN_X, groundY, pitch,
		!p->airborne && !p->onRamp && p->crashTimer == 0 && pitch > 0.0f);
}

static void draw_rival(Game* g, const Rival* r)
{
	PlaydateAPI* pd = g->pd;
	int sx = world_to_screen_x(g, r->x);
	if (sx < -40 || sx > SCREEN_W + 40)
		return;
	if (r->crashTimer > 0 && (r->crashTimer / 3) % 2 == 0)
		return;

	float baseY = lane_base_y(r->lane);
	if (r->z > 1.0f)
	{
		int w = 34 - (int)(r->z * 0.3f);
		if (w < 12) w = 12;
		pd->graphics->fillEllipse(sx - w / 2, (int)baseY - 3, w, 6, 0.0f, 360.0f, GRAY50);
	}

	int frame = r->sprite + ((r->speed > 0.1f) ? ((int)(r->x / 8.0f) & 1) : 0);
	LCDBitmap* bmp = pd->graphics->getTableBitmap(rivalsTable, frame);
	if (bmp == NULL)
		return;
	draw_rider_bitmap(pd, bmp, sx, (int)(baseY - r->z), r->pitch,
		!r->airborne && !r->onRamp && r->crashTimer == 0 && r->pitch > 0.0f);
}

static void draw_car(Game* g, const Car* c)
{
	PlaydateAPI* pd = g->pd;
	int sx = world_to_screen_x(g, c->x);
	if (sx < -(int)CAR_W - 10 || sx > SCREEN_W + 10)
		return;
	int base = (int)lane_base_y(c->lane);
	LCDBitmap* bmp = pd->graphics->getTableBitmap(carTable, (int)(c->x / 8.0f) & 1);
	if (bmp == NULL)
		return;
	pd->graphics->drawBitmap(bmp, sx, base - 35, kBitmapUnflipped);

	// Flashing indicator and an arrow showing which way it's about to swerve.
	if (c->signalTimer > 1 && (g->raceFrames / 4) % 2 == 0)
	{
		int ax = sx + (int)CAR_W / 2, ay = base - 44;
		pd->graphics->fillRect(sx + (int)CAR_W - 6, base - 15, 5, 3, kColorBlack);
		if (c->pendingLane < (int)(c->lane + 0.5f))
			pd->graphics->fillTriangle(ax - 6, ay + 5, ax + 6, ay + 5, ax, ay - 2, kColorBlack);
		else
			pd->graphics->fillTriangle(ax - 6, ay - 2, ax + 6, ay - 2, ax, ay + 5, kColorBlack);
	}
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

	if (g->crankMode == CRANK_THROTTLE)
	{
		pd->system->formatString(&s, "%d%%", (int)(p->throttle * 100.0f + 0.5f));
		if (s) { draw_text(pd, s, meterX + meterW + 6, 3); pd->system->realloc(s, 0); s = NULL; }
	}
	else if (g->crankMode == CRANK_GEARS)
	{
		pd->system->formatString(&s, "G%d", p->gear);
		if (s) { draw_text(pd, s, meterX + meterW + 6, 3); pd->system->realloc(s, 0); s = NULL; }
	}

	// Progress bar
	int barX = 304, barW = 90;
	pd->graphics->drawLine(barX, 11, barX + barW, 11, 1, kColorBlack);
	pd->graphics->fillRect(barX + barW - 2, 6, 3, 10, kColorBlack);
	for (int i = 0; i < RIVAL_COUNT; i++)
	{
		float rp = g->rivals[i].x / g->trackLength;
		if (rp > 1.0f) rp = 1.0f;
		pd->graphics->drawEllipse(barX + (int)(rp * barW) - 3, 8, 7, 7, 1, 0.0f, 360.0f, kColorBlack);
	}
	float prog = p->x / g->trackLength;
	if (prog > 1.0f) prog = 1.0f;
	pd->graphics->fillEllipse(barX + (int)(prog * barW) - 3, 8, 7, 7, 0.0f, 360.0f, kColorBlack);

	// Race position
	pd->graphics->fillRect(0, 225, SCREEN_W, SCREEN_H - 225, kColorWhite);
	pd->system->formatString(&s, "POS %d/%d", player_position(g), RACER_COUNT);
	if (s) { draw_text(pd, s, 4, 225); pd->system->realloc(s, 0); s = NULL; }

	// Boosts in stock
	for (int i = 0; i < MAX_BOOSTS; i++)
	{
		int bx = 150 + i * 18;
		if (i < g->boosts)
			pd->graphics->drawBitmap(boostImg, bx, 224, kBitmapUnflipped);
		else
			pd->graphics->drawEllipse(bx + 3, 228, 10, 10, 1, 0.0f, 360.0f, kColorBlack);
	}

	if (g->crankDocked && g->state != RACE_FINISHED)
	{
		const char* hint = (g->crankMode == CRANK_GEARS) ? "Docked: auto gears"
			: (g->crankMode == CRANK_THROTTLE) ? "Docked: Right = gas" : "Docked: hold A";
		int w = pd->graphics->getTextWidth(font, hint, strlen(hint), kASCIIEncoding, 0);
		draw_text(pd, hint, SCREEN_W - w - 4, 225);
	}
	else if (g->crankMode == CRANK_GEARS && p->redlineFrames > 8 && p->gear < 4)
	{
		draw_text(pd, "SHIFT UP!", SCREEN_W - 90, 225);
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
		static const char* places[RACER_COUNT] = { "1st", "2nd", "3rd", "4th" };
		char t[16];
		int boxX = 100, boxY = 32, boxW = 200, boxH = 24 + g->resultCount * 20 + 26;
		pd->graphics->fillRect(boxX, boxY, boxW, boxH, kColorWhite);
		pd->graphics->drawRect(boxX, boxY, boxW, boxH, kColorBlack);
		pd->graphics->drawRect(boxX + 2, boxY + 2, boxW - 4, boxH - 4, kColorBlack);
		draw_text_centered(pd, "RESULTS", boxY + 6);
		for (int i = 0; i < g->resultCount; i++)
		{
			const Result* r = &g->results[i];
			int y = boxY + 26 + i * 20;
			if (r->isPlayer)
				pd->graphics->fillRect(boxX + 6, y - 1, boxW - 12, 18, GRAY50);
			if (r->isPlayer)
				pd->graphics->fillRect(boxX + 8, y, boxW - 16, 16, kColorWhite);
			format_time(t, sizeof(t), r->frames);
			draw_text(pd, places[i], boxX + 12, y);
			draw_text(pd, r->name, boxX + 52, y);
			draw_text(pd, t, boxX + boxW - 70, y);
		}
		draw_text_centered(pd, "A: race again", boxY + boxH - 22);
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
			else if (o->type == OBJ_RAMP && o->lane == lane) draw_ramp_lane(g, o, lane);
			else if (o->type == OBJ_BOOST && o->lane == lane) draw_boost_pickup(g, o);
		}
		for (int i = 0; i < g->carCount; i++)
			if ((int)(g->cars[i].lane + 0.5f) == lane)
				draw_car(g, &g->cars[i]);
		for (int i = 0; i < RIVAL_COUNT; i++)
			if ((int)(g->rivals[i].lane + 0.5f) == lane)
				draw_rival(g, &g->rivals[i]);
		if (lane == playerLane)
			draw_scooter(g);
	}

	draw_hud(g);
	draw_overlay(g);
}
