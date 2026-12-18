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
#define TUCK_TOP_SPEED 10.2f   // tucked in, the scooter cuts through the air a bit better
#define BOOST_SPEED 13.0f
#define BOOST_ACCEL 0.45f
#define BOOST_FRAMES 60        // 2 seconds at 30 fps
#define WHEELIE_MIN_SPEED 1.5f
#define WHEELIE_HOP_PITCH 10.0f  // front wheel high enough to hop a pothole
#define WHEELIE_LOOP_PITCH 45.0f // past this you go over backwards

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
	// The twist-grip throttle follows the physical crank, so it survives a reset.
	float throttle = p->throttle;
	memset(p, 0, sizeof(*p));
	p->throttle = throttle;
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
	g->boosts = 0;
	g->playerFinishFrame = 0;
	g->resultCount = 0;
	rivals_reset(g);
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
				// A is tuck/boost in this mode, so Right is the throttle.
				p->throttle = (in->current & kButtonRight) ? 1.0f : 0.0f;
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
		float top = p->tucked ? TUCK_TOP_SPEED : MAX_SPEED;
		if (p->speed < top)
			p->speed += BASE_ACCEL * throttle * (1.0f - p->speed / top);
	}

	if (p->boostTimer > 0)
	{
		p->boostTimer--;
		if (p->speed < BOOST_SPEED)
			p->speed += BOOST_ACCEL;
	}

	// Rolling resistance and drag (less when tucked in)
	p->speed -= 0.015f + p->speed * (p->tucked ? 0.0028f : 0.004f);

	if (in->current & kButtonB)
		p->speed -= BRAKE_DECEL;

	// Above normal top speed (after a boost) the scooter eases back down.
	float limit = p->tucked ? TUCK_TOP_SPEED : MAX_SPEED;
	if (p->boostTimer == 0 && p->speed > limit)
		p->speed = fmaxf(limit, p->speed - 0.08f);

	p->speed = clampf(p->speed, 0.0f, BOOST_SPEED);
}

// A tucks the rider down (Right in the Gears and Lean modes, where A is the throttle).
static PDButtons tuck_button(const Game* g)
{
	return (g->crankMode == CRANK_THROTTLE) ? kButtonA : kButtonRight;
}

static void update_tuck_and_boost(Game* g, const Input* in)
{
	Player* p = &g->player;
	PDButtons btn = tuck_button(g);

	if ((in->pushed & btn) && g->boosts > 0 && p->boostTimer == 0)
	{
		g->boosts--;
		p->boostTimer = BOOST_FRAMES;
		set_message(g, "BOOST!", 30);
	}
	p->tucked = (in->current & btn) != 0 || p->boostTimer > 0;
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

// Hold Left on the ground to lift the front wheel; let go and it drops.
// The nose rises faster the higher it gets, so you have to feather it.
static void update_wheelie(Game* g, const Input* in)
{
	Player* p = &g->player;
	bool lifting = (in->current & kButtonLeft) && !p->tucked && p->speed > WHEELIE_MIN_SPEED;

	if (p->pitch < 0.0f)
		p->pitch *= 0.7f; // settling after a nose-down landing
	else if (lifting)
		p->pitch += (p->pitch > 30.0f) ? 2.2f : 1.6f;
	else
		p->pitch = fmaxf(0.0f, p->pitch - 2.5f);

	if (p->pitch > WHEELIE_LOOP_PITCH)
	{
		start_crash(g);
		set_message(g, "Looped out!", 40);
	}
}

static void update_air(Game* g, const Input* in)
{
	Player* p = &g->player;
	const TrackObject* ramp = ramp_at(g, p->x, (int)(p->lane + 0.5f));

	if (!p->airborne)
	{
		if (ramp && !p->onRamp && p->x - ramp->x > p->speed + 4.0f)
		{
			// Swerved into the side of a ramp instead of riding up it.
			start_crash(g);
			set_message(g, "Hit the ramp!", 40);
		}
		else if (ramp)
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
			update_wheelie(g, in);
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
		if (p->pitch >= WHEELIE_HOP_PITCH)
		{
			// Front wheel up: only the back wheel drops in.
			p->speed *= 0.85f;
			p->wobbleTimer = 10;
			set_message(g, "Hopped it!", 25);
		}
		else if (p->speed > POTHOLE_CRASH_SPEED)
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

static void check_pickups(Game* g)
{
	Player* p = &g->player;
	if (p->z > 20.0f)
		return; // too high to grab it

	for (int i = 0; i < g->objectCount; i++)
	{
		TrackObject* o = &g->objects[i];
		if (o->type != OBJ_BOOST || o->hit)
			continue;
		if (fabsf(p->lane - (float)o->lane) > 0.5f)
			continue;
		if (p->x + 17.0f < o->x || p->x - 17.0f > o->x + o->len)
			continue;

		o->hit = true;
		if (g->boosts < MAX_BOOSTS)
		{
			g->boosts++;
			set_message(g, "Boost +1", 25);
		}
	}
}

static void check_cars(Game* g)
{
	Player* p = &g->player;
	if (p->z > CAR_H)
		return; // jumped clean over

	for (int i = 0; i < g->carCount; i++)
	{
		Car* c = &g->cars[i];
		if (fabsf(p->lane - c->lane) > 0.6f)
			continue;
		if (p->x + 17.0f < c->x || p->x - 17.0f > c->x + CAR_W)
			continue;

		if (p->x < c->x + CAR_W * 0.5f)
		{
			// Ran into the back of it.
			if (p->speed > c->speed + 1.5f || p->airborne)
			{
				start_crash(g);
				set_message(g, "Bad driver!", 40);
			}
			else
			{
				p->x = c->x - 18.0f;
				p->speed = fminf(p->speed, c->speed);
			}
		}
		else
		{
			// It drove into us from behind (we were slow or stopped): it brakes.
			c->x = p->x - 18.0f - CAR_W;
			c->speed = fminf(c->speed, p->speed);
		}
		return;
	}
}

// Riders in the same lane can't pass through each other: the one behind gets held up.
static void check_rider_bumps(Game* g)
{
	Player* p = &g->player;
	if (p->crashTimer > 0 || p->z > 10.0f)
		return;

	for (int i = 0; i < RIVAL_COUNT; i++)
	{
		Rival* r = &g->rivals[i];
		if (r->crashTimer > 0 || r->z > 10.0f || fabsf(p->lane - r->lane) > 0.6f)
			continue;
		float dx = r->x - p->x;
		if (fabsf(dx) >= 32.0f)
			continue;
		if (dx > 0.0f)
		{
			p->x = r->x - 32.0f;
			if (p->speed > r->speed) { p->speed = r->speed * 0.95f; p->wobbleTimer = 8; }
		}
		else
		{
			r->x = p->x - 32.0f;
			if (r->speed > p->speed) r->speed = p->speed * 0.95f;
		}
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
		const TrackObject* ramp = ramp_at(g, x, lane);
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
		g->raceFrames++;
		p->speed *= 0.95f;
		p->x += p->speed;
		rivals_update(g);
		cars_update(g);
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
	cars_update(g);
	rivals_update(g);

	if (p->crashTimer > 0)
	{
		update_crash(g);
	}
	else
	{
		update_tuck_and_boost(g, in);
		float throttle = update_engine(g, in);
		update_speed(g, in, throttle);
		update_lane(g, in);
		p->x += p->speed;
		update_air(g, in);
		if (p->crashTimer == 0)
			check_potholes(g);
		if (p->crashTimer == 0)
			check_pickups(g);
		if (p->crashTimer == 0)
			check_cars(g);
		check_rider_bumps(g);
		if (p->wobbleTimer > 0)
			p->wobbleTimer--;
	}

	if (p->x >= g->trackLength)
	{
		g->state = RACE_FINISHED;
		g->playerFinishFrame = g->raceFrames;
		if (g->bestFrames == 0 || g->raceFrames < g->bestFrames)
			g->bestFrames = g->raceFrames;
		build_results(g);
	}
}
