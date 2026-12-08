# Cue Sports

A 3D billiards game made with Unreal Engine 5.8: **8-ball pool, snooker and Russian pyramid**
(свободная пирамида), against the computer, a friend on the same machine, or in a knockout tournament.

![A pool table after the break](docs/pool.jpg)

| ![Menu](docs/menu.jpg) | ![Snooker](docs/snooker.jpg) |
|---|---|
| ![Russian pyramid](docs/pyramid.jpg) | ![Tournament draw](docs/tour.jpg) |

## Features

- Ball physics written for the game: sliding and rolling friction, follow, draw and side spin,
  throw, cushion rebounds and pocket jaws.
- Three tables at real size, each with its own balls, pockets and markings.
- A computer opponent for all three games.
- An eight-player tournament with a draw and opponents of different strength.
- A television-style scoreboard, and a retake key for practising a shot.

## Requirements

- Linux with a Vulkan (SM6) graphics card. Developed on Ubuntu 26.04 with an RTX 4060 laptop GPU,
  where it runs at about 50 fps. Windows and macOS have not been tried.
- [Unreal Engine 5.8](https://www.unrealengine.com/linux) for Linux.

## Build and play

```sh
git clone https://github.com/igorbannicov/pool.git
cd pool
export UE_ROOT=$HOME/UnrealEngine/5.8.4     # where you unpacked the engine
"$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" PoolEditor Linux Development -project="$PWD/Pool.uproject"
./play.sh
```

The first start is slow while the engine compiles shaders.
The game runs through the editor binary; there is no packaged build.

## Controls

| Input | Action |
|---|---|
| Mouse | Aim (hold Shift for fine movement); look around while the balls run |
| Hold Ctrl | Build up power (Ctrl + wheel adjusts by 1%) |
| Left click / Space | Shoot |
| Right click | Reset power |
| W A S D / arrows | Spin: where the tip hits the cue ball |
| X | Centre the tip |
| B | Move the cue ball when you have ball in hand |
| Q / E | Choose the ball to strike (pyramid) |
| Tab | Top view |
| Mouse wheel | Zoom |
| Backspace | Retake your last shot (not in tournaments) |
| Esc | Menu |

## Rules

The rules are a simplified version of the official ones:

- **Snooker:** no "foul and a miss" and no free ball; the first colour hit counts as nominated.
- **Pyramid:** free pyramid, first to eight balls. After a foul the opponent is given the ball
  nearest a pocket.

## Layout

| Path | Contents |
|---|---|
| `Source/Pool/PoolPhysics`, `PoolRules`, `PoolBot`, `PoolTournament` | Plain C++, no engine dependency |
| `Source/Pool/PoolGame` | Everything Unreal: scene, input, camera, scoreboard, menu |
| `Tests/` | Tests for the plain C++ part |
| `Scripts/` | Generate and import the assets |

## Tests

They need only a C++17 compiler:

```sh
for t in physics rules bot; do
  g++ -std=c++17 -O2 -ISource/Pool Tests/${t}_test.cpp Source/Pool/Pool{Physics,Rules,Bot}.cpp -o /tmp/$t && /tmp/$t
done
g++ -std=c++17 -O2 -ISource/Pool Tests/tournament_test.cpp -o /tmp/tournament && /tmp/tournament
```

## Regenerating assets

Not needed to play: the imported assets are in `Content/`. The table and room are modelled by
Blender scripts, so after changing them:

```sh
for t in Pool Snooker Pyramid; do blender -b -P Scripts/make_table.py -- $t; done
blender -b -P Scripts/make_room.py
python3 Scripts/make_numbers.py             # ball numbers, needs Pillow
for s in make_materials make_sounds import_table; do
  "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd" "$PWD/Pool.uproject" -run=pythonscript -script="$PWD/Scripts/$s.py"
done
```

## Licence and credits

The code, scripts and models are under the [MIT licence](LICENSE).

Textures are from [ambientCG](https://ambientcg.com) and sounds from [Freesound](https://freesound.org),
all CC0; see [Textures/CREDITS.md](Textures/CREDITS.md) and [Sounds/CREDITS.md](Sounds/CREDITS.md).

Unreal Engine is not included and is subject to Epic's own licence. The tournament players are fictional.
