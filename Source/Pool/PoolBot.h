// Engine-independent computer player: tries shots on a copy of the table and keeps the best.
#pragma once
#include "PoolRules.h"

namespace pool
{
struct Shot
{
	int cue;                            // which ball to strike (a choice only in pyramid)
	double cueX, cueY;                  // where it is (moved only with ball in hand)
	double dirX, dirY;
	double speed, side, height;
};

// Takes a few seconds at most; safe to call from a worker thread.
Shot Choose(const std::vector<Ball>& balls, const Match& match);
}
