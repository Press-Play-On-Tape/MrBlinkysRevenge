#pragma once

#define DEBUG_CLEAR_LEVEL 0 // testing: hold A and press B during play to complete the level (set to 0 for release)
#define DEBUG_END_GAME 0    // testing: B during play ends the game and goes to the high scores (replaces the B map; set to 0 for release)
#define DEBUG_ONE_LIFE 0    // testing: start each game with 1 life instead of 3 (set to 0 for release)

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

	constexpr uint8_t TurnSpeed = 8;   // angle turned per frame towards the next quarter turn (must divide 64)
	constexpr uint8_t GhostWarning_Range = 4;   // cells: a ghost this close, but out of sight, shows a warning arrow ..
	constexpr uint8_t GhostWarning_Solid = 2;   // .. which blinks, until it's this close

	constexpr uint16_t EEPROM_Address = EEPROM_STORAGE_SPACE_START + 420;
	constexpr uint8_t  EEPROM_Magic = 0x7D  ;

	constexpr uint8_t  MazeWidth = 19;    // cells
	constexpr uint8_t  MazeHeight = 21;   // cells


	// Maze cell flags (Maze::cells) ..

	constexpr uint8_t  CellWall = 1;
	constexpr uint8_t  CellPellet = 2;
	constexpr uint8_t  CellPower = 4;
	constexpr uint8_t  Temp_CellMark = 16;   		// level generation only: room already joined to the tree
	constexpr uint8_t  Temp_CellSeen = 32;   		// level generation only: room reached by Maze::allJoined()


	// Sprite frame counts (Images::Pellet / Images::Power) ..

	constexpr uint8_t  PelletFrames = 8;   			// Diameters 1..8: 1..6 in Images::Pellet (8x8), 7..8 in Images::PelletLarge (10x10)
	constexpr uint8_t  PowerFrames = 8;   			// Diameters 2..16 step 2: 2..14 in Images::Power (16x16), 16 in Images::PowerLarge (18x18)
	constexpr uint8_t  PowerBurstFrames = 12;   		// eating a power orb: 2 frames of flash, then 10 of a ring bursting out
	constexpr uint8_t  PelletLargeFrom = 6;   		// first frame drawn from Images::PelletLarge
	constexpr uint8_t  PowerLargeFrom = 7;   		// first frame drawn from Images::PowerLarge

	constexpr uint8_t  DyingFramesCount = 50;   
	const uint8_t DeathSpin[DyingFramesCount] PROGMEM = {
		3, 5, 7, 10, 12, 14, 17, 19, 21, 23,
		25, 27, 29, 31, 33, 34, 36, 38, 39, 41,
		42, 44, 45, 47, 48, 49, 50, 52, 53, 54,
		55, 56, 57, 57, 58, 59, 60, 60, 61, 61,
		62, 62, 63, 63, 63, 64, 64, 64, 64, 64,
	};

	constexpr uint8_t  NumberHighScores = 3;   		// Entries in the high score table
	constexpr uint8_t  NumberGhosts = 4;

	constexpr uint8_t  WidthOf3DView = 96;   		// Width of the 3D view; the right 32px is the HUD
	constexpr uint8_t  FocalLength = 72;     		// Projection distance in pixels (~66 degree FOV)
	constexpr uint16_t WallProjectionScale = FocalLength * 256;   // wall height on screen = this / distance

	constexpr uint8_t HighScore_GhostSize = 64;    	// projected size handed to drawGhost()
	constexpr uint8_t HighScore_TableX = 85;       	
	constexpr uint8_t HighScore_TableY = 37;       	
	constexpr uint8_t HighScore_RowHeight = 9;
	constexpr int8_t  HighScore_GhostY = 6;        	
	constexpr uint8_t HighScore_GhostSway = 20;    	

	// smooth 0..13 noise used to roughen rock walls
	const uint8_t RockWall_Noise[16] PROGMEM = { 3, 9, 5, 12, 7, 2, 10, 6, 13, 4, 8, 11, 1, 6, 9, 4 };

};
