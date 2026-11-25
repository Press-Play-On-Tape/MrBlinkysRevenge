#include "src/utils/Arduboy2Ext.h"

// High score screen: a big floating ghost on the left, the top 4 on the right.
// After a qualifying game the new row is edited in place:
//   UP / DOWN       change the letter
//   RIGHT / A       next letter (A on the last letter saves)
//   LEFT / B        previous letter
// Once saved (or with nothing to enter) A returns to the title.


uint8_t editSlot = 255;     // row being edited, 255 = none
uint8_t editPos;            // letter being edited, 0..2


// ----------------------------------------------------------------------------
//  Called on leaving Game Over: slot the score into the table if it qualifies.
//
void enterHighScores() {

	game.gameState = GameState::HighScore;
	game.ghosts[0].fright = 0;   // the screen's ghost is drawn as ghost 0: show it unfrightened
	editSlot = 255;

	for (uint8_t i = 0; i < Constants::NumberHighScores; i++) {

		if (game.score > game.highScores[i].score) {

			for (uint8_t j = Constants::NumberHighScores - 1; j > i; j--) {
				game.highScores[j] = game.highScores[j - 1];
			}

			memset(game.highScores[i].initials, 'A', 3);   // fresh entry: start from AAA
			game.highScores[i].score = game.score;
			editSlot = i;
			editPos = 0;
			break;

		}

	}

}


// ----------------------------------------------------------------------------
//  Initials entry for the row in editSlot.
//
void editInitials() {

	char &c = game.highScores[editSlot].initials[editPos];

	if (arduboy.justPressed(UP_BUTTON)) {
		c = c >= 'Z' || c < 'A' ? 'A' : c + 1;
		sfx(880, 1);
	}

	if (arduboy.justPressed(DOWN_BUTTON)) {
		c = c <= 'A' || c > 'Z' ? 'Z' : c - 1;
		sfx(880, 1);
	}

	if (arduboy.justPressed(LEFT_BUTTON) || arduboy.justPressed(B_BUTTON)) {
		if (editPos > 0) {
			editPos--;
		}
	}

	if (arduboy.justPressed(RIGHT_BUTTON) || arduboy.justPressed(A_BUTTON)) {

		if (editPos < 2) {
			editPos++;
		}
		else if (arduboy.justPressed(A_BUTTON)) {
			game.saveHighScores();
			editSlot = 255;
			sfx(1400, 5);
		}

	}

}


// Would the pixel at X/Y visible if the ghost weren't there?" It's what makes the big ghost's eyes on the high score screen see-through..

bool highScoreBackdrop(int16_t x, int16_t y) {

	y -= -1;

	if (x < 0 || x >= 128 || y < 0 || y >= 40) {
		return false;
	}

	uint16_t o = (y >> 3) * 128 + x;
	uint8_t bit = 1 << (y & 7);

	return pgm_read_byte(&Images::Banner[2 + o]) & pgm_read_byte(&Images::Banner_Mask[o]) & bit; 

}


void highScore() {

	Sprites::drawExternalMask(0, -1, Images::Banner, Images::Banner_Mask, 0, 0);

	if (editSlot != 255) {
		editInitials();
	}
	else if (arduboy.justPressed(A_BUTTON)) {
		game.level = 1;
		game.loadLevel();
		game.resetPositions();
		game.gameState = GameState::Title;
		return;
	}


	// A ghost with nothing in front of it, swaying gently as it floats ..

	for (uint8_t x = 0; x < WIDTH; x++) {
		zbuf[x] = 0xFFFF;
	}

	int16_t sx = 40 + ((isin(arduboy.frameCount * 2) * Constants::HighScore_GhostSway) >> 8);
	drawGhost(0, sx, 0, Constants::HighScore_GhostSize, false, Constants::HighScore_GhostY, true);

	for (uint8_t i = 0; i < Constants::NumberHighScores; i++) {

		int16_t y = Constants::HighScore_TableY + i * Constants::HighScore_RowHeight;
		font4x6.setCursor(Constants::HighScore_TableX, y);

		for (uint8_t k = 0; k < 3; k++) {
			font4x6.print(game.highScores[i].initials[k]);
		}

		font4x6.print(' ');
		printNum(game.highScores[i].score, 5);


		// Blinking underline under the letter being edited ..

		if (i == editSlot && (arduboy.frameCount & 8)) {
			arduboy.drawFastHLine(Constants::HighScore_TableX + editPos * 5, y + 8, 4, WHITE);
		}

	}

}
