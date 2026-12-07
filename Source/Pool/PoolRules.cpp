#include "PoolRules.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace pool
{
namespace
{
Group GroupOf(int ball)
{
	return ball >= 1 && ball <= 7 ? Group::Solids : ball >= 9 ? Group::Stripes : Group::Open;
}

// Puts a ball on a spot, or the nearest free point from there along the x axis, towards the far end first.
void Spot(const Table& t, std::vector<Ball>& balls, int index, double x, double y)
{
	double at = x;
	for (double step : {0.001, -0.001})
	{
		for (at = x; std::abs(at) < t.Length / 2 - t.R && !Free(t, balls, index, at, y); at += step) {}
		if (Free(t, balls, index, at, y) && std::abs(at) < t.Length / 2 - t.R) break;
	}
	balls[index] = Ball();
	balls[index].p = {at, y, 0};
}

struct Summary                          // what happened during a shot
{
	int first = -1;                     // first ball the cue ball touched
	bool railAfter = false;             // a cushion or a pocket after that contact
	bool scratch = false;               // cue ball pocketed
	std::vector<int> down;              // other balls pocketed
	std::set<int> onRail;
};

Summary Read(const std::vector<Event>& events, int cue)
{
	Summary s;
	for (const Event& e : events)
	{
		if (e.type == Event::Hit && s.first < 0 && (e.a == cue || e.b == cue)) s.first = e.a == cue ? e.b : e.a;
		if (e.type != Event::Hit) s.railAfter |= s.first >= 0;
		if (e.type == Event::Cushion && e.a != cue) s.onRail.insert(e.a);
		if (e.type == Event::Pocket)
		{
			if (e.a == cue) s.scratch = true;
			else s.down.push_back(e.a);
		}
	}
	return s;
}

void JudgePool(Match& m, std::vector<Ball>& balls, const std::vector<Event>& events)
{
	const Table& t = GetTable(Game::Pool);
	Summary s = Read(events, 0);
	const auto eightAt = std::find(s.down.begin(), s.down.end(), 8);
	const bool eight = eightAt != s.down.end();
	if (eight) s.down.erase(eightAt);

	const Group mine = m.group[m.player];
	int pocketedMine = 0;
	for (int i : s.down) pocketedMine += mine == Group::Open || GroupOf(i) == mine;
	// Was the player already on the 8 when the shot started?
	const bool onEight = mine != Group::Open && Left(balls, mine) + pocketedMine == 0;

	const char* foul = nullptr;
	if (s.scratch) foul = "Foul: cue ball pocketed";
	else if (s.first < 0) foul = "Foul: no ball hit";
	else if (!m.breaking && (onEight ? s.first != 8 : s.first == 8 || (mine != Group::Open && GroupOf(s.first) != mine)))
		foul = "Foul: wrong ball first";
	else if (m.breaking && s.down.empty() && !eight && s.onRail.size() < 4) foul = "Foul: illegal break";
	else if (!m.breaking && !s.railAfter && s.down.empty() && !eight) foul = "Foul: no cushion after contact";

	if (eight && !m.breaking)
	{
		const bool won = onEight && !foul;
		m.winner = won ? m.player : 1 - m.player;
		m.message = won ? "8-ball pocketed" : "8-ball pocketed illegally";
		m.ballInHand = false;
		return;
	}
	if (eight) Spot(t, balls, 8, t.Length / 4, 0);
	if (s.scratch) Spot(t, balls, 0, -t.Length / 4, 0);

	bool again = false;
	m.message = "";
	if (!foul)
	{
		if (m.breaking) again = !s.down.empty() || eight;
		else if (mine != Group::Open) again = pocketedMine > 0;
		else if (!s.down.empty())
		{
			m.group[m.player] = GroupOf(s.down[0]);
			m.group[1 - m.player] = m.group[m.player] == Group::Solids ? Group::Stripes : Group::Solids;
			again = true;
		}
	}
	m.breaking = false;
	m.ballInHand = foul != nullptr;
	if (foul) m.message = foul;
	if (!again) m.player = 1 - m.player;
}

// Simplified: no "foul and a miss", no free ball, and the first colour hit counts as the nominated one.
void JudgeSnooker(Match& m, std::vector<Ball>& balls, const std::vector<Event>& events)
{
	const Table& t = GetTable(Game::Snooker);
	const Summary s = Read(events, 0);
	auto WasDown = [&](int i) { return std::find(s.down.begin(), s.down.end(), i) != s.down.end(); };

	// The table as it was before the shot.
	int reds = 0, lowest = 0;
	for (int i = 1; i <= 15; ++i) reds += !balls[i].pocketed || WasDown(i);
	for (int i = 21; i >= 16; --i)
		if (!balls[i].pocketed || WasDown(i)) lowest = i;
	const bool onRed = !m.onColour && reds > 0;
	const bool inOrder = !m.onColour && reds == 0;
	const int nominated = m.onColour && s.first >= 16 ? s.first : 0;
	auto IsOn = [&](int i) { return onRed ? i <= 15 : inOrder ? i == lowest : i == nominated; };

	bool foul = s.scratch || s.first < 0;
	int penalty = std::max(4, inOrder ? SnookerValue(lowest) : nominated ? SnookerValue(nominated) : 4);
	if (s.first >= 0 && !(m.onColour ? s.first >= 16 : IsOn(s.first)))
	{
		foul = true;
		penalty = std::max(penalty, SnookerValue(s.first));
	}
	for (int i : s.down)
		if (!IsOn(i))
		{
			foul = true;
			penalty = std::max(penalty, SnookerValue(i));
		}

	const bool again = !foul && !s.down.empty();
	// Colours come back unless potted legally in the final sequence.
	if (foul || !inOrder)
		for (int i = 21; i >= 16; --i)
			if (WasDown(i))
			{
				Vec at = ColourSpot(i);
				for (int other = 21; other >= 16 && !Free(t, balls, i, at.x, at.y); --other)
					if (Free(t, balls, i, ColourSpot(other).x, ColourSpot(other).y)) at = ColourSpot(other);
				Spot(t, balls, i, at.x, at.y);
			}
	if (s.scratch) Spot(t, balls, 0, BaulkX - 0.1, 0.15);

	m.message = "";
	if (foul)
	{
		m.score[1 - m.player] += penalty;
		m.message = s.scratch ? "Foul: cue ball pocketed" : s.first < 0 ? "Foul: no ball hit" : "Foul: wrong ball";
	}
	else
		for (int i : s.down) m.score[m.player] += SnookerValue(i);
	m.onColour = again && onRed;
	m.breaking = false;
	m.ballInHand = s.scratch;
	if (!again) m.player = 1 - m.player;

	// The frame ends with the black.
	if (inOrder && lowest == 21 && (foul || WasDown(21)))
	{
		if (m.score[0] != m.score[1])
		{
			m.winner = m.score[1] > m.score[0];
			m.message = "Frame over";
			m.ballInHand = false;
		}
		else
		{
			Spot(t, balls, 21, ColourSpot(21).x, 0);
			Spot(t, balls, 0, BaulkX - 0.1, 0.15);
			m.ballInHand = true;
			m.message = "Tied: black respotted";
		}
	}
}

// Free pyramid: any ball may be struck, every legally pocketed ball counts, first to eight.
void JudgePyramid(Match& m, std::vector<Ball>& balls, const std::vector<Event>& events)
{
	const Table& t = GetTable(Game::Pyramid);
	Summary s = Read(events, m.cue);
	if (s.scratch) s.down.push_back(m.cue);        // potting the struck ball counts too

	const char* foul = nullptr;
	if (s.first < 0) foul = "Foul: no ball hit";
	else if (!s.railAfter) foul = "Foul: nothing reached a cushion";
	else if (m.breaking && s.down.empty() && s.onRail.size() < 3) foul = "Foul: weak break";

	m.message = "";
	if (foul)
	{
		for (int i : s.down) Spot(t, balls, i, t.Length / 4, 0);   // pocketed on a foul: back on the table
		// Penalty: the opponent takes a ball; the one nearest a pocket, which the offender would have liked.
		int take = -1;
		double nearest = 1e9;
		for (int i = 0; i < (int)balls.size(); ++i)
		{
			const double d = std::hypot(std::min(std::abs(balls[i].p.x), t.Length / 2 - std::abs(balls[i].p.x)),
				t.Width / 2 - std::abs(balls[i].p.y));
			if (!balls[i].pocketed && d < nearest)
			{
				nearest = d;
				take = i;
			}
		}
		if (take >= 0)
		{
			balls[take].pocketed = true;
			++m.score[1 - m.player];
		}
		m.message = foul;
	}
	else m.score[m.player] += (int)s.down.size();

	for (int p = 0; p < 2; ++p)
		if (m.score[p] >= PyramidTarget)
		{
			m.winner = p;
			m.message = "Eight balls";
		}
	for (int i = 0; i < (int)balls.size() && balls[m.cue].pocketed; ++i)
		if (!balls[i].pocketed) m.cue = i;
	m.breaking = false;
	m.ballInHand = false;
	if (foul || s.down.empty()) m.player = 1 - m.player;
}
}

int Left(const std::vector<Ball>& balls, Group group)
{
	int n = 0;
	for (int i = 1; i < (int)balls.size(); ++i)
		n += GroupOf(i) == group && !balls[i].pocketed;
	return n;
}

int SnookerValue(int ball)
{
	return ball <= 15 ? 1 : ball - 14;
}

std::vector<int> Targets(const std::vector<Ball>& balls, const Match& m)
{
	std::vector<int> out;
	auto Add = [&](int from, int to)
	{
		for (int i = from; i <= to; ++i)
			if (!balls[i].pocketed) out.push_back(i);
	};
	if (m.game == Game::Pyramid)
	{
		Add(0, 15);
		out.erase(std::remove(out.begin(), out.end(), m.cue), out.end());
	}
	else if (m.game == Game::Snooker)
	{
		if (!m.onColour) Add(1, 15);
		if (out.empty())
		{
			Add(16, 21);
			if (!m.onColour && !out.empty()) out.resize(1);
		}
	}
	else
	{
		const Group mine = m.group[m.player];
		if (mine != Group::Stripes) Add(1, 7);
		if (mine != Group::Solids) Add(9, 15);
		if (out.empty()) out.push_back(8);
	}
	return out;
}

bool Free(const Table& t, const std::vector<Ball>& balls, int index, double x, double y)
{
	for (int i = 0; i < (int)balls.size(); ++i)
		if (i != index && !balls[i].pocketed && std::hypot(balls[i].p.x - x, balls[i].p.y - y) < 2 * t.R) return false;
	return true;
}

void Constrain(const Match& m, double& x, double& y)
{
	const Table& t = GetTable(m.game);
	const double halfL = t.Length / 2 - t.R, halfW = t.Width / 2 - t.R;
	if (m.game == Game::Snooker)        // inside the D
	{
		x = std::min(x, BaulkX);
		const double d = std::hypot(x - BaulkX, y);
		if (d > DRadius)
		{
			x = BaulkX + (x - BaulkX) * DRadius / d;
			y *= DRadius / d;
		}
		return;
	}
	// 8-ball: behind the head string on the break, anywhere after a foul. Pyramid: in the house.
	const bool kitchen = m.breaking || m.game == Game::Pyramid;
	x = std::clamp(x, -halfL, kitchen ? -t.Length / 4 : halfL);
	y = std::clamp(y, -halfW, halfW);
}

void Judge(Match& m, std::vector<Ball>& balls, const std::vector<Event>& events)
{
	const int shooter = m.player, before = m.score[shooter];
	if (m.game == Game::Snooker) JudgeSnooker(m, balls, events);
	else if (m.game == Game::Pyramid) JudgePyramid(m, balls, events);
	else JudgePool(m, balls, events);

	if (m.player != shooter) m.run = 0;
	else if (m.game != Game::Pool) m.run += m.score[shooter] - before;
	else
		for (const Event& e : events) m.run += e.type == Event::Pocket && e.a != 0;
}
}
