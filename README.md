# Cue Sports

A 3D billiards game in Unreal Engine 5.8 (C++, Linux): 8-ball pool, snooker and Russian free pyramid,
against the computer, a second player, or in an eight-player knockout tournament.
Ball physics, rules and the computer opponent are plain C++ with no engine dependency.

## Build and play

With Unreal Engine 5.8 in `~/UnrealEngine/5.8.4` (otherwise adjust the paths, also in `play.sh`):

```sh
~/UnrealEngine/5.8.4/Engine/Build/BatchFiles/Linux/Build.sh PoolEditor Linux Development -project="$PWD/Pool.uproject"
./play.sh
```

The controls are listed on screen.

## Tests

```sh
for t in physics rules bot; do
  g++ -std=c++17 -O2 -ISource/Pool Tests/${t}_test.cpp Source/Pool/Pool{Physics,Rules,Bot}.cpp -o /tmp/$t && /tmp/$t
done
g++ -std=c++17 -O2 -ISource/Pool Tests/tournament_test.cpp -o /tmp/tournament && /tmp/tournament
```

## Assets

Table and room models are generated with Blender and imported by the scripts in `Scripts/`.
Textures and sounds are CC0; sources are in `Textures/CREDITS.md` and `Sounds/CREDITS.md`.
