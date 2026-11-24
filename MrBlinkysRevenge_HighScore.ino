#include "src/utils/Arduboy2Ext.h"

// High score screen: a big floating ghost on the left, the top 4 on the right.
// After a qualifying game the new row is edited in place:
//   UP / DOWN       change the letter
//   RIGHT / A       next letter (A on the last letter saves)
//   LEFT / B        previous letter
// Once saved (or with nothing to enter) A returns to the title.

#define HS_GHOST_SIZE 64    // projected size handed to drawGhost: ~45px tall
#define HS_TABLE_X    60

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
	drawGhost(0, sx, 0, HS_GHOST_SIZE);

	arduboy.setCursor(HS_TABLE_X - 1, 2);
	arduboy.print(F("HI-SCORES"));
	arduboy.drawFastHLine(HS_TABLE_X - 1, 11, 128 - HS_TABLE_X, WHITE);

	for (uint8_t i = 0; i < NUM_HIGH; i++) {
		int16_t y = 17 + i * 12;
		arduboy.setCursor(HS_TABLE_X, y);
		arduboy.print((char)('1' + i));
		arduboy.print(' ');
		for (uint8_t k = 0; k < 3; k++) {
			arduboy.print(highScores[i].initials[k]);
		}
		arduboy.print(' ');
		printNum(highScores[i].score, 5);

		if (i == editSlot && (frame & 8)) {
			// blinking underline under the letter being edited
			arduboy.drawFastHLine(HS_TABLE_X + (2 + editPos) * 6, y + 8, 5, WHITE);
		}
	}

}
