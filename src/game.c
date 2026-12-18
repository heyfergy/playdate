#include <math.h>
#include <string.h>
#include "game.h"

#define GEAR_COUNT 4
#define MAX_SPEED 9.5f
#define BASE_ACCEL 0.22f
#define BRAKE_DECEL 0.35f
#define GRAVITY 0.38f
#define COUNTDOWN_FRAMES 90
#define CRASH_FRAMES 45
#define POTHOLE_CRASH_SPEED 6.5f
#define LANE_CHANGE_RATE 0.22f

static const float gearTop[GEAR_COUNT + 1] = { 0.0f, 3.5f, 5.5f, 7.5f, 9.5f };
static const float gearAccel[GEAR_COUNT + 1] = { 0.0f, 0.34f, 0.25f, 0.18f, 0.13f };

static const float PI_F = 3.14159265f;

static float clampf(float v, float lo, float hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

float lane_base_y(float lane)
{
	return LANE0_BASE_Y + lane * LANE_SPACING;
}

static void set_message(Game* g, const char* text, int frames)
{
	strncpy(g->message, text, sizeof(g->message) - 1);
	g->message[sizeof(g->message) - 1] = '\0';
	g->messageTimer = frames;
}

static void reset_player(Player* p, float x, int lane)
{
	memset(p, 0, sizeof(*p));
	p->x = x;
	p->lane = (float)lane;
	p->targetLane = lane;
	p->gear = 1;
}

void game_reset_race(Game* g)
{
	reset_player(&g->player, 0.0f, 2);
	for (int i = 0; i < g->objectCount; i++)
		g->objects[i].hit = false;
	g->state = RACE_COUNTDOWN;
	g->countdownFrames = COUNTDOWN_FRAMES;
	g->raceFrames = 0;
	g->messageTimer = 0;
}

void game_init(Game* g, PlaydateAPI* pd)
{
	memset(g, 0, sizeof(*g));
	g->pd = pd;
	g->crankMode = CRANK_THROTTLE;
	track_generate(g, 1961u); // the year the Vespa GS 160 came out
	game_reset_race(g);
}

static void start_crash(Game* g)
{
	Player* p = &g->player;
	p->crashTimer = CRASH_FRAMES;
	p->airborne = true;
	p->onRamp = false;
	p->vz = 4.0f;
	p->rpm = 0.0f;
	set_message(g, "CRASH!", 40);
}

// Returns the throttle amount 0..1 and updates engine revs for the current crank mode.
static float update_engine(Game* g, const Input* in)
{
	Player* p = &g->player;
	bool aHeld = (in->current & kButtonA) != 0;

	switch (g->crankMode)
	{
		case CRANK_THROTTLE:
		{
			if (in->crankDocked)
			{
				p->throttle = aHeld ? 1.0f : 0.0f;
			}
			else
			{
				// Twist-grip: one full forward turn opens the throttle from 0 to 100%,
				// turning back closes it. It stays where you leave it.
				p->throttle = clampf(p->throttle + in->crankChange / 360.0f, 0.0f, 1.0f);
			}
			// Engine revs follow the throttle with a little lag.
			p->rpm += (p->throttle - p->rpm) * 0.15f;
			return p->throttle;
		}

		case CRANK_GEARS:
		{
			if (in->crankDocked)
			{
				// Automatic gearbox when the crank is put away.
				if (p->rpm > 0.95f && p->gear < GEAR_COUNT) p->gear++;
				else if (p->rpm < 0.35f && p->gear > 1) p->gear--;
			}
			else
			{
				p->shiftAccum += in->crankChange;
				if (p->shiftAccum > 120.0f)
				{
					p->shiftAccum = 0.0f;
					if (p->gear < GEAR_COUNT) p->gear++;
				}
				else if (p->shiftAccum < -120.0f)
				{
					p->shiftAccum = 0.0f;
					if (p->gear > 1) p->gear--;
				}
				p->shiftAccum *= 0.97f; // small turns drift back to zero
			}
			p->rpm = p->speed / gearTop[p->gear];
			return aHeld ? 1.0f : 0.0f;
		}

		case CRANK_LEAN:
		default:
			p->rpm += aHeld ? 0.08f : -0.06f;
			p->rpm = clampf(p->rpm, 0.0f, 1.0f);
			return aHeld ? 1.0f : 0.0f;
	}
}

static void update_speed(Game* g, const Input* in, float throttle)
{
	Player* p = &g->player;

	if (g->crankMode == CRANK_GEARS)
	{
		float top = gearTop[p->gear];
		float r = p->speed / top;
		if (throttle > 0.0f && r < 1.0f)
		{
			// Torque is weak at low revs (bogging in a tall gear) and peaks mid-range.
			float torque = 0.3f + 0.7f * sinf(PI_F * 0.5f * clampf(r * 1.4f, 0.0f, 1.0f));
			p->speed += gearAccel[p->gear] * torque;
		}
		if (r > 1.0f)
			p->speed -= 0.12f; // engine braking after a downshift

		if (throttle > 0.0f && r > 0.95f) p->redlineFrames++;
		else p->redlineFrames = 0;
	}
	else
	{
		p->speed += BASE_ACCEL * throttle * (1.0f - p->speed / MAX_SPEED);
	}

	// Rolling resistance and drag
	p->speed -= 0.015f + p->speed * 0.004f;

	if (in->current & kButtonB)
		p->speed -= BRAKE_DECEL;

	p->speed = clampf(p->speed, 0.0f, MAX_SPEED);
}

static void update_lane(Game* g, const Input* in)
{
	Player* p = &g->player;

	if (!p->airborne && !p->onRamp)
	{
		if ((in->pushed & kButtonUp) && p->targetLane > 0) p->targetLane--;
		if ((in->pushed & kButtonDown) && p->targetLane < LANE_COUNT - 1) p->targetLane++;
	}

	float target = (float)p->targetLane;
	if (fabsf(p->lane - target) <= LANE_CHANGE_RATE) p->lane = target;
	else p->lane += (p->lane < target) ? LANE_CHANGE_RATE : -LANE_CHANGE_RATE;
}

static const TrackObject* ramp_at(const Game* g, float x)
{
	for (int i = 0; i < g->objectCount; i++)
	{
		const TrackObject* o = &g->objects[i];
		if (o->type == OBJ_RAMP && x >= o->x && x < o->x + o->len)
			return o;
	}
	return NULL;
}

static void land(Game* g)
{
	Player* p = &g->player;
	p->z = 0.0f;
	p->vz = 0.0f;
	p->airborne = false;

	if (p->pitch > 30.0f || p->pitch < -15.0f)
	{
		start_crash(g);
		return;
	}
	if (fabsf(p->pitch) <= 8.0f)
	{
		p->speed = clampf(p->speed + 0.8f, 0.0f, MAX_SPEED);
		set_message(g, "Clean landing!", 30);
	}
	p->pitch = 0.0f;
}

static void update_air(Game* g, const Input* in)
{
	Player* p = &g->player;
	const TrackObject* ramp = ramp_at(g, p->x);

	if (!p->airborne)
	{
		if (ramp)
		{
			p->onRamp = true;
			p->z = (p->x - ramp->x) / ramp->len * ramp->height;
			p->pitch = atan2f(ramp->height, ramp->len) * 180.0f / PI_F;
		}
		else if (p->onRamp)
		{
			// Left the lip of the ramp: launch with the speed we carried up it.
			p->onRamp = false;
			p->airborne = true;
			p->vz = p->speed * 0.55f + 1.0f;
		}
		else
		{
			p->z = 0.0f;
			p->pitch *= 0.7f;
		}
		return;
	}

	// In the air
	p->vz -= GRAVITY;
	p->z += p->vz;

	if (g->crankMode == CRANK_LEAN && !in->crankDocked)
	{
		p->pitch += in->crankChange * 0.5f;
	}
	else
	{
		if (in->current & kButtonLeft) p->pitch += 3.5f;
		if (in->current & kButtonRight) p->pitch -= 3.5f;
	}
	p->pitch -= 0.6f; // the nose slowly drops on its own
	p->pitch = clampf(p->pitch, -80.0f, 80.0f);

	if (p->z <= 0.0f && p->vz < 0.0f)
		land(g);
}

static void check_potholes(Game* g)
{
	Player* p = &g->player;
	if (p->airborne)
		return;

	for (int i = 0; i < g->objectCount; i++)
	{
		TrackObject* o = &g->objects[i];
		if (o->type != OBJ_POTHOLE || o->hit)
			continue;
		if (fabsf(p->lane - (float)o->lane) > 0.5f)
			continue;
		// Scooter wheelbase is roughly x-17..x+17
		if (p->x + 17.0f < o->x || p->x - 17.0f > o->x + o->len)
			continue;

		o->hit = true;
		if (p->speed > POTHOLE_CRASH_SPEED)
		{
			start_crash(g);
		}
		else
		{
			p->speed *= 0.55f;
			p->wobbleTimer = 20;
			set_message(g, "Pothole!", 25);
		}
		return;
	}
}

static void update_crash(Game* g)
{
	Player* p = &g->player;
	p->crashTimer--;
	p->speed *= 0.9f;
	p->x += p->speed;
	p->pitch += 24.0f;
	p->vz -= GRAVITY;
	p->z += p->vz;
	if (p->z < 0.0f) { p->z = 0.0f; p->vz = 0.0f; }

	if (p->crashTimer <= 0)
	{
		int lane = p->targetLane;
		float x = p->x;
		reset_player(p, x, lane);
		// Don't respawn in the middle of a ramp.
		const TrackObject* ramp = ramp_at(g, x);
		if (ramp) p->x = ramp->x + ramp->len + 1.0f;
	}
}

void game_update(Game* g, const Input* in)
{
	Player* p = &g->player;
	g->crankDocked = in->crankDocked;

	if (g->messageTimer > 0)
		g->messageTimer--;

	if (g->state == RACE_FINISHED)
	{
		p->speed *= 0.95f;
		p->x += p->speed;
		if (in->pushed & kButtonA)
			game_reset_race(g);
		return;
	}

	if (g->state == RACE_COUNTDOWN)
	{
		// Let the player rev the engine on the line.
		update_engine(g, in);
		if (g->crankMode == CRANK_GEARS) p->rpm = 0.0f;
		update_lane(g, in);
		if (--g->countdownFrames <= 0)
		{
			g->state = RACE_RUNNING;
			set_message(g, "GO!", 20);
		}
		return;
	}

	g->raceFrames++;

	if (p->crashTimer > 0)
	{
		update_crash(g);
	}
	else
	{
		float throttle = update_engine(g, in);
		update_speed(g, in, throttle);
		update_lane(g, in);
		p->x += p->speed;
		update_air(g, in);
		if (p->crashTimer == 0)
			check_potholes(g);
		if (p->wobbleTimer > 0)
			p->wobbleTimer--;
	}

	if (p->x >= g->trackLength)
	{
		g->state = RACE_FINISHED;
		if (g->bestFrames == 0 || g->raceFrames < g->bestFrames)
			g->bestFrames = g->raceFrames;
	}
}
