// MR BLINKY'S REVENGE - a first-person 3D maze chomper for Arduboy
//
// Wander the tunnels in first person, gobble every pellet and keep away from
// the ghosts. Grab a power orb and, for a short while, you can chomp them.
//
// Controls
//   UP / DOWN      move forward / back
//   LEFT / RIGHT   turn
//   A + LEFT/RIGHT strafe
//   B (hold)       show the full maze map
//   Title screen:  A = start, B = sound on/off

#include "src/utils/Arduboy2Ext.h"
#include <EEPROM.h>
#include "src/Enums.h"
#include "src/Images.h"
#include "src/Maze.h"
#include "src/Ghost.h"
#include "src/Tables.h"
#include "src/fonts/Font4x6.h"

Arduboy2Ext arduboy;
BeepPin1 beep;
Font4x6 font4x6;   // all text: A-Z a-z 0-9 ! . (anything else prints as a gap)

// ---------------------------------------------------------------- constants
#define VIEW_W     96         // width of the 3D view; the right 32px is the HUD
#define FOCAL      72          // projection distance in pixels (~66 degree FOV)
#define WALLK      (FOCAL * 256)
#define NUM_GHOSTS 4
#define DEBUG_CLEAR_LEVEL 1 // testing: hold A and press B during play to complete the level (set to 0 for release)
#define DEBUG_END_GAME 0    // testing: B during play ends the game and goes to the high scores (replaces the B map; set to 0 for release)


#define EE_ADDR  (EEPROM_STORAGE_SPACE_START + 420)
#define EE_MAGIC 0x7D   // bumped from 0x7C when the single hiscore became a table


const uint8_t CORNER_X[4] = { 1, 17, 1, 17 };
const uint8_t CORNER_Y[4] = { 1, 1, 19, 19 };

// ---------------------------------------------------------------- state


uint8_t viewW = VIEW_W;   // current 3D view width: VIEW_W in play, full screen on the title
uint16_t wallK = WALLK;   // wall projection scale: WALLK in play, smaller on the title so the scenery sits further back
uint16_t zbuf[WIDTH];
uint8_t fkey[WIDTH];
uint8_t *sbuf;

Ghost ghosts[NUM_GHOSTS];

int16_t px, py;          // player position, 8.8 fixed point cells
uint8_t pa;              // player angle, 256 = full turn
int16_t cdx, cdy;        // camera direction (Q8)

GameState gameState = GameState::SplashScreen;
uint16_t stateTimer;
uint16_t frame;
uint16_t score;
HighScore highScores[NUM_HIGH];   // best first; saved in EEPROM after EE_MAGIC
uint8_t lives, level;

uint8_t wallStyle;
Maze maze;
uint16_t powerTimer;
uint8_t chain;
uint16_t modeTimer;
bool scatter;

// defined in MrBlinkysRevenge_Utils.ino
int16_t isin(uint8_t a);
int16_t icos(uint8_t a);
void sfx(uint16_t hz, uint8_t dur);
uint8_t chooseDir(uint8_t i);

// defined in MrBlinkysRevenge_SplashScreen.ino
void splashScreen();

// defined in MrBlinkysRevenge_HighScore.ino
void enterHighScores();
void highScore();
bool highScoreBackdrop(int16_t x, int16_t y);


void updateGhosts() {
	for (uint8_t i = 0; i < NUM_GHOSTS; i++) {
		Ghost &g = ghosts[i];
		if (g.state == G_WAIT) {
			if (g.timer) {
				g.timer--;
			}
			else {
				g.state = G_LEAVE;
				g.prog = 0;
				g.dir = chooseDir(i);
			}
			continue;
		}
		g.prog += g.speed(level);
		while (g.prog >= 256) {
			g.prog -= 256;
			g.cx = Maze::wrapCX(g.cx + DX[g.dir]);
			g.cy += DY[g.dir];
			if (g.state == G_LEAVE && g.cy <= 7) {
				g.state = G_ACTIVE;
			}
			g.dir = chooseDir(i);
		}
	}
}

// ---------------------------------------------------------------- setup
void resetPositions() {
	px = 9 * 256 + 128;
	py = 15 * 256 + 128;
	// face down the longest open corridor from the start cell (never a wall);
	// ties go to west, then east, north, south. Direction d is angle d * 64.
	const uint8_t PREF[4] = { 2, 0, 3, 1 };
	uint8_t bestRun = 0;
	pa = 128;
	for (uint8_t k = 0; k < 4; k++) {
		uint8_t d = PREF[k], run = 0;
		while (run < MW && maze.cellOpen(9 + DX[d] * (run + 1), 15 + DY[d] * (run + 1))) {
			run++;
		}
		if (run > bestRun) {
			bestRun = run;
			pa = d * 64;
		}
	}
	uint16_t delay = 60 - (level > 5 ? 50 : level * 10);
	for (uint8_t i = 0; i < NUM_GHOSTS; i++) {
		Ghost &g = ghosts[i];
		g.prog = 0;
		g.fright = 0;
		g.timer = (i) * (delay + 30);
		g.state = G_WAIT;
	}
	ghosts[0].cx = 9;
	ghosts[0].cy = 7;
	ghosts[0].dir = 2;
	ghosts[0].state = G_ACTIVE;
	ghosts[1].cx = 9;
	ghosts[1].cy = 9;
	ghosts[1].dir = 3;
	ghosts[2].cx = 8;
	ghosts[2].cy = 9;
	ghosts[2].dir = 0;
	ghosts[3].cx = 10;
	ghosts[3].cy = 9;
	ghosts[3].dir = 2;
	powerTimer = 0;
	modeTimer = 0;
	scatter = true;
}

void loadLevel() {
	wallStyle = level ? (level - 1) % 3 : STYLE_SMOOTH;   // smooth, brick, rock, repeat
	maze.load(level);
}

void newGame() {
	score = 0;
	lives = 3;
	level = 1;
	loadLevel();
	resetPositions();
	gameState = GameState::Ready;
	stateTimer = 60;
}

void saveHighScores() {
	EEPROM.update(EE_ADDR, EE_MAGIC);
	EEPROM.put(EE_ADDR + 1, highScores);
}

void setup() {

	arduboy.boot();
	arduboy.setFrameRate(30);
	arduboy.initRandomSeed();
	beep.begin();
	if (EEPROM.read(EE_ADDR) == EE_MAGIC) {
		EEPROM.get(EE_ADDR + 1, highScores);
	}
	else {
		for (uint8_t i = 0; i < NUM_HIGH; i++) {
			highScores[i] = { { '.', '.', '.' }, 0 };   // Font4x6 has no '-'
		}
	}
	loadLevel();
	resetPositions();

}

// ---------------------------------------------------------------- drawing
// OR a pattern into a vertical span of the view (inclusive), or clear it.
void span(int16_t x, int16_t y0, int16_t y1, uint8_t pat, bool clr = false) {

	if (x < 0 || x >= viewW) {
		return;
	}
	if (y0 < 0) {
		y0 = 0;
	}
	if (y1 > 63) {
		y1 = 63;
	}
	if (y0 > y1) {
		return;
	}
	uint8_t p0 = y0 >> 3, p1 = y1 >> 3;
	uint8_t *b = sbuf + p0 * 128 + x;
	for (uint8_t p = p0; p <= p1; p++, b += 128) {
		uint8_t m = 0xFF;
		if (p == p0) {
			m &= 0xFF << (y0 & 7);
		}
		if (p == p1) {
			m &= 0xFF >> (7 - (y1 & 7));
		}
		if (clr) {
			*b &= ~m;
		}
		else {
			*b |= m & pat;
		}
	}
}

inline uint8_t patChecker(uint8_t x) {
	return (x & 1) ? 0xAA : 0x55;
}
// Wall brightness 0..16 from projected height (h = WALLK / perp, so this
// needs no extra divide). ~solid within 1.3 cells, fading out by ~8 cells.
// Y-facing walls are darker so the two orientations read differently.
inline uint8_t wallLevel(uint16_t h, bool side) {
	int16_t lv = (int16_t)(h / 3) - 3;
	if (lv < 0) {
		lv = 0;
	}
	if (lv > 16) {
		lv = 16;
	}
	if (side) {
		lv = lv * 5 / 8;
	}
	return lv;
}

// ---- wall styles: they rotate per level (1 smooth, 2 brick, 3 rock, ...)

// smooth 0..13 noise used to roughen rock walls
const uint8_t NOISE[16] PROGMEM = { 3, 9, 5, 12, 7, 2, 10, 6, 13, 4, 8, 11, 1, 6, 9, 4 };

uint8_t noise(uint8_t i) {
	return pgm_read_byte(&NOISE[i & 15]);
}

// Brick: 4 courses (2 when far away) with staggered vertical joints.
// u is the position across the wall face (0..255 per cell); mortar is dark on
// bright walls and light on dim ones.
void brickCol(uint8_t col, int16_t y0, int16_t y1, uint16_t h, uint8_t u,
	uint16_t perp, uint8_t pat, bool dark) {
	span(col, y0, y1, pat);
	span(col, y0, y0, 0xFF);
	span(col, y1, y1, 0xFF);
	if (h < 12) {
		return;
	}
	uint8_t shift = h >= 28 ? 2 : 1, courses = 1 << shift;
	uint8_t jw = (perp >> 6) + 2; // about one pixel of texture at this distance
	int16_t prev = y0;
	for (uint8_t k = 0; k < courses; k++) {
		int16_t yb = y0 + (int16_t)((h * (k + 1)) >> shift);
		if (k < courses - 1) {
			span(col, yb, yb, 0xFF, dark); // bed joint
		}
		uint8_t off = (k & 1) ? 64 : 0; // stagger
		if (((u + off) & 127) < jw) {
			span(col, prev, yb, 0xFF, dark); // head joint
		}
		prev = yb;
	}
}

// Rock: jagged ceiling/floor edges plus irregular cracks splitting the face
// into uneven stone blocks. 'hs' seeds the noise so neighbouring cells join up.
void rockCol(uint8_t col, int16_t y0, int16_t y1, uint16_t h, uint8_t u,
	uint16_t perp, uint8_t pat, bool dark, uint8_t hs) {
	uint8_t i = (u >> 5) + hs, f = u & 31;
	uint8_t top = (noise(i) * (32 - f) + noise(i + 1) * f) >> 5;
	uint8_t bot = (noise(i + 5) * (32 - f) + noise(i + 6) * f) >> 5;
	int16_t t = y0 + (int16_t)((h * top) >> 6);
	int16_t b = y1 - (int16_t)((h * bot) >> 6);
	span(col, t, b, pat);
	span(col, t, t, 0xFF);
	span(col, b, b, 0xFF);
	if (h < 12) {
		return;
	}
	uint8_t seg = u >> 6;                               // 4 blocks across a cell
	int16_t cy = t + (int16_t)(((b - t) * (noise(seg * 3 + hs) + 2)) >> 4);
	span(col, cy, cy, 0xFF, dark);                      // horizontal crack
	uint8_t jw = (perp >> 6) + 2;
	if ((u & 63) < jw) {                                // vertical crack between blocks
		if (seg & 1) {
			span(col, cy, b, 0xFF, dark);
		}
		else {
			span(col, t, cy, 0xFF, dark);
		}
	}
}

void castWalls() {
	cdx = icos(pa);
	cdy = isin(pa);
	int16_t plX = (int16_t)((-(int32_t)cdy * 169) >> 8);
	int16_t plY = (int16_t)(((int32_t)cdx * 169) >> 8);
	int8_t mx0 = px >> 8, my0 = py >> 8;
	uint8_t fx = px & 255, fy = py & 255;

	// ray dir = dir + plane * (2*col - (viewW-1)) / 96, stepped incrementally in Q8.
	// The per-column step is fixed (matches FOCAL), so a wider view just sees more.
	int32_t stepX = (int32_t)plX * 16 / 3, stepY = (int32_t)plY * 16 / 3;
	int16_t half = (viewW - 1) * 8;
	int32_t accX = ((int32_t)cdx * 256) - (int32_t)plX * half / 3;
	int32_t accY = ((int32_t)cdy * 256) - (int32_t)plY * half / 3;

	for (uint8_t col = 0; col < viewW; col++, accX += stepX, accY += stepY) {
		int16_t rX = accX >> 8, rY = accY >> 8;
		uint16_t aX = abs(rX), aY = abs(rY);
		uint16_t ddX = aX > 255 ? pgm_read_word(&RECIP[aX >> 1]) >> 1 : pgm_read_word(&RECIP[aX]);
		uint16_t ddY = aY > 255 ? pgm_read_word(&RECIP[aY >> 1]) >> 1 : pgm_read_word(&RECIP[aY]);
		int8_t sX, sY;
		uint16_t sdX, sdY;
		if (rX < 0) {
			sX = -1;
			sdX = ((uint32_t)fx * ddX) >> 8;
		}
		else {
			sX = 1;
			sdX = ((uint32_t)(256 - fx) * ddX) >> 8;
		}
		if (rY < 0) {
			sY = -1;
			sdY = ((uint32_t)fy * ddY) >> 8;
		}
		else {
			sY = 1;
			sdY = ((uint32_t)(256 - fy) * ddY) >> 8;
		}

		int8_t mx = mx0, my = my0;
		uint8_t side = 0;
		for (uint8_t i = 0; i < 48; i++) {
			if (sdX < sdY) {
				sdX += ddX;
				mx += sX;
				side = 0;
			}
			else {
				sdY += ddY;
				my += sY;
				side = 1;
			}
			if (mx < 0) {
				mx += MW;
			}
			else if (mx >= MW) {
				mx -= MW;
			}
			if (my < 0 || my >= MH || (maze.cells[my][mx] & C_WALL)) {
				break;
			}
		}
		uint16_t perp = side == 0 ? sdX - ddX : sdY - ddY;
		if (perp < 16) {
			perp = 16;
		}
		zbuf[col] = perp;
		fkey[col] = side ? (0x80 | (sY > 0 ? 0x40 : 0) | my) : ((sX > 0 ? 0x40 : 0) | mx);

		uint16_t h = wallK / perp;
		if (h > 200) {
			h = 200;
		}
		int16_t y0 = 32 - (int16_t)(h >> 1), y1 = 32 + (int16_t)(h >> 1);

		uint8_t lv = wallLevel(h, side);
		uint8_t pat = pgm_read_byte(&DITHER[lv][col & 3]);   // smooth distance shading
		if (wallStyle == STYLE_SMOOTH) {
			span(col, y0, y1, pat);
			span(col, y0, y0, 0xFF);
			span(col, y1, y1, 0xFF);
		}
		else {
			// where along the wall face the ray hit (0..255 across one cell)
			uint8_t u = side == 0 ? (uint8_t)(py + (((int32_t)perp * rY) >> 8))
								  : (uint8_t)(px + (((int32_t)perp * rX) >> 8));
			if (wallStyle == STYLE_BRICK) {
				brickCol(col, y0, y1, h, u, perp, pat, lv >= 8);
			}
			else {
				rockCol(col, y0, y1, h, u, perp, pat, lv >= 8,
					side ? mx * 8 + my * 5 : my * 8 + mx * 5);
			}
		}
	}

	// vertical edges wherever the visible wall face changes
	for (uint8_t col = 1; col < viewW; col++) {
		if (fkey[col] != fkey[col - 1]) {
			uint8_t c = zbuf[col] < zbuf[col - 1] ? col : col - 1;
			uint16_t h = wallK / zbuf[c];
			if (h > 200) {
				h = 200;
			}
			// dark line on bright walls, light line on dim ones
			bool dark = wallLevel(h, fkey[c] & 0x80) >= 8;
			int16_t inset = wallStyle == STYLE_ROCK ? h / 5 : 0;   // stay inside jagged rock edges
			span(c, 32 - (int16_t)(h >> 1) + inset, 32 + (int16_t)(h >> 1) - inset, 0xFF, dark);
		}
	}
}

// Project a world point into the view. Returns false if behind / too far.
bool project(int16_t ox, int16_t oy, int16_t &sx, uint16_t &depth, int16_t &size) {
	int16_t dx = Maze::wrapDX(ox - px), dy = oy - py;
	int32_t d = ((int32_t)dx * cdx + (int32_t)dy * cdy) >> 8;
	if (d < 40 || d > 9 * 256) {
		return false;
	}
	int16_t lat = ((int32_t)dy * cdx - (int32_t)dx * cdy) >> 8;
	// off-screen if |lat|/d > (viewW/2)/72 (with margin for sprite width)
	if (abs(lat) * 3 > (int16_t)d * 3 + 128) {
		return false;
	}
	uint16_t q = ((uint16_t)(abs(lat) >> 2) * FOCAL) / ((uint16_t)d >> 2);  // fits in 16 bits
	int16_t mid = viewW / 2;
	sx = lat < 0 ? mid - (int16_t)q : mid + (int16_t)q;
	depth = d;
	size = wallK / (uint16_t)d;
	return true;
}

void drawPellets() {
	int8_t pcx = px >> 8, pcy = py >> 8;
	// walk cells far-to-near so nearer pellets' masks overlap farther ones
	int8_t stepX = cdx > 0 ? -1 : 1, stepY = cdy > 0 ? -1 : 1;
	for (int8_t j = -5; j <= 5; j++) {
		int8_t y = pcy - 5 * stepY + (j + 5) * stepY;
		if (y < 0 || y >= MH) {
			continue;
		}
		for (int8_t i = -5; i <= 5; i++) {
			int8_t x = pcx - 5 * stepX + (i + 5) * stepX;   // may run past the edge: wraps
			uint8_t c = maze.at(x, y);
			if (!(c & (C_PEL | C_POW))) {
				continue;
			}
			int16_t sx, size;
			uint16_t depth;
			if (!project(x * 256 + 128, y * 256 + 128, sx, depth, size)) {
				continue;
			}
			if (sx < 0 || sx >= viewW || zbuf[sx] <= depth) {
				continue;
			}
			int16_t sy = 32 + size / 5;
			// pick the sprite frame whose diameter best matches the distance
			if (c & C_POW) {
				int16_t f = size / 9 - 1;                 // diameter ~ size*2/9, frames step by 2px
				if (frame & 8) {
					f++; // pulse
				}
				if (f < 0) {
					f = 0;
				}
				if (f >= POWER_FRAMES) {
					f = POWER_FRAMES - 1;
				}
				Sprites::drawExternalMask(sx - 8, sy - 8, Images::Power,  Images::Power_Mask, f, f);
			}
			else {
				int16_t f = size / 11 - 1;                // diameter ~ size/11
				if (f < 0) {
					f = 0;
				}
				if (f >= PELLET_FRAMES) {
					f = PELLET_FRAMES - 1;
				}
				Sprites::drawExternalMask(sx - 4, sy - 4,  Images::Pellet,  Images::Pellet_Mask, f, f);
			}
		}
	}
}

// Half-height of a circle of radius r at horizontal offset a, updated
// incrementally from the previous value h (columns are walked in order, so
// this is amortised O(1) per column instead of O(r)). -1 = outside.
int16_t halfH(int16_t r2, int16_t a, int16_t h) {
	int16_t rr = r2 - a * a;   // r2 = r*r + r: the +r rounds off the 1px tip
	if (rr < 0) {
		return -1;
	}
	if (h < 0) {
		h = 0;
	}
	while ((h + 1) * (h + 1) <= rr) {
		h++;
	}
	while (h * h > rr) {
		h--;
	}
	return h;
}

void visPixel(int16_t x, int16_t y, uint16_t depth, uint8_t color) {
	if (x < 0 || x >= viewW || zbuf[x] <= depth) {
		return;
	}
	arduboy.drawPixel(x, y, color);
}

// Ghost: a floating bedsheet spook with a domed head, a rippling hem,
// hollow black eyes and an "oooh" mouth. 'away' = seen from behind: no face.
// 'seeThrough' = eye holes show highScoreBackdrop() inside a 1px black rim.
void drawGhost(uint8_t i, int16_t sx, uint16_t depth, int16_t size, bool away = false, int8_t yOff = 0,
	bool seeThrough = false) {
	Ghost &g = ghosts[i];
	int16_t r = size * 3 / 10;
	if (r < 1) {
		r = 1;
	}
	if (r > 150) {
		r = 150;
	}
	int16_t cy = 32 + yOff - r / 3 + ((isin(frame * 8 + i * 64) * (size >> 3)) >> 8);
	bool fright = g.fright;
	bool flash = fright && powerTimer < 60 && (frame & 4);
	int16_t amp = r / 5 + 1;
	int16_t hemBase = cy + r;
	int16_t prevBot = -1;
	int16_t r2 = r * r + r;
	int16_t h = 0, hn = 0;
	int16_t c0 = -r;
	if (sx + c0 < 0) {
		c0 = -sx; // skip columns left of the screen
	}
	if (c0 > r) {
		return;
	}
	// rippling hem: three scallops across the width, drifting over time
	int32_t angStep = 98304L / r;       // (384 / r) in Q8
	int32_t angAcc = c0 * angStep + ((int32_t)((frame << 3) + i * 40) << 8);

	for (int16_t c = c0; c <= r; c++, angAcc += angStep) {
		int16_t x = sx + c;
		if (x >= viewW) {
			break;
		}
		int16_t a = abs(c);
		h = halfH(r2, a, h);
		hn = halfH(r2, a + 1, hn);
		int16_t top = cy - h;
		int16_t bot = hemBase + ((isin((uint8_t)(angAcc >> 8)) * amp) >> 8);
		if (zbuf[x] <= depth) {
			prevBot = bot;
			continue;
		}

		span(x, top, bot, 0, true);
		// normal: solid white sheet with a dark rim so it stands out against
		// bright walls; frightened: see-through dither with a light rim
		bool rimDark = !fright;
		if (!fright) {
			span(x, top, bot, 0xFF);
		}
		else if (!flash) {
			span(x, top, bot, patChecker(x));
		}
		if (hn < 0) {
			span(x, top, bot, 0xFF, rimDark);                 // side edge
		}
		else {
			span(x, top, cy - hn, 0xFF, rimDark);                    // dome rim
		}
		int16_t pb = prevBot < 0 ? bot : prevBot;
		if (rimDark && pb > bot) {
			pb = bot; // keep the dark hem rim inside the sheet
		}
		span(x, pb < bot ? pb : bot, pb > bot ? pb : bot, 0xFF, rimDark); // hem rim
		prevBot = bot;
	}

	if (r < 3 || away) {
		return;
	}
	int16_t er = r / 6;
	if (er < 1) {
		er = 1;
	}
	for (int8_t s = -1; s <= 1; s += 2) {
		int16_t ex = sx + s * (r * 2 / 5), ey = cy - r / 5;
		if (ex < 0 || ex >= viewW || zbuf[ex] <= depth) {
			continue;
		}
		if (fright) {
			arduboy.fillCircle(ex, ey, er / 2, BLACK);
			arduboy.drawPixel(ex, ey, WHITE);
		}
		else if (er < 2) {
			// small/distant ghosts: scale the eyes down in steps so they don't
			// swamp the face
			if (r < 6) {
				arduboy.drawPixel(ex, ey, BLACK); // 1x1
			}
			else if (r < 9) {
				arduboy.fillRect(ex, ey, 1, 2, BLACK); // 1x2
			}
			else {
				arduboy.fillRect(ex - (s < 0 ? 1 : 0), ey - 1, 2, 3, BLACK); // 2x3
			}
		}
		else if (seeThrough) {
			// tall see-through eye holes: a black rim one pixel wider than the hole,
			// then the backdrop restored inside it
			int16_t ey2 = ey + er / 2 + 1, rr = er * er;
			arduboy.fillCircle(ex, ey, er + 1, BLACK);
			arduboy.fillCircle(ex, ey2, er + 1, BLACK);
			for (int16_t y = ey - er; y <= ey2 + er; y++) {
				for (int16_t x = ex - er; x <= ex + er; x++) {
					int16_t dx = x - ex, d1 = y - ey, d2 = y - ey2;
					if (dx * dx + d1 * d1 <= rr || dx * dx + d2 * d2 <= rr) {
						arduboy.drawPixel(x, y, highScoreBackdrop(x, y) ? WHITE : BLACK);
					}
				}
			}
		}
		else {
			// tall hollow eye holes
			arduboy.fillCircle(ex, ey, er, BLACK);
			arduboy.fillCircle(ex, ey + er / 2 + 1, er, BLACK);
		}
	}
	if (r >= 7) {
		int16_t my = cy + r / 3;
		if (fright) {
			int16_t step = r / 8;
			if (step < 1) {
				step = 1;
			}
			for (int16_t x = sx - r / 2; x <= sx + r / 2; x++) {
				visPixel(x, my + (((x - sx + r) / step) & 1), depth, WHITE);  // wobbly mouth
			}
		}
		else if (sx >= 0 && sx < viewW && zbuf[sx] > depth) {
			int16_t mr = r / 8;
			arduboy.fillCircle(sx, my, mr, BLACK);                          // "oooh"
			arduboy.fillCircle(sx, my + mr / 2, mr, BLACK);
		}
	}
}

void drawGhosts() {
	int16_t gsx[NUM_GHOSTS], gsz[NUM_GHOSTS];
	uint16_t gd[NUM_GHOSTS];
	uint8_t order[NUM_GHOSTS], n = 0;
	for (uint8_t i = 0; i < NUM_GHOSTS; i++) {
		if (project(ghosts[i].x(), ghosts[i].y(), gsx[i], gd[i], gsz[i])) {
			order[n++] = i;
		}
	}
	// far to near
	for (uint8_t a = 0; a < n; a++) {
		for (uint8_t b = a + 1; b < n; b++) {
			if (gd[order[b]] > gd[order[a]]) {
				uint8_t t = order[a];
				order[a] = order[b];
				order[b] = t;
			}
		}
	}
	for (uint8_t k = 0; k < n; k++) {
		uint8_t i = order[k];
		// moving away from the player (its heading points along the line of sight)
		Ghost &g = ghosts[i];
		int16_t dx = Maze::wrapDX(g.x() - px), dy = g.y() - py;
		bool away = DX[g.dir] * dx + DY[g.dir] * dy > 0;
		drawGhost(i, gsx[i], gd[i], gsz[i], away);
	}
}

// ---------------------------------------------------------------- map
// Draw the maze at 3px per cell into a window. (ox, oy) is the map pixel at
// the window's top-left corner.
void mapPix(int16_t sx0, int16_t sy0, uint8_t w, uint8_t h, int16_t x, int16_t y,
	uint8_t color = WHITE) {
	if (x < 0 || y < 0 || x >= w || y >= h) {
		return;
	}
	arduboy.drawPixel(sx0 + x, sy0 + y, color);
}

// 3x3 player arrows for the map, one per 45 degrees (bit n = column n,
// centre pixel = player). E is  .#. / .## / .#.
const uint8_t ARROW[8][3] PROGMEM = {
	{ 0x02, 0x06, 0x02 },  // E
	{ 0x00, 0x04, 0x06 },  // SE
	{ 0x00, 0x07, 0x02 },  // S
	{ 0x00, 0x01, 0x03 },  // SW
	{ 0x02, 0x03, 0x02 },  // W
	{ 0x03, 0x01, 0x00 },  // NW
	{ 0x02, 0x07, 0x00 },  // N
	{ 0x06, 0x04, 0x00 },  // NE
};

void drawMap(int16_t sx0, int16_t sy0, uint8_t w, uint8_t h, int16_t ox, int16_t oy) {
	bool blink = frame & 8;
	int16_t cyy = (oy + 30) / 3 - 10, syy = oy - cyy * 3;   // floor div / mod for negatives
	for (uint8_t j = 0; j < h; j++) {
		uint8_t *row = sbuf + ((sy0 + j) >> 3) * 128 + sx0;
		uint8_t bit = 1 << ((sy0 + j) & 7);
		if (cyy >= 0 && cyy < MH) {
			int16_t cxx = (ox + 30) / 3 - 10, sxx = ox - cxx * 3;
			uint8_t c = 0, edge = 0;
			for (uint8_t i = 0; i < w; i++) {
				if (cxx >= 0 && cxx < MW) {
					if (i == 0 || sxx == 0) {
						// entering a new cell: walls are drawn as outlines, lighting only
						// the 3x3 pixels that face an open neighbour on this pixel row
						// (bit0 = left column, bit1 = middle, bit2 = right)
						int8_t x = cxx, y = cyy;
						c = maze.at(x, y);                    // no wrap: past the side edges stays blank
						edge = 0;
						if (c & C_WALL) {
							bool L = maze.cellOpen(x - 1, y), R = maze.cellOpen(x + 1, y);
							bool A = false, AL = false, AR = false;   // the row above (top pixels) or below (bottom)
							if (syy != 1) {
								int8_t ny = syy == 0 ? y - 1 : y + 1;
								A = maze.cellOpen(x, ny);
								AL = maze.cellOpen(x - 1, ny);               // diagonals close inside corners
								AR = maze.cellOpen(x + 1, ny);
							}
							if (L || A || AL) {
								edge |= 1;
							}
							if (A) {
								edge |= 2;
							}
							if (R || A || AR) {
								edge |= 4;
							}
						}
					}
					bool on;
					if (c & C_WALL) {
						on = edge & (1 << sxx);
					}
					else if (c & C_PEL) {
						on = sxx == 1 && syy == 1;
					}
					else if (c & C_POW) {
						on = blink ? (sxx == 1 || syy == 1) : (sxx == 1 && syy == 1);
					}
					else {
						on = false;
					}
					if (on) {
						row[i] |= bit;
					}
				}
				if (++sxx == 3) {
					sxx = 0;
					cxx++;
				}
			}
		}
		if (++syy == 3) {
			syy = 0;
			cyy++;
		}
	}

	// ghosts
	for (uint8_t i = 0; i < NUM_GHOSTS; i++) {
		Ghost &g = ghosts[i];
		int16_t gwx = g.x();   // no wrap: a ghost across the side tunnel isn't shown on the near side
		int16_t gx = (((int32_t)gwx * 3) >> 8) - ox;
		int16_t gy = (((int32_t)g.y() * 3) >> 8) - oy;
		if (g.fright) {
			if (blink) {
				mapPix(sx0, sy0, w, h, gx, gy);
			}
		}
		else {
			// tiny ghost: domed top, body, ragged hem
			mapPix(sx0, sy0, w, h, gx, gy - 1);
			mapPix(sx0, sy0, w, h, gx - 1, gy);
			mapPix(sx0, sy0, w, h, gx, gy);
			mapPix(sx0, sy0, w, h, gx + 1, gy);
			mapPix(sx0, sy0, w, h, gx - 1, gy + 1);
			mapPix(sx0, sy0, w, h, gx + 1, gy + 1);
		}
	}

	// player: an arrow pointing the way you're facing, with a 1px black border
	// following its shape so it stays readable over wall outlines and pellets
	int16_t mx = (((int32_t)px * 3) >> 8) - ox;
	int16_t my = (((int32_t)py * 3) >> 8) - oy;
	const uint8_t *arrow = ARROW[(uint8_t)(pa + 16) >> 5];
	const int8_t BORDER = 1;
	for (int8_t r = 0; r < 3; r++) {                      // border: clear around each arrow pixel
		uint8_t bits = pgm_read_byte(&arrow[r]);
		for (int8_t c = 0; c < 3; c++) {
			if (!((bits >> c) & 1)) {
				continue;
			}
			for (int8_t j = -BORDER; j <= BORDER; j++) {
				for (int8_t i = -BORDER; i <= BORDER; i++) {
					mapPix(sx0, sy0, w, h, mx + c - 1 + i, my + r - 1 + j, BLACK);
				}
			}
		}
	}
	for (int8_t r = 0; r < 3; r++) {
		uint8_t bits = pgm_read_byte(&arrow[r]);
		for (int8_t c = 0; c < 3; c++) {
			if ((bits >> c) & 1) {
				mapPix(sx0, sy0, w, h, mx + c - 1, my + r - 1);
			}
		}
	}
}

void printNum(uint16_t v, uint8_t digits) {
	char buf[6];
	for (int8_t i = digits - 1; i >= 0; i--) {
		buf[i] = '0' + v % 10;
		v /= 10;
	}
	buf[digits] = 0;
	font4x6.print(buf);
}

void drawHud() {

	arduboy.fillRect(VIEW_W - 1, 0, 129 - VIEW_W, 64, BLACK);   // incl. a black gap column before the divider
	arduboy.drawFastVLine(VIEW_W, 0, 64, WHITE);
	// local map: 30x30 px window = 10x10 cells around the player
	int16_t ox = (((int32_t)px * 3) >> 8) - 15;
	int16_t oy = (((int32_t)py * 3) >> 8) - 15;
	drawMap(98, 0, 30, 30, ox, oy);
	arduboy.drawFastHLine(VIEW_W, 31, 128 - VIEW_W, WHITE);

	font4x6.setCursor(100, 34);   // 25px wide: centred in the 98..127 HUD
	printNum(score, 5);
	// lives: 5px icons 7px apart, centred under the score however many are left.
	// The score covers x 100..123 (centre 111.5, worked in half pixels as 223);
	// an odd number of icons has a whole-pixel centre, so it sits at 111.
	uint8_t n = lives < 4 ? lives : 4;
	int16_t cx0 = (223 - (n - 1) * 7) / 2;
	for (uint8_t i = 0; i < n; i++) {
		int16_t cx = cx0 + i * 7, cy = 47;
		arduboy.fillCircle(cx, cy, 2, WHITE);
		arduboy.drawPixel(cx + 2, cy, BLACK); // little chomp
		arduboy.drawPixel(cx + 1, cy, BLACK);
	}

}

void renderView() {
	castWalls();
	drawPellets();
	drawGhosts();
}

// Width in pixels of a Font4x6 string: letters advance 5px, spaces 3px.
uint8_t textWidth(const __FlashStringHelper *s) {
	const char *p = (const char *)s;
	uint8_t w = 0;
	for (char c; (c = pgm_read_byte(p++));) {
		w += c == ' ' ? 3 : 5;
	}
	return w ? w - 1 : 0;
}

// Text on a black box with BOX_PAD clear pixels on every side
// (Font4x6 glyphs occupy y+1 .. y+6).
#define BOX_PAD 3
void textBox(int16_t x, int16_t y, const __FlashStringHelper *s) {
	arduboy.fillRect(x - BOX_PAD, y + 1 - BOX_PAD, textWidth(s) + 2 * BOX_PAD, 6 + 2 * BOX_PAD, BLACK);
	font4x6.setCursor(x, y);
	font4x6.print(s);
}

void centerBox(int16_t y, const __FlashStringHelper *s) {
	textBox((viewW - textWidth(s)) / 2, y, s);
}

// ---------------------------------------------------------------- gameplay
// The player's collision box is almost the full corridor width (a cell is
// 256 units), so you always stay centred in the tunnel and can't drift into
// corners when moving at an angle.
#define PLAYER_R 127   // max: a cell is 256 wide, so 127 leaves no room to drift off-centre

bool blocked(int16_t x, int16_t y) {
	return maze.wallAt(x - PLAYER_R, y - PLAYER_R) || maze.wallAt(x + PLAYER_R, y - PLAYER_R) ||
		maze.wallAt(x - PLAYER_R, y + PLAYER_R) || maze.wallAt(x + PLAYER_R, y + PLAYER_R);
}

// Cornering assist: a move along one axis hit a wall. If the cell in that
// direction (from the cell we're in) is open, slide along the other axis
// toward the cell centre so we line up with the side passage.
// 'along' is the coordinate being blocked, 'across' the one we nudge.
void cornerAssist(int16_t &across, int8_t dirX, int8_t dirY, int16_t amount) {
	int8_t cx = px >> 8, cy = py >> 8;
	if (!maze.cellOpen(cx + dirX, cy + dirY)) {
		return;
	}
	int16_t d = (int16_t)((dirX ? cy : cx) * 256 + 128) - across;
	amount = abs(amount);
	if (d > amount) {
		d = amount;
	}
	else if (d < -amount) {
		d = -amount;
	}
	int16_t old = across;
	across += d;
	if (blocked(px, py)) {
		across = old;
	}
}

// Move along one axis; if blocked and 'assist' is set, line up with an
// opening ahead and retry. If still blocked, slide right up to the wall so
// the player ends exactly centred and can turn the corner.
void moveAxis(bool isX, int16_t m, bool assist) {
	if (!m) {
		return;
	}
	int16_t &p = isX ? px : py;
	int8_t s = m > 0 ? 1 : -1;
	if (!blocked(px + (isX ? m : 0), py + (isX ? 0 : m))) {
		p += m;
		return;
	}
	if (assist) {
		cornerAssist(isX ? py : px, isX ? s : 0, isX ? 0 : s, m);
		if (!blocked(px + (isX ? m : 0), py + (isX ? 0 : m))) {
			p += m;
			return;
		}
	}
	while (m != 0 && blocked(px + (isX ? m : 0), py + (isX ? 0 : m))) {
		m -= s;
	}
	p += m;
}

void wrapPlayer() {
	if (px < 0) {
		px += WORLD_W;
	}
	else if (px >= WORLD_W) {
		px -= WORLD_W;
	}
}

void tryMove(int16_t mx, int16_t my) {
	// Move along the axis we're mostly heading first (with cornering assist),
	// then the minor axis without it, so the two never fight at junctions.
	if (abs(mx) >= abs(my)) {
		moveAxis(true, mx, true);
		moveAxis(false, my, false);
	}
	else {
		moveAxis(false, my, true);
		moveAxis(true, mx, false);
	}
	wrapPlayer();
}

void updatePlayer() {
	const int16_t SPD = 22;
	bool strafe = arduboy.pressed(A_BUTTON);
	int16_t fx = (icos(pa) * SPD) >> 8, fy = (isin(pa) * SPD) >> 8;

	if (arduboy.pressed(LEFT_BUTTON)) {
		if (strafe) {
			tryMove(fy, -fx);
		}
		else {
			pa -= 5;
		}
	}
	if (arduboy.pressed(RIGHT_BUTTON)) {
		if (strafe) {
			tryMove(-fy, fx);
		}
		else {
			pa += 5;
		}
	}
	if (arduboy.pressed(UP_BUTTON)) {
		tryMove(fx, fy);
	}
	if (arduboy.pressed(DOWN_BUTTON)) {
		tryMove(-fx / 2, -fy / 2);
	}

	uint8_t cx = px >> 8, cy = py >> 8;
	uint8_t &c = maze.cells[cy][cx];
	if (c & C_PEL) {
		c &= ~C_PEL;
		score += 1;
		maze.pelletsLeft--;
		sfx((maze.pelletsLeft & 1) ? 660 : 880, 1);
	}
	else if (c & C_POW) {
		c &= ~C_POW;
		score += 5;
		maze.pelletsLeft--;
		uint16_t t = 240 - (level - 1) * 25;
		powerTimer = (level > 7) ? 80 : t;
		chain = 0;
		for (uint8_t i = 0; i < NUM_GHOSTS; i++) {
			Ghost &g = ghosts[i];
			if (g.state != G_WAIT) {
				if (!g.fright && g.state == G_ACTIVE) {
					g.reverse();
				}
				g.fright = 1;
			}
		}
		sfx(220, 6);
	}
}

void checkCollisions() {
	for (uint8_t i = 0; i < NUM_GHOSTS; i++) {
		Ghost &g = ghosts[i];
		int16_t dx = Maze::wrapDX(g.x() - px), dy = g.y() - py;
		if (abs(dx) < 150 && abs(dy) < 150) {
			if (g.fright) {
				score += 20 << chain;
				if (chain < 3) {
					chain++;
				}
				g.cx = 9;
				g.cy = 9;
				g.dir = 3;
				g.prog = 0;
				g.state = G_WAIT;
				g.timer = 75;
				g.fright = 0;
				sfx(1400, 5);
			}
			else if (g.state != G_WAIT) {
				gameState = GameState::Dying;
				stateTimer = 50;
				return;
			}
		}
	}
}

void updatePlay() {

	updatePlayer();

	// alternate between scattering to corners and hunting
	modeTimer++;
	if (scatter && modeTimer > 210) {
		scatter = false;
		modeTimer = 0;
	}
	else if (!scatter && modeTimer > 600) {
		scatter = true;
		modeTimer = 0;
	}

	if (powerTimer) {
		powerTimer--;
		if (!powerTimer) {
			for (uint8_t i = 0; i < NUM_GHOSTS; i++) {
				ghosts[i].fright = 0;
			}
		}
	}

	checkCollisions();
	if (gameState != GameState::Play) {
		return;
	}
	updateGhosts();
	checkCollisions();
	if (gameState != GameState::Play) {
		return;
	}

	if (maze.pelletsLeft == 0) {
		gameState = GameState::Clear;
		stateTimer = 75;
	}
}

// ---------------------------------------------------------------- main loop
void loop() {
	if (!arduboy.nextFrame()) {
		return;
	}
	arduboy.pollButtons();
	beep.timer();
	frame++;
	arduboy.clear();
	sbuf = arduboy.getBuffer();

	viewW = (gameState == GameState::Title || gameState == GameState::HighScore) ? WIDTH : VIEW_W;   // title / high scores: full screen
	wallK = gameState == GameState::Title ? WALLK / 2 : WALLK;   // title: walls at half height

	switch (gameState) {

		case GameState::SplashScreen:
			splashScreen();
			break;
			
		case GameState::Title:

			// slow spin demo behind the title, from the junction at (4,13): every
			// direction there looks down a corridor, so no long flat wall fills the view
			px = 4 * 256 + 128;
			py = 13 * 256 + 128;
			pa = frame;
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
			break;

		case GameState::Ready:

			renderView();
			drawHud();
			arduboy.fillRect(22, 18, 52, 22, BLACK);
			font4x6.setCursor(level < 10 ? 32 : 30, 21);   // centred in the 96px view
			font4x6.print(F("LEVEL "));
			font4x6.print(level);
			font4x6.setCursor(33, 30);
			font4x6.print(F("READY!"));
			if (!--stateTimer) {
				gameState = GameState::Play;
			}
			break;

		case GameState::Play:

			#if DEBUG_CLEAR_LEVEL
				if (arduboy.pressed(A_BUTTON) && arduboy.justPressed(B_BUTTON)) {
					// eat every pellet and power orb, then clear the level as updatePlay() would
					for (uint8_t y = 0; y < MH; y++) {
						for (uint8_t x = 0; x < MW; x++) {
							maze.cells[y][x] &= ~(C_PEL | C_POW);
						}
					}
					maze.pelletsLeft = 0;
					gameState = GameState::Clear;
					stateTimer = 75;
					break;
				}
			#endif
			#if DEBUG_END_GAME
				if (arduboy.justPressed(B_BUTTON)) {
					// as if all lives were lost: straight to the high score table
					lives = 0;
					enterHighScores();
					break;
				}
			#endif

			updatePlay();
			renderView();
			if (arduboy.pressed(B_BUTTON)) {
				// full maze map overlay (57x63)
				arduboy.fillRect(17, 0, 61, 64, BLACK);
				drawMap(19, 0, MW * 3, MH * 3, 0, 0);
			}
			drawHud();
			break;

		case GameState::Dying:

			pa += 9; // spin out
			renderView();
			drawHud();
			centerBox(28, F("CAUGHT!"));   // steady while the view spins (blinking it every 2 frames just flickered)
			sfx(200 + stateTimer * 16, 1);
			if (!--stateTimer) {
				if (--lives == 0) {
					gameState = GameState::Over;
				}
				else {
					resetPositions();
					gameState = GameState::Ready;
					stateTimer = 45;
				}
			}
			break;

		case GameState::Clear:

			renderView();
			drawHud();
			if (frame & 4) {
				centerBox(28, F("ALL CLEAR!"));
			}
			if ((stateTimer & 7) == 0) {
				sfx(400 + (75 - stateTimer) * 12, 3);
			}
			if (!--stateTimer) {
				level++;
				loadLevel();
				resetPositions();
				gameState = GameState::Ready;
				stateTimer = 45;
			}
			break;

		case GameState::Over:

			renderView();
			drawHud();
			centerBox(18, F("GAME OVER"));
			centerBox(36, F("PRESS A"));
			if (arduboy.justPressed(A_BUTTON)) {
				enterHighScores();
			}
			break;

		case GameState::HighScore:

			highScore();
			break;

	}

	arduboy.display(true);
}
