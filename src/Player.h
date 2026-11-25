// The player: where they are in the maze and which way they're facing.
#pragma once
#include <stdint.h>

class Player {

	public:

		int16_t x;   // position, 8.8 fixed-point cells (x wraps through the side tunnel)
		int16_t y;
		uint8_t angle;     // facing, 256 = full turn: 0 east, 64 south, 128 west, 192 north
		uint8_t targetAngle;   // the quarter turn being turned towards (a multiple of 64)
		int8_t waitingTurn;    // a turn (-64 left, 64 right) held while running, made at the next side opening

		void wrap() {
		
			if (this->x < 0) {
				this->x += WORLD_W;
			}
			else if (this->x >= WORLD_W) {
				this->x -= WORLD_W;
			}

		}
};
