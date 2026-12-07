#include "PoolPhysics.h"
#include <algorithm>
#include <cmath>

namespace pool
{
namespace
{
constexpr double G = 9.81;
constexpr double SlideMu = 0.2;
constexpr double RollMu = 0.01;
constexpr double SpinDecel = 10.0;      // side spin, rad/s^2
constexpr double BallE = 0.95;
constexpr double CushionE = 0.75;
constexpr double SubStep = 0.0002;
constexpr double ThrowMu = 0.06;        // ball on ball
constexpr double GripMu = 0.2;          // ball on cushion
constexpr double NoseSin = 0.27;        // the cushion nose touches this far above centre, in radii

void Cloth(Ball& b, double R, double dt)
{
	// Velocity of the ball's contact point relative to the cloth.
	const double ux = b.v.x - R * b.w.y;
	const double uy = b.v.y + R * b.w.x;
	const double u = std::hypot(ux, uy);

	if (u > 3.5 * SlideMu * G * dt)     // sliding
	{
		const double nx = ux / u, ny = uy / u;
		b.v.x -= SlideMu * G * nx * dt;
		b.v.y -= SlideMu * G * ny * dt;
		b.w.x -= 2.5 * SlideMu * G / R * ny * dt;
		b.w.y += 2.5 * SlideMu * G / R * nx * dt;
	}
	else                                // rolling
	{
		b.v.x -= ux * 2.0 / 7.0;
		b.v.y -= uy * 2.0 / 7.0;
		const double s = std::hypot(b.v.x, b.v.y);
		const double k = s > RollMu * G * dt ? 1.0 - RollMu * G * dt / s : 0.0;
		b.v.x *= k;
		b.v.y *= k;
		b.w.x = -b.v.y / R;
		b.w.y = b.v.x / R;
	}

	const double dz = SpinDecel * dt;
	b.w.z = std::abs(b.w.z) > dz ? b.w.z - std::copysign(dz, b.w.z) : 0.0;
}

// Returns the closing speed if the balls hit, 0 otherwise.
double Collide(Ball& a, Ball& b, double R)
{
	const double dx = b.p.x - a.p.x, dy = b.p.y - a.p.y;
	const double d2 = dx * dx + dy * dy;
	if (d2 >= 4 * R * R || d2 == 0) return 0;

	const double d = std::sqrt(d2), nx = dx / d, ny = dy / d;
	const double push = (2 * R - d) / 2;
	a.p.x -= nx * push;
	a.p.y -= ny * push;
	b.p.x += nx * push;
	b.p.y += ny * push;

	const double closing = (a.v.x - b.v.x) * nx + (a.v.y - b.v.y) * ny;
	if (closing <= 0) return 0;
	const double j = (1 + BallE) / 2 * closing;
	a.v.x -= j * nx;
	a.v.y -= j * ny;
	b.v.x += j * nx;
	b.v.y += j * ny;

	// Friction between the balls: throws the object ball and trades side spin.
	const double tx = -ny, ty = nx;
	const double slip = (a.v.x - b.v.x) * tx + (a.v.y - b.v.y) * ty + R * (a.w.z + b.w.z);
	const double f = std::copysign(std::min(std::abs(slip) / 7, ThrowMu * j), slip);
	a.v.x -= f * tx;
	a.v.y -= f * ty;
	b.v.x += f * tx;
	b.v.y += f * ty;
	a.w.z -= 2.5 * f / R;
	b.w.z -= 2.5 * f / R;
	return closing;
}

double Cushion(Ball& b, const Segment& s, double R)
{
	const double sx = s.bx - s.ax, sy = s.by - s.ay;
	const double t = std::clamp(((b.p.x - s.ax) * sx + (b.p.y - s.ay) * sy) / (sx * sx + sy * sy), 0.0, 1.0);
	const double dx = b.p.x - (s.ax + t * sx), dy = b.p.y - (s.ay + t * sy);
	const double d2 = dx * dx + dy * dy;
	if (d2 >= R * R || d2 == 0) return 0;

	const double d = std::sqrt(d2), nx = dx / d, ny = dy / d;
	b.p.x += nx * (R - d);
	b.p.y += ny * (R - d);

	const double vn = b.v.x * nx + b.v.y * ny;
	if (vn >= 0) return 0;
	b.v.x -= (1 + CushionE) * vn * nx;
	b.v.y -= (1 + CushionE) * vn * ny;

	// The hit above centre also turns the roll around, so the ball doesn't fight its old spin.
	const double roll = 2.5 * NoseSin * (1 + CushionE) * -vn / R;
	b.w.x -= roll * ny;
	b.w.y += roll * nx;

	// Side spin grips the rubber and changes the rebound angle.
	const double tx = -ny, ty = nx;
	const double slip = b.v.x * tx + b.v.y * ty - R * b.w.z;
	const double f = std::copysign(std::min(std::abs(slip) / 3.5, GripMu * (1 + CushionE) * -vn), slip);
	b.v.x -= f * tx;
	b.v.y -= f * ty;
	b.w.z += 2.5 * f / R;
	return -vn;
}
}

namespace
{
Table Make(Game game, double r, double length, double width, double cornerGap, double sideGap,
	double cornerLean, double sideLean, int balls)
{
	Table t{game, r, length, width, cornerGap, sideGap, cornerLean, sideLean, balls, {}};
	const double X = length / 2, Y = width / 2, C = cornerGap, S = sideGap;
	t.cushions = {
		{-X + C, -Y, -S, -Y}, {S, -Y, X - C, -Y},
		{-X + C, Y, -S, Y},   {S, Y, X - C, Y},
		{-X, -Y + C, -X, Y - C}, {X, -Y + C, X, Y - C},
	};
	// Jaw facings run back D from each end of a cushion, leaning into the pocket (as in make_table.py).
	constexpr double D = 0.05;
	for (double a : {-1.0, 1.0})
		for (double b : {-1.0, 1.0})
		{
			t.cushions.push_back({a * (X - C), b * Y, a * (X - C + cornerLean), b * (Y + D)});   // long rail, corner
			t.cushions.push_back({a * S, b * Y, a * (S - sideLean), b * (Y + D)});               // long rail, side
			t.cushions.push_back({a * X, b * (Y - C), a * (X + D), b * (Y - C + cornerLean)});   // short rail, corner
		}
	return t;
}
}

const Table& GetTable(Game game)
{
	//                                   R        length  width  corner  side    leans         balls
	static const Table PoolTable    = Make(Game::Pool,    0.028575, 2.54,  1.27,  0.081,  0.064,  0.064, 0.0125, 16);
	static const Table SnookerTable = Make(Game::Snooker, 0.02625,  3.569, 1.778, 0.0608, 0.0525, 0.050, 0.012,  22);
	static const Table PyramidTable = Make(Game::Pyramid, 0.034,    3.55,  1.775, 0.0516, 0.0415, 0.050, 0.004,  16);
	return game == Game::Snooker ? SnookerTable : game == Game::Pyramid ? PyramidTable : PoolTable;
}

Vec ColourSpot(int ball)
{
	const double X = GetTable(Game::Snooker).Length / 2;
	const Vec spots[6] = {{BaulkX, DRadius, 0}, {BaulkX, -DRadius, 0}, {BaulkX, 0, 0}, {0, 0, 0}, {X / 2, 0, 0}, {X - 0.324, 0, 0}};
	return spots[ball - 16];
}

void Strike(const Table& table, Ball& b, double dirX, double dirY, double speed, double side, double height)
{
	b.v = {dirX * speed, dirY * speed, 0};
	const double k = 2.5 * speed / table.R;
	b.w = {-dirY * height * k, dirX * height * k, -side * k};
}

std::vector<Ball> Rack(Game game)
{
	const Table& t = GetTable(game);
	std::vector<Ball> balls(t.balls);
	const double d = 2 * t.R + 0.00002;
	const double X = t.Length / 2;
	// Place of the k-th ball of a triangle row.
	auto Triangle = [&](Ball& b, double apex, int row, int k) { b.p = {apex + row * d * std::sqrt(3.0) / 2, (k - row / 2.0) * d, 0}; };

	// 8-ball: black in the middle, one solid and one stripe in the back corners. Pyramid: the same order.
	static const int Order[15] = {1, 9, 2, 10, 8, 3, 11, 4, 12, 5, 13, 6, 14, 15, 7};
	int i = 0;
	for (int row = 0; row < 5; ++row)
		for (int k = 0; k <= row; ++k, ++i)
			if (game == Game::Snooker) Triangle(balls[i + 1], X / 2 + 2 * t.R + 0.002, row, k);
			else Triangle(balls[Order[i]], X / 2, row, k);

	if (game == Game::Snooker)
	{
		for (int colour = 16; colour <= 21; ++colour) balls[colour].p = ColourSpot(colour);
		balls[0].p = {BaulkX - 0.1, 0.15, 0};
	}
	else balls[0].p = {-X / 2 - (game == Game::Pyramid ? 0.05 : 0.0), 0, 0};
	return balls;
}

void Step(const Table& table, std::vector<Ball>& balls, double dt, std::vector<Event>* events)
{
	const double R = table.R, Length = table.Length, Width = table.Width;
	// Slower contacts than this are balls resting against something.
	auto Report = [events](Event::Type type, size_t a, size_t b, double speed)
	{
		if (events && speed > 0.02) events->push_back({type, (int)a, (int)b, speed});
	};
	for (; dt > 0; dt -= SubStep)
	{
		const double h = std::min(dt, SubStep);
		for (Ball& b : balls)
		{
			if (b.pocketed) continue;
			Cloth(b, R, h);
			b.p.x += b.v.x * h;
			b.p.y += b.v.y * h;
		}
		for (size_t i = 0; i < balls.size(); ++i)
			for (size_t j = i + 1; j < balls.size(); ++j)
				if (!balls[i].pocketed && !balls[j].pocketed) Report(Event::Hit, i, j, Collide(balls[i], balls[j], R));
		for (size_t i = 0; i < balls.size(); ++i)
		{
			Ball& b = balls[i];
			if (b.pocketed) continue;
			if (std::abs(b.p.x) < Length / 2 - R && std::abs(b.p.y) < Width / 2 - R) continue;
			for (const Segment& s : table.cushions) Report(Event::Cushion, i, i, Cushion(b, s, R));
			// Past the cushion line is only reachable through a pocket mouth.
			if (std::abs(b.p.x) > Length / 2 || std::abs(b.p.y) > Width / 2)
			{
				if (events) events->push_back({Event::Pocket, (int)i, (int)i, std::hypot(b.v.x, b.v.y)});
				b.pocketed = true;
				b.v = b.w = {};
			}
		}
	}
}

bool Moving(const std::vector<Ball>& balls)
{
	for (const Ball& b : balls)
		if (!b.pocketed && (b.v.x != 0 || b.v.y != 0 || b.w.x != 0 || b.w.y != 0)) return true;
	return false;
}
}
