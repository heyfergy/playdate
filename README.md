# Scooter Rally (working title)

A side-scrolling 1-bit racing game for Playdate, written in C. Ride vintage
scooters through city streets and country roads, dodging potholes, bad drivers
and other riders, hitting ramps, and upgrading your machine.

## Status: step 1 prototype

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
| A | Throttle (Gears and Lean modes) |
| B | Brake |
| Left / Right (in the air) | Tilt nose up / down (Throttle and Gears modes) |
| Crank | Depends on the crank mode |

Land roughly level for a speed boost. Land too nose-up or nose-down and you crash.
Hit a pothole too fast and you crash too.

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
