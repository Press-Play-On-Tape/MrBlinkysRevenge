#include "src/utils/Arduboy2Ext.h"
void title() {


	// Slow spin demo behind the title, from the junction at (4,13) ..

	game.player.x = 4 * 256 + 128;
	game.player.y = 13 * 256 + 128;
	game.player.angle = arduboy.frameCount;

	renderView();

	Sprites::drawExternalMask(0, 14, Images::Banner, Images::Banner_Mask, 0, 0);
	Sprites::drawExternalMask(113, 54, Images::Sounds, Images::Sounds_Mask, !arduboy.audio.enabled(), !arduboy.audio.enabled());

	if (arduboy.justPressed(A_BUTTON)) {
		game.newGame();
	}
	
	if (arduboy.justPressed(B_BUTTON)) {
		arduboy.audio.toggle();
		arduboy.audio.saveOnOff();
		sfx(880, 3);
	}
			
}