// g++ -std=c++17 -O2 -ISource/Pool Tests/bot_test.cpp Source/Pool/PoolBot.cpp Source/Pool/PoolRules.cpp Source/Pool/PoolPhysics.cpp
#include "PoolBot.h"
#include <algorithm>
#include <chrono>
#include <cstdio>

using namespace pool;

int main()
{
	// The bot plays itself in every game: each match must end, with quick decisions.
	int failed = 0;
	for (Game game : {Game::Pool, Game::Snooker, Game::Pyramid})
	{
		const Table& t = GetTable(game);
		std::vector<Ball> balls = Rack(game);
		Match m;
		m.game = game;
		int shots = 0, fouls = 0;
		double slowest = 0;
		for (; shots < 400 && m.winner < 0; ++shots)
		{
			const auto start = std::chrono::steady_clock::now();
			const Shot s = Choose(balls, m);
			slowest = std::max(slowest, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
			m.cue = s.cue;
			balls[s.cue].p = {s.cueX, s.cueY, 0};
			Strike(t, balls[s.cue], s.dirX, s.dirY, s.speed, s.side, s.height);
			std::vector<Event> events;
			for (int i = 0; i < 600 && Moving(balls); ++i) Step(t, balls, 0.05, &events);
			for (Ball& b : balls) b.w = {};
			Judge(m, balls, events);
			fouls += m.message[0] == 'F' && m.winner < 0;
		}
		const bool ok = m.winner >= 0 && slowest < 15;
		std::printf("%s game %d: winner %d after %d shots, %d fouls, score %d:%d, slowest decision %.1f s\n", ok ? "PASS" : "FAIL",
			(int)game, m.winner, shots, fouls, m.score[0], m.score[1], slowest);
		failed += !ok;
	}
	return failed;
}
