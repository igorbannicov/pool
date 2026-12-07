// Engine-independent rules for two players: 8-ball, snooker and Russian free pyramid.
#pragma once
#include "PoolPhysics.h"

namespace pool
{
enum class Group { Open, Solids, Stripes };     // 8-ball only

struct Match
{
	Game game = Game::Pool;
	int player = 0;                     // whose turn, 0 or 1
	Group group[2] = {Group::Open, Group::Open};
	int score[2] = {0, 0};              // snooker points, or balls taken in pyramid
	int cue = 0;                        // the ball being struck; any ball in pyramid
	bool breaking = true;
	bool ballInHand = true;             // the incoming player may place the cue ball
	bool onColour = false;              // snooker: a red went down, a colour is next
	int winner = -1;
	int run = 0;                        // points or balls made in this visit to the table
	const char* message = "Break";
};

constexpr int PyramidTarget = 8;        // balls needed to win

int Left(const std::vector<Ball>& balls, Group group);
int SnookerValue(int ball);
std::vector<int> Targets(const std::vector<Ball>& balls, const Match& match);   // balls that may be hit first
bool Free(const Table& table, const std::vector<Ball>& balls, int index, double x, double y);   // can ball[index] sit here?
void Constrain(const Match& match, double& x, double& y);   // keeps ball in hand where it may be placed
// Call once the balls have stopped. Spots balls and passes the turn as needed.
void Judge(Match& match, std::vector<Ball>& balls, const std::vector<Event>& events);
}
