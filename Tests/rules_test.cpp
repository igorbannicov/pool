// g++ -std=c++17 -ISource/Pool Tests/rules_test.cpp Source/Pool/PoolRules.cpp Source/Pool/PoolPhysics.cpp
#include "PoolRules.h"
#include <cstdio>

using namespace pool;

static int failed = 0;
static void Check(const char* name, bool ok)
{
	std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
	failed += !ok;
}

static Event Hit(int b) { return {Event::Hit, 0, b, 1}; }
static Event Rail(int a) { return {Event::Cushion, a, a, 1}; }
static Event Down(int a) { return {Event::Pocket, a, a, 1}; }

// Plays one shot: marks the pocketed balls, then judges.
static Match Shot(Match m, std::vector<Ball>& balls, const std::vector<Event>& events)
{
	for (const Event& e : events)
		if (e.type == Event::Pocket) balls[e.a].pocketed = true;
	Judge(m, balls, events);
	return m;
}

int main()
{
	Match open;
	open.breaking = false;
	Match solids = open;
	solids.group[0] = Group::Solids;
	solids.group[1] = Group::Stripes;
	std::vector<Ball> b = Rack(Game::Pool);

	Match m = Shot(Match(), b, {Hit(1), Rail(1), Rail(2), Rail(3), Rail(4)});
	Check("dry legal break passes the turn", m.player == 1 && !m.ballInHand && !m.breaking);
	m = Shot(Match(), b, {Hit(1), Rail(1)});
	Check("weak break is a foul", m.player == 1 && m.ballInHand);
	m = Shot(Match(), b, {Hit(1), Down(8)});
	Check("8 on the break is spotted", m.winner == -1 && !b[8].pocketed && m.player == 0);

	b = Rack(Game::Pool);
	m = Shot(open, b, {Hit(9), Down(9)});
	Check("first pot picks the group", m.group[0] == Group::Stripes && m.group[1] == Group::Solids && m.player == 0);

	b = Rack(Game::Pool);
	m = Shot(solids, b, {Hit(9), Rail(9)});
	Check("wrong ball first", m.player == 1 && m.ballInHand);
	m = Shot(solids, b, {Hit(1)});
	Check("no cushion", m.ballInHand);
	m = Shot(solids, b, {});
	Check("no ball hit", m.ballInHand);
	m = Shot(solids, b, {Hit(1), Down(1), Down(0)});
	Check("scratch", m.player == 1 && m.ballInHand && !b[0].pocketed);

	b = Rack(Game::Pool);
	m = Shot(solids, b, {Hit(1), Down(8)});
	Check("early 8 loses", m.winner == 1);
	b = Rack(Game::Pool);
	for (int i = 1; i <= 7; ++i) b[i].pocketed = true;
	m = Shot(solids, b, {Hit(8), Down(8)});
	Check("8 after the group wins", m.winner == 0);
	b = Rack(Game::Pool);
	for (int i = 1; i <= 6; ++i) b[i].pocketed = true;
	m = Shot(solids, b, {Hit(7), Down(7), Down(8)});
	Check("last ball and 8 in one shot loses", m.winner == 1);
	// Snooker
	Match sn;
	sn.game = Game::Snooker;
	sn.breaking = false;
	b = Rack(Game::Snooker);
	m = Shot(sn, b, {Hit(1), Down(1)});
	Check("snooker: red scores 1, colour next", m.score[0] == 1 && m.onColour && m.player == 0);
	m = Shot(m, b, {Hit(21), Down(21)});
	Check("snooker: black scores 7 and returns", m.score[0] == 8 && !b[21].pocketed && !m.onColour && m.player == 0);
	b = Rack(Game::Snooker);
	m = Shot(sn, b, {Hit(19), Down(19)});
	Check("snooker: wrong colour gives 5 and respots", m.score[1] == 5 && !b[19].pocketed && m.player == 1);
	b = Rack(Game::Snooker);
	m = Shot(sn, b, {});
	Check("snooker: miss gives 4", m.score[1] == 4);
	m = Shot(sn, b, {Hit(1), Down(0)});
	Check("snooker: scratch gives ball in hand", m.ballInHand && !b[0].pocketed && m.score[1] == 4);
	for (int i = 1; i <= 15; ++i) b[i].pocketed = true;
	m = Shot(sn, b, {Hit(16), Down(16)});
	Check("snooker: final yellow stays down", b[16].pocketed && m.score[0] == 2 && m.player == 0);
	for (int i = 16; i <= 20; ++i) b[i].pocketed = true;
	sn.score[0] = 30;
	m = Shot(sn, b, {Hit(21), Down(21)});
	Check("snooker: black ends the frame", m.winner == 0 && m.score[0] == 37);

	// Russian pyramid
	Match py;
	py.game = Game::Pyramid;
	py.breaking = false;
	b = Rack(Game::Pyramid);
	m = Shot(py, b, {Hit(3), Down(3), Down(0)});
	Check("pyramid: both balls count", m.score[0] == 2 && m.player == 0 && !b[m.cue].pocketed);
	Check("run: counts the visit", m.run == 2);
	Check("run: ends with the turn", Shot(m, b, {Hit(4), Rail(4)}).run == 0);
	b = Rack(Game::Pyramid);
	m = Shot(py, b, {Hit(3)});
	int gone = 0;
	for (const Ball& ball : b) gone += ball.pocketed;
	Check("pyramid: foul gives the opponent a ball", m.score[1] == 1 && gone == 1 && m.player == 1);
	b = Rack(Game::Pyramid);
	py.score[0] = 7;
	m = Shot(py, b, {Hit(3), Down(3)});
	Check("pyramid: eighth ball wins", m.winner == 0);
	return failed != 0;
}
