#include "src/utils/Arduboy2Ext.h"

// High score screen: a big floating ghost on the left, the top 4 on the right.
// After a qualifying game the new row is edited in place:
//   UP / DOWN       change the letter
//   RIGHT / A       next letter (A on the last letter saves)
//   LEFT / B        previous letter
// Once saved (or with nothing to enter) A returns to the title.

#define HS_GHOST_SIZE 64    // projected size handed to drawGhost: ~45px tall
#define HS_TABLE_X    70   // rows are 50px wide in Font4x6
#define HS_TABLE_Y    35   // first row, just below the banner (which ends at y 34)
#define HS_ROW_H      7
#define HS_GHOST_Y    6    // drop the ghost's float so its hem dips to the bottom of the screen

uint8_t editSlot = 255;     // row being edited, 255 = none
uint8_t editPos;            // letter being edited, 0..2
char lastInitials[3] = { 'A', 'A', 'A' };   // offered again on the next entry


// ----------------------------------------------------------------------------
//  Called on leaving Game Over: slot the score into the table if it qualifies.
//
void enterHighScores() {

	gameState = GameState::HighScore;
	ghosts[0].fright = 0;   // the screen's ghost is drawn as ghost 0: show it unfrightened
	editSlot = 255;

	for (uint8_t i = 0; i < NUM_HIGH; i++) {
		if (score > highScores[i].score) {
			for (uint8_t j = NUM_HIGH - 1; j > i; j--) {
				highScores[j] = highScores[j - 1];
			}
			memcpy(highScores[i].initials, lastInitials, 3);
			highScores[i].score = score;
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

	char &c = highScores[editSlot].initials[editPos];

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
			memcpy(lastInitials, highScores[editSlot].initials, 3);
			saveHighScores();
			editSlot = 255;
			sfx(1400, 5);
		}
	}

}


// ----------------------------------------------------------------------------
//  Update and draw the screen.
//
void highScore() {

	Sprites::drawExternalMask(0, 0, Images::Banner, Images::Banner_Mask, 0, 0);


	if (editSlot != 255) {
		editInitials();
	}
	else if (arduboy.justPressed(A_BUTTON)) {
		level = 1;
		loadLevel();
		resetPositions();
		gameState = GameState::Title;
		return;
	}

	// a ghost with nothing in front of it, swaying gently as it floats
	for (uint8_t x = 0; x < WIDTH; x++) {
		zbuf[x] = 0xFFFF;
	}
	int16_t sx = 27 + ((isin(frame * 2) * 4) >> 8);
	drawGhost(0, sx, 0, HS_GHOST_SIZE, false, HS_GHOST_Y);

	// no heading: the banner fills the top, leaving room for just the 4 rows
	for (uint8_t i = 0; i < NUM_HIGH; i++) {
		int16_t y = HS_TABLE_Y + i * HS_ROW_H;
		font4x6.setCursor(HS_TABLE_X, y);
		font4x6.print((char)('1' + i));
		font4x6.print(' ');
		for (uint8_t k = 0; k < 3; k++) {
			font4x6.print(highScores[i].initials[k]);
		}
		font4x6.print(' ');
		printNum(highScores[i].score, 5);

		if (i == editSlot && (frame & 8)) {
			// blinking underline under the letter being edited ('1' + space = 8px in)
			arduboy.drawFastHLine(HS_TABLE_X + 8 + editPos * 5, y + 7, 4, WHITE);
		}
	}

}
