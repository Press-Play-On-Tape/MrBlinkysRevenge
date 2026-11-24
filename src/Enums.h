#pragma once

#define DEBUG_CLEAR_LEVEL 1 // testing: hold A and press B during play to complete the level (set to 0 for release)
#define DEBUG_END_GAME 0    // testing: B during play ends the game and goes to the high scores (replaces the B map; set to 0 for release)
#define DEBUG_ONE_LIFE 1    // testing: start each game with 1 life instead of 3 (set to 0 for release)

enum class GameState : uint8_t {
	SplashScreen,
	Title,
	Ready,
	Play,
	Dying,
	Clear,
	Over,
	HighScore
};

enum {
	STYLE_SMOOTH,
	STYLE_BRICK,
	STYLE_ROCK
};

namespace Constants {

	constexpr uint16_t EEPROM_Address = EEPROM_STORAGE_SPACE_START + 420;
	constexpr uint8_t  EEPROM_Magic = 0x7D  ;

};

#define C_WALL  1
#define C_PEL   2
#define C_POW   4
#define C_INNER 8      // wall fully surrounded by walls (hidden on map)
#define PELLET_FRAMES 8   // diameters 1..8, 8x8 frames
#define POWER_FRAMES 8    // diameters 2..16 step 2, 16x16 frames

#define NUM_HIGH 3        // entries in the high score table
 

#define VIEW_W     96         // width of the 3D view; the right 32px is the HUD
#define FOCAL      72          // projection distance in pixels (~66 degree FOV)
#define WALLK      (FOCAL * 256)
#define NUM_GHOSTS 4



struct HighScore {
	char initials[3];
	uint16_t score;
};
