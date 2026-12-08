#!/bin/sh
# Start the game fullscreen. Set UE_ROOT if the engine is elsewhere. Extra arguments go to the engine, e.g. -windowed.
dir=$(dirname "$(readlink -f "$0")")
# Without a size the engine reuses its saved 1280x720 and stretches it over the whole screen.
# Up to 2560 wide, with the 3D drawn at 60% of that and upscaled, runs about 50 fps on the RTX 4060.
res=$(xrandr 2>/dev/null | awk '/\*/ { split($1, r, "x"); k = r[1] > 2560 ? 2560 / r[1] : 1; printf "-ResX=%d -ResY=%d", r[1] * k, r[2] * k; exit }')
exec "${UE_ROOT:-$HOME/UnrealEngine/5.8.4}/Engine/Binaries/Linux/UnrealEditor" "$dir/Pool.uproject" -game -fullscreen $res \
	-ExecCmds="r.ScreenPercentage 60,r.TSR.History.ScreenPercentage 100" "$@"
