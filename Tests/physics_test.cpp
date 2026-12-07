// g++ -std=c++17 -O2 -ISource/Pool Tests/physics_test.cpp Source/Pool/PoolPhysics.cpp
#include "PoolPhysics.h"
#include <cmath>
#include <cstdio>

using namespace pool;

static const Table& T = GetTable(Game::Pool);
static const double R = T.R, Length = T.Length, Width = T.Width;

static int failed = 0;
static void Check(const char* name, bool ok, double value)
{
	std::printf("%s %s (%.4f)\n", ok ? "PASS" : "FAIL", name, value);
	failed += !ok;
}

static Ball At(double x, double y, double vx = 0, double vy = 0)
{
	Ball b;
	b.p = {x, y, 0};
	b.v = {vx, vy, 0};
	return b;
}

static void Settle(std::vector<Ball>& balls)
{
	for (int i = 0; i < 60 * 60 && Moving(balls); ++i) Step(T, balls, 1.0 / 60);
}

int main()
{
	{   // A sliding ball starts rolling at 5/7 of its initial speed.
		std::vector<Ball> b = {At(-1, 0, 1.0, 0)};
		Step(T, b, 0.2);
		Check("slide to roll 5/7", std::abs(b[0].v.x - 5.0 / 7) < 0.02, b[0].v.x);
	}
	{   // Stun shot, head on: cue ball all but stops.
		std::vector<Ball> b = {At(-0.06, 0, 2.0, 0), At(0, 0)};
		Step(T, b, 0.01);
		Check("stun stops cue ball", b[0].v.x < 0.1 && b[1].v.x > 1.8, b[0].v.x);
	}
	{   // Rolling cue ball follows through after contact.
		std::vector<Ball> b = {At(-0.5, 0, 2.0, 0), At(0.3, 0)};
		for (int i = 0; i < 200 && b[1].v.x == 0; ++i) Step(T, b, 0.005);
		const double x = b[0].p.x;
		Step(T, b, 0.5);
		Check("follow", b[0].p.x > x + 0.05, b[0].p.x - x);
	}
	{   // Straight into a corner pocket and a side pocket.
		std::vector<Ball> b = {At(0.8, 0.165, 1.5, 1.5)};
		Settle(b);
		Check("corner pocket", b[0].pocketed, b[0].p.x);
		b = {At(0, 0, 0, 1.5)};
		Settle(b);
		Check("side pocket", b[0].pocketed, b[0].p.y);
	}
	{   // Running tight along a rail still drops into the corner and passes the side pocket.
		std::vector<Ball> b = {At(-0.5, Width / 2 - R, 2.0, 0)};
		Settle(b);
		Check("rail into corner", b[0].pocketed && b[0].p.x > 1.2, b[0].p.x);
	}
	{   // Cushion bounces the ball back.
		std::vector<Ball> b = {At(0.5, 0.4, 0, 1.0)};
		Step(T, b, 0.3);
		Check("cushion", !b[0].pocketed && b[0].v.y < 0, b[0].v.y);
	}
	{   // A rolling ball keeps over half of its speed off a cushion.
		std::vector<Ball> b = {At(1.1, 0.2, 1.0, 0)};
		b[0].w.y = 1.0 / R;
		Step(T, b, 0.8);
		Check("rolling rebound", b[0].v.x < -0.45 && b[0].v.x > -0.75, -b[0].v.x);
	}
	{   // Draw brings the cue ball back, follow sends it on.
		for (double height : {-0.4, 0.4})
		{
			std::vector<Ball> b = {At(-0.4, 0), At(0, 0)};
			Strike(T, b[0], 1, 0, 2.5, 0, height);
			for (int i = 0; i < 200 && b[1].v.x == 0; ++i) Step(T, b, 0.005);
			const double x = b[0].p.x;
			Step(T, b, 0.8);
			Check(height < 0 ? "draw" : "top spin", (b[0].p.x - x) * height > 0.02, b[0].p.x - x);
		}
	}
	{   // Right english into a cushion comes off to the right (+y when aiming +x).
		std::vector<Ball> b = {At(0.8, 0.2)};
		Strike(T, b[0], 1, 0, 2.0, 0.4, 0);
		Step(T, b, 0.5);
		Check("right english", b[0].v.y > 0.1, b[0].v.y);
	}
	{   // A stunned cut shot throws the object ball off the line of centres.
		std::vector<Ball> b = {At(-0.06, -0.03, 1.0, 0), At(0, 0)};
		const double line = 0.03 / std::sqrt(4 * R * R - 0.03 * 0.03);
		Step(T, b, 0.02);
		const double got = b[1].v.y / b[1].v.x;
		Check("throw", got < line && got > line - 0.15, line - got);
	}
	{   // Break at full power: balls come to rest, stay on the table, don't overlap.
		std::vector<Ball> b = Rack(Game::Pool);
		b[0].v.x = 9.0;
		Settle(b);
		Check("break settles", !Moving(b), 0);
		double minDist = 1e9;
		bool inside = true;
		for (size_t i = 0; i < b.size(); ++i)
		{
			if (b[i].pocketed) continue;
			inside &= std::abs(b[i].p.x) <= Length / 2 && std::abs(b[i].p.y) <= Width / 2;
			for (size_t j = i + 1; j < b.size(); ++j)
				if (!b[j].pocketed) minDist = std::fmin(minDist, std::hypot(b[i].p.x - b[j].p.x, b[i].p.y - b[j].p.y));
		}
		Check("break stays inside", inside, 0);
		Check("no overlap", minDist > 2 * R - 0.001, minDist);
	}
	for (Game game : {Game::Pool, Game::Snooker, Game::Pyramid})
	{   // Every table: a ball sent at the middle of a pocket mouth drops, and the rack is legal.
		const Table& t = GetTable(game);
		const double X = t.Length / 2, Y = t.Width / 2;
		std::vector<Ball> b = {At(X - 0.4, Y - 0.4, 1.2, 1.2)};
		b[0].v = {1.2, 1.2, 0};
		b[0].p = {X - t.CornerGap / 2 - 0.4, Y - t.CornerGap / 2 - 0.4, 0};
		for (int i = 0; i < 600 && Moving(b); ++i) Step(t, b, 1.0 / 60);
		Check("corner pocket on each table", b[0].pocketed, b[0].p.x);
		b = {At(0, 0, 0, 1.5)};
		for (int i = 0; i < 600 && Moving(b); ++i) Step(t, b, 1.0 / 60);
		Check("side pocket on each table", b[0].pocketed, b[0].p.y);
		b = Rack(game);
		double closest = 1e9;
		for (size_t i = 0; i < b.size(); ++i)
			for (size_t j = i + 1; j < b.size(); ++j) closest = std::fmin(closest, std::hypot(b[i].p.x - b[j].p.x, b[i].p.y - b[j].p.y));
		Check("rack without overlaps", (int)b.size() == t.balls && closest >= 2 * t.R, closest);
	}
	return failed != 0;
}
