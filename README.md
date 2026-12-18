# Scooter Rally (working title)

A side-scrolling 1-bit racing game for Playdate, written in C. Ride vintage
scooters through city streets and country roads, dodging potholes, bad drivers
and other riders, hitting ramps, and upgrading your machine.

## Status: step 2, the full race

- Race three rivals to the finish: Ace and Spike on Lambretta-style scooters, Dot on
  a 1950s Vespa. They dodge hazards, take ramps, crash sometimes, and get held up if
  you block their lane. Your position shows bottom-left; rivals are hollow dots on
  the progress bar. A results table appears at the finish
- Bad drivers: slow little hatchbacks that wander between lanes. Most flash an arrow
  before they swerve, some don't. Hit one from behind at speed and you crash, unless
  you jump clean over it off a ramp
- Ramps cover two or three lanes, so there's always a way round. Swerve into the side
  of one and you crash
- Scooter on a 4-lane scrolling city street with a finish line and timer
- Throttle, brake, lane changes, ramps with air control, potholes, crashes
- Three crank experiments, switchable from the Playdate menu (Menu button > crank):
  - **Throttle** (favourite so far): the crank is a twist-grip. One full forward turn takes the throttle from 0 to 100%, turning back closes it, and it stays where you leave it
  - **Gears**: hold A for throttle, crank forward to shift up, back to shift down
  - **Lean**: hold A for throttle, use the crank to pitch the scooter in the air
- With the crank docked, every mode falls back to button controls

## Controls

| Input | Action |
| --- | --- |
| Up / Down | Change lane |
| Left (on the road) | Wheelie: hold to lift the front wheel, feather it. Past ~45 degrees you loop out |
| A | Tuck down low (less drag); press with a boost in stock to fire it. In Gears and Lean modes A is the throttle and Right tucks/boosts |
| Right (crank docked, Throttle mode) | Full throttle |
| B | Brake |
| Left / Right (in the air) | Tilt nose up / down (Throttle and Gears modes) |
| Crank | Depends on the crank mode |

Land roughly level for a speed boost. Land too nose-up or nose-down and you crash.
Hit a pothole too fast and you crash, unless you are in a wheelie: then only the back
wheel drops in and you just lose a little speed.

Boost pickups (lightning-bolt badges) float above the lanes. You can hold up to 3;
each one gives about 2 seconds above normal top speed.

## Sprites

- `tools/scooter_art.py` draws the player's Vespa and café racer rider (upright and
  tucked) and the boost pickup. It needs only Python 3:
  `python3 tools/scooter_art.py --preview` (preview in `build/scooter-preview.png`).
- `tools/rival_art.py` draws the rival scooters and riders (also pure Python).
- `tools/make_sprites.py` draws everything else (the little Italian cars, scenery, road) and needs Pillow.

## Building

Requires the [Playdate SDK](https://play.date/dev/) with `PLAYDATE_SDK_PATH`
set, or the SDK's default `~/.Playdate/config`.

Simulator only (needs just Xcode command line tools):

```sh
make simulator
open ScooterRally.pdx
```

Device and simulator (also needs the ARM GNU toolchain, `arm-none-eabi-gcc`):

```sh
make
```

## Layout

- `src/main.c` - SDK entry point, menu items, frame loop
- `src/game.c` - race state, scooter physics, crank modes, collisions
- `src/track.c` - deterministic track generation (ramps and potholes)
- `src/render.c` - all drawing: city, road, objects, scooter, HUD
- `Source/pdxinfo` - game metadata
