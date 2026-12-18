#include <math.h>
#include <string.h>
#include "game.h"

// Rival riders and bad drivers.

#define RIVAL_GRAVITY 0.38f
#define RIVAL_CRASH_FRAMES 50
#define RIVAL_LANE_RATE 0.15f
#define CAR_LANE_RATE 0.06f
#define CAR_SIGNAL_FRAMES 24
#define POTHOLE_CRASH_SPEED 6.5f

static unsigned int rng = 1u;

static unsigned int rng_next(void)
{
	rng = rng * 1103515245u + 12345u;
	return (rng >> 16) & 0x7FFF;
}

static int rng_range(int lo, int hi) // inclusive
{
	return lo + (int)(rng_next() % (unsigned int)(hi - lo + 1));
}

static float clampf(float v, float lo, float hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

typedef struct {
	const char* name;
	int sprite;
	RiderStyle style;
	float topSpeed;
	float accel;
	int reaction;    // frames between look-aheads (higher = reacts later)
	int weaveChance; // % chance per look-ahead of a random lane change
	int lane;
} RivalSpec;

// Player top speed is 9.5 (10.2 tucked, 13 boosting), so a clean run beats all of them.
static const RivalSpec specs[RIVAL_COUNT] = {
	{ "Ace",   0, STYLE_SHOWOFF, 8.6f, 0.24f, 16, 22, 0 },
	{ "Dot",   2, STYLE_STEADY,  8.1f, 0.18f, 4,  0,  1 },
	{ "Spike", 4, STYLE_BLOCKER, 7.8f, 0.20f, 8,  3,  3 },
};

void rivals_reset(Game* g)
{
	rng = 1959u;
	for (int i = 0; i < RIVAL_COUNT; i++)
	{
		Rival* r = &g->rivals[i];
		memset(r, 0, sizeof(*r));
		r->name = specs[i].name;
		r->sprite = specs[i].sprite;
		r->topSpeed = specs[i].topSpeed;
		r->accel = specs[i].accel;
		r->reaction = specs[i].reaction;
		r->style = specs[i].style;
		r->weaveChance = specs[i].weaveChance;
		r->lane = (float)specs[i].lane;
		r->targetLane = specs[i].lane;
		r->lastPotholeX = -1000.0f;
	}
	memcpy(g->cars, g->carStart, sizeof(Car) * (size_t)g->carCount);
}

// ---------------------------------------------------------------- hazards

// Is there a pothole or car in this lane between x0 and x1?
static bool lane_blocked(const Game* g, int lane, float x0, float x1)
{
	for (int i = 0; i < g->objectCount; i++)
	{
		const TrackObject* o = &g->objects[i];
		if (o->type == OBJ_POTHOLE && o->lane == lane && o->x + o->len > x0 && o->x < x1)
			return true;
	}
	for (int i = 0; i < g->carCount; i++)
	{
		const Car* c = &g->cars[i];
		bool inLane = fabsf(c->lane - (float)lane) < 0.7f || c->targetLane == lane
			|| (c->signalTimer > 0 && c->pendingLane == lane);
		if (inLane && c->x + CAR_W > x0 - 20.0f && c->x < x1)
			return true;
	}
	return false;
}

static bool lane_has_ramp_start(const Game* g, int lane, float x0, float x1)
{
	for (int i = 0; i < g->objectCount; i++)
	{
		const TrackObject* o = &g->objects[i];
		if (o->type == OBJ_RAMP && o->lane == lane && o->x + o->len > x0 && o->x < x1)
			return true;
	}
	return false;
}

// ---------------------------------------------------------------- rivals

static void rival_crash(Rival* r)
{
	r->crashTimer = RIVAL_CRASH_FRAMES;
	r->airborne = true;
	r->onRamp = false;
	r->vz = 4.0f;
}

// Another rider (rival or player) in this lane between x0 and x1?
static bool rider_in_lane(const Game* g, const Rival* self, int lane, float x0, float x1)
{
	for (int i = 0; i < RIVAL_COUNT; i++)
	{
		const Rival* o = &g->rivals[i];
		if (o != self && fabsf(o->lane - (float)lane) < 0.7f && o->x > x0 && o->x < x1)
			return true;
	}
	const Player* p = &g->player;
	return fabsf(p->lane - (float)lane) < 0.7f && p->x > x0 && p->x < x1;
}

static void rival_think(Game* g, Rival* r)
{
	int lane = r->targetLane;
	float look = 50.0f + r->speed * 20.0f;
	float x0 = r->x - 20.0f, x1 = r->x + look;

	bool riderAhead = rider_in_lane(g, r, lane, r->x + 1.0f, r->x + 70.0f);
	if (lane_blocked(g, lane, x0, x1) || riderAhead)
	{
		int dir = (rng_next() & 1) ? 1 : -1;
		for (int k = 0; k < 2; k++, dir = -dir)
		{
			int l = lane + dir;
			if (l < 0 || l >= LANE_COUNT)
				continue;
			// Don't swerve into a hazard or into the side of a ramp.
			if (!lane_blocked(g, l, x0, x1) && !lane_has_ramp_start(g, l, r->x - 70.0f, r->x + 40.0f)
				&& !rider_in_lane(g, r, l, r->x - 34.0f, r->x + 40.0f))
			{
				r->targetLane = l;
				return;
			}
		}
		return;
	}

	// Spike moves across to block you when you're close behind him.
	if (r->style == STYLE_BLOCKER)
	{
		const Player* p = &g->player;
		float behind = r->x - p->x;
		int pl = (int)(p->lane + 0.5f);
		if (behind > 10.0f && behind < 140.0f && pl != lane && p->crashTimer == 0)
		{
			int l = lane + (pl > lane ? 1 : -1);
			if (!lane_blocked(g, l, x0, x1) && !lane_has_ramp_start(g, l, r->x - 70.0f, r->x + 40.0f)
				&& !rider_in_lane(g, r, l, r->x - 34.0f, r->x + 40.0f))
				r->targetLane = l;
			return;
		}
	}

	// Ace shows off with a wheelie on a clear stretch.
	if (r->style == STYLE_SHOWOFF && r->wheelieTimer == 0 && rng_range(0, 99) < 6)
		r->wheelieTimer = rng_range(25, 50);

	// Now and then, change lanes just because.
	if (rng_range(0, 99) < r->weaveChance)
	{
		int l = lane + ((rng_next() & 1) ? 1 : -1);
		if (l >= 0 && l < LANE_COUNT && !lane_blocked(g, l, x0, x1)
			&& !lane_has_ramp_start(g, l, r->x - 70.0f, r->x + 40.0f))
			r->targetLane = l;
	}
}

static void rival_collide(Game* g, Rival* r)
{
	if (r->z > 2.0f)
		return;

	for (int i = 0; i < g->objectCount; i++)
	{
		const TrackObject* o = &g->objects[i];
		if (o->type != OBJ_POTHOLE || fabsf(r->lane - (float)o->lane) > 0.5f)
			continue;
		if (r->x + 17.0f < o->x || r->x - 17.0f > o->x + o->len || o->x == r->lastPotholeX)
			continue;
		r->lastPotholeX = o->x;
		if (r->speed > POTHOLE_CRASH_SPEED) rival_crash(r);
		else r->speed *= 0.55f;
		return;
	}
}

static void rival_hit_cars(Game* g, Rival* r)
{
	if (r->z > CAR_H)
		return;
	for (int i = 0; i < g->carCount; i++)
	{
		Car* c = &g->cars[i];
		if (fabsf(r->lane - c->lane) > 0.6f)
			continue;
		if (r->x + 17.0f < c->x || r->x - 17.0f > c->x + CAR_W)
			continue;
		if (r->x < c->x + CAR_W * 0.5f)
		{
			if (r->speed > c->speed + 1.5f || r->airborne) rival_crash(r);
			else { r->x = c->x - 18.0f; r->speed = fminf(r->speed, c->speed); }
		}
		return;
	}
}

static void rival_update(Game* g, Rival* r)
{
	if (r->crashTimer > 0)
	{
		r->crashTimer--;
		r->speed *= 0.9f;
		r->x += r->speed;
		r->pitch += 24.0f;
		r->vz -= RIVAL_GRAVITY;
		r->z += r->vz;
		if (r->z < 0.0f) { r->z = 0.0f; r->vz = 0.0f; }
		if (r->crashTimer == 0)
		{
			r->pitch = 0.0f;
			r->z = r->vz = 0.0f;
			r->airborne = r->onRamp = false;
			r->speed = 0.0f;
			const TrackObject* ramp = ramp_at(g, r->x, r->targetLane);
			if (ramp) r->x = ramp->x + ramp->len + 1.0f;
		}
		return;
	}

	// Speed: chase their top speed, with a little rubber-banding so the race stays close.
	float top = r->topSpeed;
	if (r->finishFrame == 0)
		top += clampf((g->player.x - r->x) / 600.0f, -1.2f, 0.5f);
	else
		top = 3.0f; // cruise after the line
	if (r->speed < top) r->speed += r->accel * (1.0f - r->speed / (top + 0.01f)) + 0.01f;
	else r->speed -= 0.06f;
	r->speed = clampf(r->speed, 0.0f, 12.0f);

	// Steering
	if (!r->airborne && !r->onRamp)
	{
		if (--r->thinkTimer <= 0)
		{
			r->thinkTimer = r->reaction;
			rival_think(g, r);
		}
		float t = (float)r->targetLane;
		if (fabsf(r->lane - t) <= RIVAL_LANE_RATE) r->lane = t;
		else r->lane += (r->lane < t) ? RIVAL_LANE_RATE : -RIVAL_LANE_RATE;
	}

	r->x += r->speed;

	// Ramps and air (rivals always land it)
	const TrackObject* ramp = ramp_at(g, r->x, (int)(r->lane + 0.5f));
	if (!r->airborne)
	{
		if (ramp && (r->onRamp || r->x - ramp->x <= r->speed + 4.0f))
		{
			r->onRamp = true;
			r->z = (r->x - ramp->x) / ramp->len * ramp->height;
			r->pitch = atan2f(ramp->height, ramp->len) * 57.29578f;
		}
		else if (r->onRamp)
		{
			r->onRamp = false;
			r->airborne = true;
			r->vz = r->speed * 0.55f + 1.0f;
		}
		else
		{
			r->z = 0.0f;
			if (r->wheelieTimer > 0)
			{
				r->wheelieTimer--;
				r->pitch = fminf(r->pitch + 2.0f, 22.0f);
				if (r->wheelieTimer == 0) r->pitch = 0.0f;
			}
			else
			{
				r->pitch = fmaxf(0.0f, r->pitch - 3.0f);
			}
		}
	}
	else
	{
		r->vz -= RIVAL_GRAVITY;
		r->z += r->vz;
		r->pitch += (2.0f - r->pitch) * 0.08f; // level out for the landing
		if (r->z <= 0.0f && r->vz < 0.0f)
		{
			r->z = r->vz = r->pitch = 0.0f;
			r->airborne = false;
		}
	}

	rival_collide(g, r);
	if (r->crashTimer == 0)
		rival_hit_cars(g, r);

	if (r->finishFrame == 0 && r->x >= g->trackLength)
		r->finishFrame = g->raceFrames;
}

// Rivals in the same lane keep a scooter's length apart, like the player does.
static void rivals_separate(Game* g)
{
	for (int i = 0; i < RIVAL_COUNT; i++)
		for (int j = 0; j < RIVAL_COUNT; j++)
		{
			Rival* a = &g->rivals[i];
			Rival* b = &g->rivals[j];
			if (i == j || a->crashTimer > 0 || b->crashTimer > 0 || a->z > 10.0f || b->z > 10.0f)
				continue;
			if (fabsf(a->lane - b->lane) > 0.6f)
				continue;
			float dx = b->x - a->x;
			if (dx >= 0.0f && dx < 32.0f) // a is just behind b
			{
				a->x = b->x - 32.0f;
				if (a->speed > b->speed) a->speed = b->speed * 0.97f;
				a->thinkTimer = 0; // look for a way round next frame
			}
		}
}

void rivals_update(Game* g)
{
	for (int i = 0; i < RIVAL_COUNT; i++)
		rival_update(g, &g->rivals[i]);
	rivals_separate(g);
}

// ---------------------------------------------------------------- cars

void cars_update(Game* g)
{
	for (int i = 0; i < g->carCount; i++)
	{
		Car* c = &g->cars[i];
		c->x += c->speed;
		int lane = (int)(c->lane + 0.5f);

		// Even bad drivers steer round ramps.
		if (lane_has_ramp_start(g, c->targetLane, c->x, c->x + CAR_W + 120.0f))
		{
			for (int d = 1; d < LANE_COUNT; d++)
			{
				int l = c->targetLane + ((d & 1) ? (d + 1) / 2 : -(d / 2));
				if (l >= 0 && l < LANE_COUNT && !lane_has_ramp_start(g, l, c->x - 40.0f, c->x + CAR_W + 120.0f))
				{
					c->targetLane = c->pendingLane = l;
					c->signalTimer = 0;
					break;
				}
			}
		}
		else if (c->signalTimer > 0)
		{
			if (--c->signalTimer == 0)
				c->targetLane = c->pendingLane;
		}
		else if (--c->nextSwerve <= 0)
		{
			int l = lane + ((rng_next() & 1) ? 1 : -1);
			if (l < 0) l = 1;
			if (l >= LANE_COUNT) l = LANE_COUNT - 2;
			c->pendingLane = l;
			// One in four doesn't bother to signal.
			c->signalTimer = (rng_range(0, 3) == 0) ? 1 : CAR_SIGNAL_FRAMES;
			c->nextSwerve = rng_range(70, 200);
		}

		float t = (float)c->targetLane;
		if (fabsf(c->lane - t) <= CAR_LANE_RATE) c->lane = t;
		else c->lane += (c->lane < t) ? CAR_LANE_RATE : -CAR_LANE_RATE;
	}
}

// ---------------------------------------------------------------- standings

int player_position(const Game* g)
{
	int pos = 1;
	for (int i = 0; i < RIVAL_COUNT; i++)
	{
		const Rival* r = &g->rivals[i];
		if (g->playerFinishFrame > 0)
		{
			if (r->finishFrame > 0 && r->finishFrame < g->playerFinishFrame)
				pos++;
		}
		else if (r->finishFrame > 0 || r->x > g->player.x)
		{
			pos++;
		}
	}
	return pos;
}

// Called when the player crosses the line. Rivals still riding get an estimated time.
void build_results(Game* g)
{
	g->resultCount = 0;
	Result* res = g->results;
	res[g->resultCount++] = (Result){ "You", g->playerFinishFrame, true };
	for (int i = 0; i < RIVAL_COUNT; i++)
	{
		const Rival* r = &g->rivals[i];
		int frames = r->finishFrame;
		if (frames == 0)
		{
			float remaining = g->trackLength - r->x;
			frames = g->raceFrames + (int)(remaining / fmaxf(r->topSpeed - 0.5f, 4.0f)) + 1;
		}
		res[g->resultCount++] = (Result){ r->name, frames, false };
	}
	// Insertion sort by time; on a tie the player wins.
	for (int i = 1; i < g->resultCount; i++)
	{
		Result v = res[i];
		int j = i - 1;
		while (j >= 0 && (res[j].frames > v.frames || (res[j].frames == v.frames && v.isPlayer)))
		{
			res[j + 1] = res[j];
			j--;
		}
		res[j + 1] = v;
	}
}
