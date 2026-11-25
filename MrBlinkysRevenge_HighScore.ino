#include "src/utils/Arduboy2Ext.h"

// High score screen: a big floating ghost on the left, the top 4 on the right.
// After a qualifying game the new row is edited in place:
//   UP / DOWN       change the letter
//   RIGHT / A       next letter (A on the last letter saves)
//   LEFT / B        previous letter
// Once saved (or with nothing to enter) A returns to the title.

#define HS_GHOST_SIZE 64    // projected size handed to drawGhost: ~45px tall
#define HS_BANNER_Y   -1   // banner position (it's 40px tall)
#define HS_TABLE_X    85   // rows are 42px wide in Font4x6: right-aligned with a 1px margin
#define HS_TABLE_Y    37   // first row, just below the banner (its art ends at y 33)
#define HS_ROW_H      9
#define HS_GHOST_Y    6    // drop the ghost's float so its hem dips to the bottom of the screen
#define HS_GHOST_SWAY 20   // left / right float, pixels either side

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


// ----------------------------------------------------------------------------
//  What's behind the ghost at (x, y): the banner, drawn masked at (0, HS_BANNER_Y) onto a
//  cleared screen, so a pixel is lit where both the image and its mask are.
//  The ghost's see-through eyes copy these pixels back.
//
bool highScoreBackdrop(int16_t x, int16_t y) {

	y -= HS_BANNER_Y;
	if (x < 0 || x >= 128 || y < 0 || y >= 40) {
		return false;
	}
	uint16_t o = (y >> 3) * 128 + x;
	uint8_t bit = 1 << (y & 7);
	return pgm_read_byte(&Images::Banner[2 + o]) & pgm_read_byte(&Images::Banner_Mask[o]) & bit;   // Banner has a 2-byte size header, the mask doesn't

}


// ----------------------------------------------------------------------------
//  Update and draw the screen.
//
void highScore() {

	Sprites::drawExternalMask(0, HS_BANNER_Y, Images::Banner, Images::Banner_Mask, 0, 0);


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

	// a ghost with nothing in front of it, swaying gently as it floats
	for (uint8_t x = 0; x < WIDTH; x++) {
		zbuf[x] = 0xFFFF;
	}
	int16_t sx = 40 + ((isin(arduboy.frameCount * 2) * HS_GHOST_SWAY) >> 8);
	drawGhost(0, sx, 0, HS_GHOST_SIZE, false, HS_GHOST_Y, true);

	// no heading: the banner fills the top, leaving room for just the rows
	for (uint8_t i = 0; i < Constants::NumberHighScores; i++) {
		int16_t y = HS_TABLE_Y + i * HS_ROW_H;
		font4x6.setCursor(HS_TABLE_X, y);
		for (uint8_t k = 0; k < 3; k++) {
			font4x6.print(game.highScores[i].initials[k]);
		}
		font4x6.print(' ');
		printNum(game.highScores[i].score, 5);

		if (i == editSlot && (arduboy.frameCount & 8)) {
			// blinking underline under the letter being edited
			arduboy.drawFastHLine(HS_TABLE_X + editPos * 5, y + 8, 4, WHITE);
		}
	}

}
