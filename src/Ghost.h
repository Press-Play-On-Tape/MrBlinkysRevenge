// A ghost: moves cell to cell along the maze grid.
#pragma once
#include <stdint.h>
#include "Maze.h"

// ghost states
enum {
	G_WAIT,
	G_LEAVE,
	G_ACTIVE
};

class Ghost {

public:
	uint8_t cx, cy;     // cell it is leaving
	uint8_t dir;        // direction of travel (index into DX/DY)
	uint8_t state;      // G_WAIT / G_LEAVE / G_ACTIVE
	uint8_t fright;     // frightened by a power orb
	uint16_t prog;      // progress toward next cell, 0..255
	uint16_t timer;     // frames left in the den (G_WAIT)

	// world position in 8.8 fixed-point cells (x may be just outside the maze
	// while passing through the side tunnel)
	int16_t x() const { return cx * 256 + 128 + DX[dir] * (int16_t)prog; }
	int16_t y() const { return cy * 256 + 128 + DY[dir] * (int16_t)prog; }

	// movement speed in 1/256 cell per frame
	uint8_t speed(uint8_t level) const {
		if (fright) {
			return 8;
		}
		uint8_t s = 13 + level;
		return s > 21 ? 21 : s;
	}

	// turn around mid-corridor (when a power orb is eaten)
	void reverse() {
		if (prog == 0) {
			return;
		}
		cx = Maze::wrapCX(cx + DX[dir]);
		cy += DY[dir];
		dir = (dir + 2) & 3;
		prog = 256 - prog;
	}
};
