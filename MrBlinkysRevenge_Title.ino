#include "src/utils/Arduboy2Ext.h"

void title() {

	// Slow spin demo behind the title, from the junction at (4,13) ..

	game.player.x = 4 * 256 + 128;
	game.player.y = 13 * 256 + 128;
	game.player.angle = arduboy.frameCount;

	renderView();

	Sprites::drawExternalMask(0, 14, Images::Banner, Images::Banner_Mask, 0, 0);

	// The settings icon, frames in order: sound on + arrows, sound on, arrows, neither ..

	uint8_t setting = !arduboy.audio.enabled() * 2 + !game.showArrows;

	Sprites::drawExternalMask(WIDTH - 29, HEIGHT - 12, Images::Sounds, Images::Sounds_Mask, setting, setting);

	if (arduboy.justPressed(A_BUTTON)) {
		game.newGame();
	}
	
	// B steps on to the next setting ..

	if (arduboy.justPressed(B_BUTTON)) {

		game.showArrows = !game.showArrows;

		if (game.showArrows) {   // wrapped round to arrows on: sound flips too
			arduboy.audio.toggle();
			arduboy.audio.saveOnOff();
		}

		game.saveHighScores();
		sfx(880, 3);

	}
			
}