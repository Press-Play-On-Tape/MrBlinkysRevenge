#pragma once

enum class GameState : uint8_t {
	SplashScreen,
	Title,
	Ready,
	Play,
	Dying,
	Clear,
	Over
};

enum {
	STYLE_SMOOTH,
	STYLE_BRICK,
	STYLE_ROCK
};

#define C_WALL  1
#define C_PEL   2
#define C_POW   4
#define C_INNER 8      // wall fully surrounded by walls (hidden on map)
#define PELLET_FRAMES 8   // diameters 1..8, 8x8 frames
#define POWER_FRAMES 8    // diameters 2..16 step 2, 16x16 frames
