#include "src/utils/Arduboy2Ext.h"
void title() {


	// Slow spin demo behind the title, from the junction at (4,13) ..

	player.x = 4 * 256 + 128;
	player.y = 13 * 256 + 128;
	player.angle = arduboy.frameCount;

	renderView();

	Sprites::drawExternalMask(0, 14, Images::Banner, Images::Banner_Mask, 0, 0);
	Sprites::drawExternalMask(113, 54, Images::Sounds, Images::Sounds_Mask, !arduboy.audio.enabled(), !arduboy.audio.enabled());

	if (arduboy.justPressed(A_BUTTON)) {
		newGame();
	}
	
	if (arduboy.justPressed(B_BUTTON)) {
		arduboy.audio.toggle();
		arduboy.audio.saveOnOff();
		sfx(880, 3);
	}
			
}