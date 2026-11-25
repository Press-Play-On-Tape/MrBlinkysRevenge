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
	int16_t x() const { return this->cx * 256 + 128 + DX[this->dir] * (int16_t)this->prog; }
	int16_t y() const { return this->cy * 256 + 128 + DY[this->dir] * (int16_t)this->prog; }

	// movement speed in 1/256 cell per frame
	uint8_t speed(uint8_t level) const {
		if (this->fright) {
			return 8;
		}
		uint8_t s = 13 + level;
		return s > 21 ? 21 : s;
	}

	// turn around mid-corridor (when a power orb is eaten)
	void reverse() {
		if (this->prog == 0) {
			return;
		}
		this->cx = Maze::wrapCX(this->cx + DX[this->dir]);
		this->cy += DY[this->dir];
		this->dir = (this->dir + 2) & 3;
		this->prog = 256 - this->prog;
	}
};
