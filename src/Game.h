// The game in progress: score, lives and level, plus the high score table.
#pragma once

#include <stdint.h>
#include <EEPROM.h>
#include "Enums.h"
#include "Ghost.h"
#include "HighScore.h"
#include "Maze.h"
#include "Player.h"

class Game {

	public:

		uint16_t score;
		uint8_t lives;
		uint8_t level;
		uint8_t wallStyle;
		HighScore highScores[Constants::NumberHighScores];   // best first; saved in EEPROM after Constants::EEPROM_Magic
		bool showArrows = true;   // warning arrows for ghosts close by but out of sight; saved in EEPROM after the high scores

		Ghost ghosts[Constants::NumberGhosts];
		Player player;
		GameState gameState = GameState::SplashScreen;
		Maze maze;

		uint16_t stateTimer;   // frames left in the current timed state (Ready, Dying, Clear ..)
		uint16_t powerTimer;   // frames of fright left after a power orb
		uint8_t powerBurst;     // frames left of the power orb burst: a flash, then a ring bursting out
		uint16_t modeTimer;    // frames into the current scatter / chase phase
		bool scatter;          // ghosts head for their corners rather than chasing



		void resetPositions() {
			this->player.x = 9 * 256 + 128;
			this->player.y = 15 * 256 + 128;
			// face down the longest open corridor from the start cell (never a wall);
			// ties go to west, then east, north, south. Direction d is angle d * 64.
			const uint8_t PREF[4] = { 2, 0, 3, 1 };
			uint8_t bestRun = 0;
			this->player.angle = 128;
			for (uint8_t k = 0; k < 4; k++) {
				uint8_t d = PREF[k];
				uint8_t run = 0;
				while (run < Constants::MazeWidth && this->maze.cellOpen(9 + DX[d] * (run + 1), 15 + DY[d] * (run + 1))) {
					run++;
				}
				if (run > bestRun) {
					bestRun = run;
					this->player.angle = d * 64;
				}
			}
			this->player.targetAngle = this->player.angle;
			this->player.waitingTurn = 0;
			uint16_t delay = 60 - (this->level > 5 ? 50 : this->level * 10);
			for (uint8_t i = 0; i < Constants::NumberGhosts; i++) {
				Ghost &g = this->ghosts[i];
				g.prog = 0;
				g.fright = 0;
				g.timer = (i) * (delay + 30);
				g.state = GhostStates::Wait;
			}
			this->ghosts[0].cx = 9;
			this->ghosts[0].cy = 7;
			this->ghosts[0].dir = 2;
			this->ghosts[0].state = GhostStates::Active;
			this->ghosts[1].cx = 9;
			this->ghosts[1].cy = 9;
			this->ghosts[1].dir = 3;
			this->ghosts[2].cx = 8;
			this->ghosts[2].cy = 9;
			this->ghosts[2].dir = 0;
			this->ghosts[3].cx = 10;
			this->ghosts[3].cy = 9;
			this->ghosts[3].dir = 2;
			this->powerTimer = 0;
			this->powerBurst = 0;
			this->modeTimer = 0;
			this->scatter = true;
		}

		// How long a power orb's fright lasts on this level, in frames ..

		uint16_t powerDuration() const {
			return this->level > 7 ? 80 : 240 - (this->level - 1) * 25;
		}

		void loadLevel() {

			this->wallStyle = this->level ? (this->level - 1) % 3 : STYLE_SMOOTH;   // smooth, brick, rock, repeat
			this->maze.load(this->level);

		}

		void newGame() {

			this->score = 0;
			#if DEBUG_ONE_LIFE
				this->lives = 1;
			#else
				this->lives = 3;
			#endif
			this->level = 1;
			this->loadLevel();
			this->resetPositions();
			this->gameState = GameState::Ready;
			this->stateTimer = 60;
			
		}

		void saveHighScores() {

			EEPROM.update(Constants::EEPROM_Address, Constants::EEPROM_Magic);
			EEPROM.put(Constants::EEPROM_Address + 1, this->highScores);
			EEPROM.put(Constants::EEPROM_Address + 1 + sizeof(this->highScores), this->showArrows);

		}

};
