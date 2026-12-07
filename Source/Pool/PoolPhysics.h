// Engine-independent physics for pool, snooker and Russian pyramid. SI units, table centre at (0,0), x along the long side.
#pragma once
#include <vector>

namespace pool
{
enum class Game { Pool, Snooker, Pyramid };

struct Vec
{
	double x = 0, y = 0, z = 0;
};

struct Ball
{
	Vec p;                              // z unused
	Vec v;                              // z unused
	Vec w;                              // angular velocity, rad/s
	bool pocketed = false;
};

struct Segment
{
	double ax, ay, bx, by;
};

struct Event
{
	enum Type { Hit, Cushion, Pocket };
	Type type;
	int a, b;                           // ball indices, b only for Hit
	double speed;                       // impact speed, m/s
};

struct Table
{
	Game game;
	double R;                           // ball radius
	double Length, Width;               // playing surface, nose to nose
	double CornerGap, SideGap;          // cushion cut back from the corner, half mouth of a side pocket
	double CornerLean, SideLean;        // how far the jaw facings lean into the pocket
	int balls;
	std::vector<Segment> cushions;
};

const Table& GetTable(Game game);
// Snooker: x of the baulk line, radius of the D, and the spot of colour 16 (yellow) to 21 (black).
constexpr double BaulkX = -3.569 / 2 + 0.737;
constexpr double DRadius = 0.292;
Vec ColourSpot(int ball);
// Cue strike. side and height are the tip offset from the centre in ball radii (+ is right and up).
void Strike(const Table& table, Ball& ball, double dirX, double dirY, double speed, double side, double height);
// [0] is the cue ball. Pool and pyramid: 1..15 by number. Snooker: 1..15 reds, 16..21 yellow to black.
std::vector<Ball> Rack(Game game);
void Step(const Table& table, std::vector<Ball>& balls, double dt, std::vector<Event>* events = nullptr);
bool Moving(const std::vector<Ball>& balls);
}
