#include "PoolTournament.h"
#include <cstdio>
#include <set>

using namespace pool;
static int failed = 0;
static void Check(const char* name, bool ok)
{
	std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
	failed += !ok;
}

int main()
{
	bool draw = true, wins = true, loses = true, sound = true;
	for (unsigned seed = 0; seed < 500; ++seed)
	{
		Tournament t;
		t.Start(Game(seed % 3), seed);
		draw &= t.slot[0][0] == 0 && std::set<int>(t.slot[0], t.slot[0] + 8).size() == 8;
		const int stopAt = seed % 4;    // lose this round, 3 = win it all
		while (!t.Over())
		{
			const bool lose = t.round == stopAt;
			t.Finish(lose ? 0 : t.Race(t.round), lose ? t.Race(t.round) : 0);
		}
		if (stopAt == 3) wins &= !t.out && t.slot[3][0] == 0;
		else loses &= t.out && t.slot[3][0] != 0;
		for (int r = 0; r < 3; ++r)
			for (int m = 0; m < (4 >> r); ++m)
			{
				const int a = t.frames[r][2 * m], b = t.frames[r][2 * m + 1];
				sound &= (a == t.Race(r)) != (b == t.Race(r)) && t.slot[r + 1][m] == t.slot[r][2 * m + (b > a)];
			}
	}
	Check("draw: eight different players, you on top", draw);
	Check("winning three matches makes you champion", wins);
	Check("losing still produces a champion", loses);
	Check("every match has one winner who goes through", sound);
	return failed != 0;
}
