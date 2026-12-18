#include "game.h"

// Small deterministic RNG so the track is the same every run (and testable).
static unsigned int rngState;

static unsigned int rng_next(void)
{
	rngState = rngState * 1103515245u + 12345u;
	return (rngState >> 16) & 0x7FFF;
}

static int rng_range(int lo, int hi) // inclusive
{
	return lo + (int)(rng_next() % (unsigned int)(hi - lo + 1));
}

static void add_object(Game* g, TrackObject obj)
{
	if (g->objectCount >= MAX_TRACK_OBJECTS)
		return;
	obj.hit = false;
	g->objects[g->objectCount++] = obj;
}

void track_generate(Game* g, unsigned int seed)
{
	rngState = seed;
	g->objectCount = 0;
	g->trackLength = 9000.0f;

	float x = 700.0f;
	while (x < g->trackLength - 500.0f)
	{
		int roll = rng_range(0, 99);
		if (roll < 30)
		{
			// Ramps cover two or three neighbouring lanes, so there's always a way round.
			int width = rng_range(2, 3);
			int first = rng_range(0, LANE_COUNT - width);
			for (int l = first; l < first + width; l++)
			{
				TrackObject ramp = { .type = OBJ_RAMP, .x = x, .lane = l,
					.len = RAMP_W, .height = RAMP_H }; // matches images/ramp.png
				add_object(g, ramp);
			}
			x += RAMP_W;
		}
		else
		{
			// One or two potholes, never blocking every lane.
			int lane = rng_range(0, LANE_COUNT - 1);
			TrackObject hole = { .type = OBJ_POTHOLE, .x = x, .lane = lane, .len = POTHOLE_W };
			add_object(g, hole);
			if (roll > 75)
			{
				int other = (lane + rng_range(1, LANE_COUNT - 1)) % LANE_COUNT;
				hole.lane = other;
				hole.x += (float)rng_range(0, 40);
				add_object(g, hole);
			}
		}
		x += (float)rng_range(280, 520);
	}

	// Boost pickups, every 900-1400px in a random lane, kept clear of ramps.
	for (float bx = 1100.0f; bx < g->trackLength - 600.0f; bx += (float)rng_range(900, 1400))
	{
		bool clear = true;
		for (int i = 0; i < g->objectCount; i++)
		{
			const TrackObject* o = &g->objects[i];
			if (o->type == OBJ_RAMP && bx + BOOST_W > o->x - 40.0f && bx < o->x + o->len + 120.0f)
				clear = false;
		}
		if (!clear)
			bx += 200.0f; // past the ramp and its landing
		TrackObject boost = { .type = OBJ_BOOST, .x = bx, .lane = rng_range(0, LANE_COUNT - 1), .len = BOOST_W };
		add_object(g, boost);
	}

	// Bad drivers, spread along the track in random lanes.
	g->carCount = 0;
	for (float cx = 1500.0f; cx < g->trackLength - 900.0f && g->carCount < MAX_CARS; cx += (float)rng_range(1300, 1900))
	{
		Car car = { 0 };
		car.x = cx;
		car.lane = (float)rng_range(0, LANE_COUNT - 1);
		car.targetLane = car.pendingLane = (int)car.lane;
		car.speed = 3.0f + (float)rng_range(0, 16) * 0.1f;
		car.nextSwerve = rng_range(40, 160);
		g->carStart[g->carCount++] = car;
	}
}

const TrackObject* ramp_at(const Game* g, float x, int lane)
{
	for (int i = 0; i < g->objectCount; i++)
	{
		const TrackObject* o = &g->objects[i];
		if (o->type == OBJ_RAMP && o->lane == lane && x >= o->x && x < o->x + o->len)
			return o;
	}
	return NULL;
}
