// One row of the high score table: three initials and a score.
#pragma once
#include <stdint.h>

class HighScore {

	public:

		char initials[3];
		uint16_t score;

};
