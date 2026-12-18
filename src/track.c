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
			TrackObject ramp = { .type = OBJ_RAMP, .x = x, .lane = 0,
				.len = (float)rng_range(50, 70), .height = (float)rng_range(16, 28) };
			add_object(g, ramp);
			x += ramp.len;
		}
		else
		{
			// One or two potholes, never blocking every lane.
			int lane = rng_range(0, LANE_COUNT - 1);
			TrackObject hole = { .type = OBJ_POTHOLE, .x = x, .lane = lane, .len = 18.0f };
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
}
