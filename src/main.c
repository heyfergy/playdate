#include "pd_api.h"
#include "game.h"

static Game game;
static PDMenuItem* crankMenuItem = NULL;

static const char* crankModeNames[CRANK_MODE_COUNT] = { "Throttle", "Gears", "Lean" };

static void crankMenuChanged(void* userdata)
{
	Game* g = (Game*)userdata;
	// The system can call this when the menu closes even if nothing changed.
	CrankMode mode = (CrankMode)g->pd->system->getMenuItemValue(crankMenuItem);
	if (mode == g->crankMode)
		return;
	g->crankMode = mode;
	game_reset_race(g);
}

static void restartMenuSelected(void* userdata)
{
	game_reset_race((Game*)userdata);
}

static int update(void* userdata)
{
	Game* g = (Game*)userdata;
	PlaydateAPI* pd = g->pd;

	Input in;
	PDButtons released;
	pd->system->getButtonState(&in.current, &in.pushed, &released);
	in.crankDocked = pd->system->isCrankDocked() != 0;
	in.crankChange = in.crankDocked ? 0.0f : pd->system->getCrankChange();
	in.crankAngle = pd->system->getCrankAngle();

	game_update(g, &in);
	render_game(g);

	return 1;
}

#ifdef _WINDLL
__declspec(dllexport)
#endif
int eventHandler(PlaydateAPI* pd, PDSystemEvent event, uint32_t arg)
{
	(void)arg;

	if (event == kEventInit)
	{
		pd->display->setRefreshRate(30);
		pd->system->setCrankSoundsDisabled(1);

		game_init(&game, pd);
		render_init(&game);

		crankMenuItem = pd->system->addOptionsMenuItem("crank", crankModeNames, CRANK_MODE_COUNT, crankMenuChanged, &game);
		pd->system->setMenuItemValue(crankMenuItem, game.crankMode);
		pd->system->addMenuItem("restart race", restartMenuSelected, &game);

		pd->system->setUpdateCallback(update, &game);
	}

	return 0;
}
