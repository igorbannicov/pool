#include "PoolBot.h"
#include <algorithm>
#include <cmath>

namespace pool
{
namespace
{
struct Line                             // a pot to try: cue ball, its position and aim, before choosing speed
{
	int cue;
	double cueX, cueY, dirX, dirY;
	double difficulty;
};

// Is the way from a to b free of every ball except the two named?
bool Clear(const Table& t, const std::vector<Ball>& balls, double ax, double ay, double bx, double by, int skip1, int skip2)
{
	const double sx = bx - ax, sy = by - ay, len2 = sx * sx + sy * sy;
	for (int i = 0; i < (int)balls.size(); ++i)
	{
		if (i == skip1 || i == skip2 || balls[i].pocketed) continue;
		const double u = len2 > 0 ? std::clamp(((balls[i].p.x - ax) * sx + (balls[i].p.y - ay) * sy) / len2, 0.0, 1.0) : 0.0;
		if (std::hypot(balls[i].p.x - ax - u * sx, balls[i].p.y - ay - u * sy) < 2 * t.R) return false;
	}
	return true;
}

// Every pot with a clear path, easiest first.
std::vector<Line> Pots(const std::vector<Ball>& balls, Match m)
{
	const Table& t = GetTable(m.game);
	const double X = t.Length / 2, Y = t.Width / 2, g = t.CornerGap / 2;
	const double pockets[6][2] = {{-X + g, -Y + g}, {X - g, -Y + g}, {-X + g, Y - g}, {X - g, Y - g}, {0, -Y}, {0, Y}};

	std::vector<int> cues = {0};
	if (m.game == Game::Pyramid)
	{
		cues.clear();
		for (int i = 0; i < (int)balls.size(); ++i)
			if (!balls[i].pocketed) cues.push_back(i);
	}

	std::vector<Line> lines;
	for (int cue : cues)
	{
		m.cue = cue;
		for (int i : Targets(balls, m))
			for (const auto& pocket : pockets)
			{
				const Vec& o = balls[i].p;
				double px = pocket[0] - o.x, py = pocket[1] - o.y;
				const double toPocket = std::hypot(px, py);
				px /= toPocket;
				py /= toPocket;
				const double gx = o.x - 2 * t.R * px, gy = o.y - 2 * t.R * py;     // ghost ball
				if (!Clear(t, balls, o.x, o.y, pocket[0], pocket[1], cue, i)) continue;

				// From where the ball lies and, with ball in hand, from straight behind the ghost ball.
				for (int straight = 0; straight <= (m.ballInHand ? 1 : 0); ++straight)
				{
					double cx = balls[cue].p.x, cy = balls[cue].p.y;
					if (straight)
					{
						cx = gx - 0.3 * px;
						cy = gy - 0.3 * py;
						double lx = cx, ly = cy;
						Constrain(m, lx, ly);
						if (lx != cx || ly != cy || !Free(t, balls, cue, cx, cy)) continue;
					}
					double dx = gx - cx, dy = gy - cy;
					const double toGhost = std::hypot(dx, dy);
					if (toGhost == 0) continue;
					dx /= toGhost;
					dy /= toGhost;
					const double cut = dx * px + dy * py;
					if (cut < 0.2 || !Clear(t, balls, cx, cy, gx, gy, cue, i)) continue;
					lines.push_back({cue, cx, cy, dx, dy, (toPocket + 0.3) * (toGhost + 0.3) / (cut * cut)});
				}
			}
	}
	std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.difficulty < b.difficulty; });
	return lines;
}

// Plays the shot on a copy of the table, aimed off by `error` radians, and scores the result.
double Score(std::vector<Ball> balls, Match m, const Shot& s, double error)
{
	const Table& t = GetTable(m.game);
	const int me = m.player;
	const int lead = m.score[me] - m.score[1 - me];
	m.cue = s.cue;
	balls[s.cue].p = {s.cueX, s.cueY, 0};
	const double c = std::cos(error), n = std::sin(error);
	Strike(t, balls[s.cue], s.dirX * c - s.dirY * n, s.dirX * n + s.dirY * c, s.speed, s.side, s.height);
	std::vector<Event> events;
	for (int i = 0; i < 400 && Moving(balls); ++i) Step(t, balls, 0.05, &events);
	for (Ball& b : balls) b.w = {};
	Judge(m, balls, events);

	if (m.winner >= 0) return m.winner == me ? 1000 : -1000;
	const int gained = m.score[me] - m.score[1 - me] - lead;
	const std::vector<Line> next = Pots(balls, m);
	const double ease = next.empty() ? 0 : 1 / (1 + next[0].difficulty);
	if (m.player == me) return 100 + 8 * gained + 50 * ease;
	return (m.ballInHand || gained < 0 ? -100 + 5 * gained : -10) - 30 * ease;
}

Shot Aimed(const std::vector<Ball>& balls, int cue, double fromX, double fromY, double toX, double toY, double speed)
{
	const double d = std::hypot(toX - fromX, toY - fromY);
	return {cue, fromX, fromY, (toX - fromX) / d, (toY - fromY) / d, speed, 0, 0};
}
}

Shot Choose(const std::vector<Ball>& balls, const Match& m)
{
	const Table& t = GetTable(m.game);
	if (m.breaking)
	{
		if (m.game == Game::Pool) return Aimed(balls, 0, -t.Length / 4, 0.12, t.Length / 4, 0, 8.0);
		if (m.game == Game::Pyramid) return Aimed(balls, 0, -t.Length / 4 - 0.02, 0.2, t.Length / 4, 0.02, 6.0);
		// Snooker: clip the end red of the back row and come back down the table.
		int red = 1;
		for (int i = 2; i <= 15; ++i)
			if (balls[i].p.x + balls[i].p.y > balls[red].p.x + balls[red].p.y) red = i;
		Shot s = Aimed(balls, 0, BaulkX - 0.02, 0.2, balls[red].p.x, balls[red].p.y + 1.7 * t.R, 2.8);
		s.side = 0.3;
		return s;
	}

	const int cue = m.cue;
	const Vec at = balls[cue].p;
	Shot best = {cue, at.x, at.y, 1, 0, 1.5, 0, 0};
	double bestScore = -1e9;
	auto Try = [&](const Shot& s)
	{
		double score = Score(balls, m, s, 0);
		// A pot is only worth it if it survives a slightly imperfect stroke.
		if (score > 0) score = (score + Score(balls, m, s, 0.003) + Score(balls, m, s, -0.003)) / 3;
		if (score > bestScore)
		{
			bestScore = score;
			best = s;
		}
	};

	std::vector<Line> pots = Pots(balls, m);
	if (pots.size() > 6) pots.resize(6);
	for (const Line& l : pots)
		for (double speed : {1.3, 2.2, 3.8})
			for (double height : {-0.35, 0.0, 0.3})
				Try({l.cue, l.cueX, l.cueY, l.dirX, l.dirY, speed, 0, height});
	if (bestScore > 50) return best;

	// No reliable pot: touch a nearby legal ball from different sides, looking for a safe result.
	std::vector<int> near = Targets(balls, m);
	auto Distance = [&](int i) { return std::hypot(balls[i].p.x - at.x, balls[i].p.y - at.y); };
	std::sort(near.begin(), near.end(), [&](int a, int b) { return Distance(a) < Distance(b); });
	if (near.size() > 7) near.resize(7);
	for (int i : near)
	{
		const double dx = balls[i].p.x - at.x, dy = balls[i].p.y - at.y, d = std::hypot(dx, dy);
		for (double offset : {-1.5, -0.8, 0.0, 0.8, 1.5})
			for (double speed : {1.0, 2.5})
				Try(Aimed(balls, cue, at.x, at.y, balls[i].p.x - dy / d * offset * t.R, balls[i].p.y + dx / d * offset * t.R, speed));
	}
	// Last resort when everything of ours is hidden: sweep all directions.
	for (int k = 0; bestScore <= -100 && k < 90; ++k)
		Try({cue, at.x, at.y, std::cos(k * 0.0698), std::sin(k * 0.0698), 2.5, 0, 0});
	return best;
}
}
