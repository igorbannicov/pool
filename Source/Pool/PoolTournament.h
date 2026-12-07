// Engine-independent knockout tournament: you and seven computer players, three rounds.
#pragma once
#include "PoolPhysics.h"
#include <random>
#include <utility>

namespace pool
{
struct Entrant
{
	const char* name;
	double error;                       // degrees, how much this player's aim scatters
};

// Entrant 0 is the person playing.
inline const Entrant Field[8] = {
	{"YOU", 0}, {"T. HARTLEY", 0.9}, {"J. OKAFOR", 0.75}, {"M. DUBOIS", 0.6},
	{"A. CIOBANU", 0.5}, {"K. NAKANO", 0.4}, {"L. FERRIS", 0.3}, {"V. SOKOL", 0.22}};

struct Tournament
{
	Game game = Game::Pool;
	int round = 0;                      // the round to play next: quarter-final, semi-final, final
	int slot[4][8] = {};                // entrants in each round; the winners move up, slot 3,0 is the champion
	int frames[3][8] = {};              // frames won in the match, by slot
	bool out = false;                   // you have lost
	std::mt19937 random;

	void Start(Game which, unsigned seed)
	{
		*this = Tournament();
		game = which;
		random.seed(seed);
		for (int i = 0; i < 8; ++i) slot[0][i] = i;
		for (int i = 7; i > 1; --i) std::swap(slot[0][i], slot[0][1 + random() % i]);   // you stay on top
	}
	// Frames needed to win a match in a round.
	int Race(int r) const { return game == Game::Pool ? (r < 2 ? 2 : 3) : (r < 1 ? 1 : 2); }
	int Opponent() const { return slot[round][1]; }
	bool Over() const { return round == 3; }

	// Your match is over. The other matches are decided too, and the rest of the draw if you are out.
	void Finish(int yours, int theirs)
	{
		out = theirs > yours;
		frames[round][0] = yours;
		frames[round][1] = theirs;
		slot[round + 1][0] = out ? slot[round][1] : 0;
		for (int match = 1; match < (4 >> round); ++match) Simulate(match);
		for (++round; out && round < 3; ++round)
			for (int match = 0; match < (4 >> round); ++match) Simulate(match);
	}

private:
	void Simulate(int match)
	{
		const int a = slot[round][2 * match], b = slot[round][2 * match + 1];
		// The steadier player is more likely to take each frame.
		std::bernoulli_distribution first(Field[b].error / (Field[a].error + Field[b].error));
		int won[2] = {0, 0};
		while (won[0] < Race(round) && won[1] < Race(round)) ++won[first(random) ? 0 : 1];
		frames[round][2 * match] = won[0];
		frames[round][2 * match + 1] = won[1];
		slot[round + 1][match] = won[0] > won[1] ? a : b;
	}
};
}
