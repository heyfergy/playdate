#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include "pd_api.h"

#define SCREEN_W 400
#define SCREEN_H 240

// Road layout (screen space). Lane 0 is the far lane, lane 3 the near lane.
#define LANE_COUNT 4
#define ROAD_TOP 133
#define ROAD_BOTTOM 221
#define LANE_SPACING 22
#define LANE0_BASE_Y 144 // y where the wheels touch the road in lane 0

#define PLAYER_SCREEN_X 90
#define MAX_TRACK_OBJECTS 64

// Sprite sizes the physics relies on (see tools/make_sprites.py)
#define RAMP_W 64.0f
#define RAMP_H 24.0f
#define POTHOLE_W 22.0f

typedef enum {
	CRANK_THROTTLE = 0, // crank is a twist-grip: one turn = 0..100% throttle
	CRANK_GEARS,        // A is throttle, crank forward/back shifts up/down
	CRANK_LEAN,         // A is throttle, crank pitches the scooter in the air
	CRANK_MODE_COUNT
} CrankMode;

typedef enum {
	OBJ_POTHOLE,
	OBJ_RAMP
} ObjectType;

typedef struct {
	ObjectType type;
	float x;      // world position of the object's leading edge
	int lane;     // potholes only; ramps span every lane
	float len;    // ramp length / pothole width
	float height; // ramp height
	bool hit;     // pothole already hit this run
} TrackObject;

typedef enum {
	RACE_COUNTDOWN,
	RACE_RUNNING,
	RACE_FINISHED
} RaceState;

typedef struct {
	float x;          // distance along the track
	float lane;       // smooth lane position (0..LANE_COUNT-1)
	int targetLane;
	float speed;      // pixels per frame
	float z, vz;      // height above the road and vertical speed
	float pitch;      // degrees, positive = nose up
	bool airborne;
	bool onRamp;
	int crashTimer;   // frames left in a crash
	int wobbleTimer;  // frames left wobbling after a pothole
	float throttle;   // 0..1 throttle position (crank throttle mode)
	float rpm;        // 0..1 engine revs
	int gear;         // 1..GEAR_COUNT (gears mode)
	float shiftAccum; // crank degrees accumulated toward a shift
	int redlineFrames;
} Player;

typedef struct {
	PlaydateAPI* pd;
	Player player;
	TrackObject objects[MAX_TRACK_OBJECTS];
	int objectCount;
	float trackLength;
	RaceState state;
	int countdownFrames;
	int raceFrames;
	int bestFrames; // 0 = no best yet
	CrankMode crankMode;
	bool crankDocked;
	char message[48];
	int messageTimer;
} Game;

typedef struct {
	PDButtons current;
	PDButtons pushed;
	float crankChange;
	float crankAngle;
	bool crankDocked;
} Input;

void game_init(Game* g, PlaydateAPI* pd);
void game_reset_race(Game* g);
void game_update(Game* g, const Input* in);

void track_generate(Game* g, unsigned int seed);

void render_init(Game* g);
void render_game(Game* g);

float lane_base_y(float lane);

#endif
