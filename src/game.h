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
#define MAX_BOOSTS 3
#define BOOST_W 16.0f

// Sprite sizes the physics relies on (see tools/make_sprites.py)
#define RAMP_W 64.0f
#define RAMP_H 24.0f
#define POTHOLE_W 22.0f
#define CAR_W 58.0f
#define CAR_H 30.0f // roof height; jump higher than this to clear a car

#define RIVAL_COUNT 3
#define RACER_COUNT (RIVAL_COUNT + 1)
#define MAX_CARS 16

typedef enum {
	CRANK_THROTTLE = 0, // crank is a twist-grip: one turn = 0..100% throttle
	CRANK_GEARS,        // A is throttle, crank forward/back shifts up/down
	CRANK_LEAN,         // A is throttle, crank pitches the scooter in the air
	CRANK_MODE_COUNT
} CrankMode;

typedef enum {
	OBJ_POTHOLE,
	OBJ_RAMP,
	OBJ_BOOST     // pickup: adds one boost to the player's stock
} ObjectType;

typedef struct {
	ObjectType type;
	float x;      // world position of the object's leading edge
	int lane;     // lane the object sits in
	float len;    // ramp length / pothole width
	float height; // ramp height
	bool hit;     // pothole already hit / boost already collected this run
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
	bool tucked;      // rider crouched low: less drag, a little more top speed
	int boostTimer;   // frames of boost left
	float throttle;   // 0..1 throttle position (crank throttle mode)
	float rpm;        // 0..1 engine revs
	int gear;         // 1..GEAR_COUNT (gears mode)
	float shiftAccum; // crank degrees accumulated toward a shift
	int redlineFrames;
} Player;

typedef enum {
	STYLE_SHOWOFF, // fast but reckless: weaves about, pulls wheelies, reacts late
	STYLE_STEADY,  // picks a lane and holds it, sees trouble coming early
	STYLE_BLOCKER  // slower, but moves across to block you when you're close behind
} RiderStyle;

// Another racer, driven by simple AI.
typedef struct {
	RiderStyle style;
	int weaveChance;   // % chance per look-ahead of changing lane for no reason
	int wheelieTimer;  // show-off wheelie in progress
	const char* name;
	int sprite;        // first frame in images/rivals (0 Lambretta, 2 fifties Vespa)
	float x;
	float lane;
	int targetLane;
	float speed;
	float topSpeed;
	float accel;
	int reaction;      // frames between looking ahead; slower riders react later
	int thinkTimer;
	float z, vz, pitch;
	bool airborne, onRamp;
	int crashTimer;
	float lastPotholeX; // so one pothole is only hit once
	int finishFrame;   // 0 until they cross the line
} Rival;

// A bad driver: slow car that wanders between lanes, signalling (sometimes) first.
typedef struct {
	float x;
	float lane;
	int targetLane;
	int pendingLane;
	float speed;
	int signalTimer;   // >0: indicator flashing before the swerve
	int nextSwerve;    // frames until the next lane change
} Car;

typedef struct {
	const char* name;
	int frames;        // finishing time
	bool isPlayer;
} Result;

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
	int boosts;     // boosts in stock (0..MAX_BOOSTS)
	Rival rivals[RIVAL_COUNT];
	Car cars[MAX_CARS];
	Car carStart[MAX_CARS]; // cars as generated, restored on restart
	int carCount;
	int playerFinishFrame;
	Result results[RACER_COUNT];
	int resultCount;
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
const TrackObject* ramp_at(const Game* g, float x, int lane);

void rivals_reset(Game* g);
void rivals_update(Game* g);
void cars_update(Game* g);
int player_position(const Game* g);
void build_results(Game* g);

void render_init(Game* g);
void render_game(Game* g);

float lane_base_y(float lane);

#endif
