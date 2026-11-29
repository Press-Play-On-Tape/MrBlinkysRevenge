#include "src/utils/Arduboy2Ext.h"


// OR a pattern into a vertical span of the view (inclusive), or clear it ..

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
	uint8_t p0 = y0 >> 3;
	uint8_t p1 = y1 >> 3;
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


// Wall brightness 0..16 from projected height (h = Constants::WallProjectionScale / perp, so this
// needs no extra divide). ~solid within 1.3 cells, fading out by ~8 cells.
// Y-facing walls are darker so the two orientations read differently.

inline uint8_t wallLevel(uint16_t h, bool side) {

	int16_t lv = (int16_t)(h / 3) - 3;

	if (lv < 0) 		{ lv = 0; }
	if (lv > 16) 		{ lv = 16; }
	if (side) 			{ lv = lv * 5 / 8; }

	return lv;
}


uint8_t noise(uint8_t i) {
	return pgm_read_byte(&Constants::RockWall_Noise[i & 15]);
}


// Brick: 4 courses (2 when far away) with staggered vertical joints.
// u is the position across the wall face (0..255 per cell); mortar is dark on
// bright walls and light on dim ones.

void brickCol(uint8_t col, int16_t y0, int16_t y1, uint16_t h, uint8_t u, uint16_t perp, uint8_t pat, bool dark) {

	span(col, y0, y1, pat);
	span(col, y0, y0, 0xFF);
	span(col, y1, y1, 0xFF);

	if (h < 12) {
		return;
	}

	uint8_t shift = h >= 28 ? 2 : 1;
	uint8_t courses = 1 << shift;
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
// into uneven stone blocks. 'hs' seeds the noise so neighbouring cells join up ..

void rockCol(uint8_t col, int16_t y0, int16_t y1, uint16_t h, uint8_t u, uint16_t perp, uint8_t pat, bool dark, uint8_t hs) {

	uint8_t i = (u >> 5) + hs;
	uint8_t f = u & 31;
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

	camera.x = icos(game.player.angle);
	camera.y = isin(game.player.angle);

	int16_t plX = (int16_t)((-(int32_t)camera.y * 169) >> 8);
	int16_t plY = (int16_t)(((int32_t)camera.x * 169) >> 8);
	int8_t mx0 = game.player.x >> 8;
	int8_t my0 = game.player.y >> 8;
	uint8_t fx = game.player.x & 255;
	uint8_t fy = game.player.y & 255;

	// ray dir = dir + plane * (2*col - (viewW-1)) / 96, stepped incrementally in Q8.
	// The per-column step is fixed (matches Constants::FocalLength), so a wider view just sees more.
	int32_t stepX = (int32_t)plX * 16 / 3;
	int32_t stepY = (int32_t)plY * 16 / 3;
	int16_t half = (viewW - 1) * 8;
	int32_t accX = ((int32_t)camera.x * 256) - (int32_t)plX * half / 3;
	int32_t accY = ((int32_t)camera.y * 256) - (int32_t)plY * half / 3;

	for (uint8_t col = 0; col < viewW; col++, accX += stepX, accY += stepY) {

		int16_t rX = accX >> 8;
		int16_t rY = accY >> 8;
		uint16_t aX = abs(rX);
		uint16_t aY = abs(rY);
		uint16_t ddX = aX > 255 ? pgm_read_word(&LookupTables::Reciprocal[aX >> 1]) >> 1 : pgm_read_word(&LookupTables::Reciprocal[aX]);
		uint16_t ddY = aY > 255 ? pgm_read_word(&LookupTables::Reciprocal[aY >> 1]) >> 1 : pgm_read_word(&LookupTables::Reciprocal[aY]);
		int8_t sX;
		int8_t sY;
		uint16_t sdX;
		uint16_t sdY;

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

		int8_t mx = mx0;
		int8_t my = my0;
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
				mx += Constants::MazeWidth;
			}
			else if (mx >= Constants::MazeWidth) {
				mx -= Constants::MazeWidth;
			}
			if (my < 0 || my >= Constants::MazeHeight || (game.maze.cells[my][mx] & Constants::CellWall)) {
				break;
			}

		}

		uint16_t perp = side == 0 ? sdX - ddX : sdY - ddY;
		if (perp < 16) perp = 16;

		zbuf[col] = perp;
		fkey[col] = side ? (0x80 | (sY > 0 ? 0x40 : 0) | my) : ((sX > 0 ? 0x40 : 0) | mx);

		uint16_t h = wallK / perp;
		if (h > 200) h = 200;

		int16_t y0 = 32 - (int16_t)(h >> 1);
		int16_t y1 = 32 + (int16_t)(h >> 1);

		uint8_t lv = wallLevel(h, side);
		uint8_t pat = pgm_read_byte(&LookupTables::Dither[lv][col & 3]);   // smooth distance shading

		if (game.wallStyle == STYLE_SMOOTH) {
			span(col, y0, y1, pat);
			span(col, y0, y0, 0xFF);
			span(col, y1, y1, 0xFF);
		}
		else {
			// where along the wall face the ray hit (0..255 across one cell)
			uint8_t u = side == 0 ? (uint8_t)(game.player.y + (((int32_t)perp * rY) >> 8))
								  : (uint8_t)(game.player.x + (((int32_t)perp * rX) >> 8));
			if (game.wallStyle == STYLE_BRICK) {
				brickCol(col, y0, y1, h, u, perp, pat, lv >= 8);
			}
			else {
				rockCol(col, y0, y1, h, u, perp, pat, lv >= 8,
					side ? mx * 8 + my * 5 : my * 8 + mx * 5);
			}

		}

	}

	// Vertical edges wherever the visible wall face changes ..

	for (uint8_t col = 1; col < viewW; col++) {

		if (fkey[col] != fkey[col - 1]) {

			uint8_t c = zbuf[col] < zbuf[col - 1] ? col : col - 1;
			uint16_t h = wallK / zbuf[c];

			if (h > 200) {
				h = 200;
			}

			// dark line on bright walls, light line on dim ones
			bool dark = wallLevel(h, fkey[c] & 0x80) >= 8;
			int16_t inset = game.wallStyle == STYLE_ROCK ? h / 5 : 0;   // stay inside jagged rock edges
			span(c, 32 - (int16_t)(h >> 1) + inset, 32 + (int16_t)(h >> 1) - inset, 0xFF, dark);
		}

	}

}


// Project a world point into the view. Returns false if behind / too far ..

bool project(Point world, int16_t &sx, uint16_t &depth, int16_t &size) {

	int16_t dx = Maze::wrapDX(world.x - game.player.x);
	int16_t dy = world.y - game.player.y;
	int32_t d = ((int32_t)dx * camera.x + (int32_t)dy * camera.y) >> 8;

	if (d < 40 || d > 9 * 256) return false;

	int16_t lat = ((int32_t)dy * camera.x - (int32_t)dx * camera.y) >> 8;
	
	
	// Off-screen if |lat|/d > (viewW/2)/72 (with margin for sprite width) ..

	if (abs(lat) * 3 > (int16_t)d * 3 + 128) return false;

	uint16_t q = ((uint16_t)(abs(lat) >> 2) * Constants::FocalLength) / ((uint16_t)d >> 2);  // fits in 16 bits
	int16_t mid = viewW / 2;

	sx = lat < 0 ? mid - (int16_t)q : mid + (int16_t)q;
	depth = d;
	size = wallK / (uint16_t)d;

	return true;

}

void drawPellets() {

	// walk cells far-to-near so nearer pellets' masks overlap farther ones

	int8_t pcx = game.player.x >> 8;
	int8_t pcy = game.player.y >> 8;
	int8_t stepX = camera.x > 0 ? -1 : 1;
	int8_t stepY = camera.y > 0 ? -1 : 1;

	for (int8_t j = -5; j <= 5; j++) {

		int8_t y = pcy - 5 * stepY + (j + 5) * stepY;

		if (y < 0 || y >= Constants::MazeHeight) {
			continue;
		}
		for (int8_t i = -5; i <= 5; i++) {

			int8_t x = pcx - 5 * stepX + (i + 5) * stepX;   // may run past the edge: wraps
			uint8_t c = game.maze.at(x, y);

			if (!(c & (Constants::CellPellet | Constants::CellPower))) {
				continue;
			}

			int16_t sx;
			int16_t size;
			uint16_t depth;

			if (!project(Point(x * 256 + 128, y * 256 + 128), sx, depth, size)) 	{ continue; }
			if (sx < 0 || sx >= viewW || zbuf[sx] <= depth) 				{ continue; }

			int16_t sy = 32 + size / 5;

			// pick the sprite frame whose diameter best matches the distance ..

			if (c & Constants::CellPower) {

				int16_t f = size / 9 - 1;                 // diameter ~ size*2/9, frames step by 2px
				
				if (arduboy.frameCount & 8) 			{ f++; } // pulse
				if (f < 0) 								{ f = 0; }
				if (f >= Constants::PowerFrames) 		{ f = Constants::PowerFrames - 1; }

				if (f < Constants::PowerLargeFrom) {
					Sprites::drawExternalMask(sx - 8, sy - 8, Images::Power, Images::Power_Mask, f, f);
				}
				else {   // a frame 2px bigger, so the border fits: centred 1px further right and down
					f -= Constants::PowerLargeFrom;
					Sprites::drawExternalMask(sx - 9, sy - 9, Images::PowerLarge, Images::PowerLarge_Mask, f, f);
				}

			}
			else {

				int16_t f = size / 11 - 1;                // diameter ~ size/11
				
				if (f < 0) 								{ f = 0;}
				if (f >= Constants::PelletFrames) 		{ f = Constants::PelletFrames - 1; }

				if (f < Constants::PelletLargeFrom) {
					Sprites::drawExternalMask(sx - 4, sy - 4, Images::Pellet, Images::Pellet_Mask, f, f);
				}
				else {   // a frame 2px bigger, so the border fits: centred 1px further right and down
					f -= Constants::PelletLargeFrom;
					Sprites::drawExternalMask(sx - 5, sy - 5, Images::PelletLarge, Images::PelletLarge_Mask, f, f);
				}

			}

		}

	}

}

// Half-height of a circle of radius r at horizontal offset a, updated
// incrementally from the previous value h (columns are walked in order, so
// this is amortised O(1) per column instead of O(r)). -1 = outside.
int16_t halfH(int16_t r2, int16_t a, int16_t h) {

	int16_t rr = r2 - a * a;   // r2 = r*r + r: the +r rounds off the 1px tip

	if (rr < 0) 				{ return -1; }
	if (h < 0) 					{ h = 0; }

	while ((h + 1) * (h + 1) <= rr) {
		h++;
	}

	while (h * h > rr) {
		h--;
	}

	return h;

}

void drawVisiblePixel(int16_t x, int16_t y, uint16_t depth, uint8_t color) {

	if (x < 0 || x >= viewW || zbuf[x] <= depth) {
		return;
	}

	arduboy.drawPixel(x, y, color);

}


// Redner a ghost ..

void drawGhost(uint8_t i, int16_t renderXPos, uint16_t depth, int16_t size, bool away, int8_t yOff, bool seeThrough) {   // defaults are on the declaration in MrBlinkysRevenge.ino

	Ghost &g = game.ghosts[i];
	int16_t r = size * 3 / 10;

	if (r < 1) 						{ r = 1; }
	if (r > 150) 					{ r = 150; }

	int16_t cy = 32 + yOff - r / 3 + ((isin(arduboy.frameCount * 8 + i * 64) * (size >> 3)) >> 8);
	bool fright = g.fright;
	bool flash = fright && game.powerTimer < 60 && (arduboy.frameCount & 4);
	int16_t amp = r / 5 + 1;
	int16_t hemBase = cy + r;
	int16_t prevBot = -1;
	int16_t r2 = r * r + r;
	int16_t h = 0;
	int16_t hn = 0;
	int16_t c0 = -r;

	if (renderXPos + c0 < 0) 		{ c0 = -renderXPos; } // skip columns left of the screen
	if (c0 > r) 					{ return; }


	// Rippling hem: three scallops across the width, drifting over time ..

	int32_t angStep = 98304L / r;       // (384 / r) in Q8
	int32_t angAcc = c0 * angStep + ((int32_t)((arduboy.frameCount << 3) + i * 40) << 8);

	for (int16_t c = c0; c <= r; c++, angAcc += angStep) {

		int16_t x = renderXPos + c;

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

		if (!fright) 				{ span(x, top, bot, 0xFF); }
		else if (!flash) 			{ span(x, top, bot, patChecker(x)); }

		if (hn < 0) 				{ span(x, top, bot, 0xFF, rimDark); }                // side edge
		else 						{ span(x, top, cy - hn, 0xFF, rimDark); }            // dome rim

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

		int16_t ex = renderXPos + s * (r * 2 / 5);
		int16_t ey = cy - r / 5;

		if (ex < 0 || ex >= viewW || zbuf[ex] <= depth) {
			continue;
		}

		if (fright) {
			arduboy.fillCircle(ex, ey, er / 2, BLACK);
			arduboy.drawPixel(ex, ey, WHITE);
		}

		else if (er < 2) {

			// Small/distant ghosts: scale the eyes down in steps so they don't swamp the face ..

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

			// Tall see-through eye holes: a black rim one pixel wider than the hole, then the background restored inside it ..
			
			int16_t ey2 = ey + er / 2 + 1;
			int16_t rr = er * er;
			arduboy.fillCircle(ex, ey, er + 1, BLACK);
			arduboy.fillCircle(ex, ey2, er + 1, BLACK);

			for (int16_t y = ey - er; y <= ey2 + er; y++) {

				for (int16_t x = ex - er; x <= ex + er; x++) {

					int16_t dx = x - ex;
					int16_t d1 = y - ey;
					int16_t d2 = y - ey2;
					if (dx * dx + d1 * d1 <= rr || dx * dx + d2 * d2 <= rr) {
						arduboy.drawPixel(x, y, highScoreBackdrop(x, y) ? WHITE : BLACK);
					}

				}

			}

		}
		else {

			// Tall hollow eye holes ..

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

			for (int16_t x = renderXPos - r / 2; x <= renderXPos + r / 2; x++) {
				drawVisiblePixel(x, my + (((x - renderXPos + r) / step) & 1), depth, WHITE);  // wobbly mouth
			}

		}
		else if (renderXPos >= 0 && renderXPos < viewW && zbuf[renderXPos] > depth) {

			int16_t mr = r / 8;
			arduboy.fillCircle(renderXPos, my, mr, BLACK);                          
			arduboy.fillCircle(renderXPos, my + mr / 2, mr, BLACK);

		}

	}

}

void drawGhosts() {

	int16_t gsx[Constants::NumberGhosts];
	int16_t gsz[Constants::NumberGhosts];
	uint16_t gd[Constants::NumberGhosts];
	uint8_t order[Constants::NumberGhosts];
	uint8_t n = 0;


	// Build an array of ghosts that need to be rendered ..

	for (uint8_t i = 0; i < Constants::NumberGhosts; i++) {

		if (project(game.ghosts[i].position(), gsx[i], gd[i], gsz[i])) {
			order[n++] = i;
		}

	}


	// Sort the array from furtherest to closest ..

	for (uint8_t a = 0; a < n; a++) {
		for (uint8_t b = a + 1; b < n; b++) {
			if (gd[order[b]] > gd[order[a]]) {
				uint8_t t = order[a];
				order[a] = order[b];
				order[b] = t;
			}
		}
	}


	// Render far to near so forward ones overlap background ones ..

	for (uint8_t k = 0; k < n; k++) {

		uint8_t i = order[k];
		// moving away from the player (its heading points along the line of sight)
		Ghost &g = game.ghosts[i];
		Point pos = g.position();
		int16_t dx = Maze::wrapDX(pos.x - game.player.x);
		int16_t dy = pos.y - game.player.y;
		bool away = DX[g.dir] * dx + DY[g.dir] * dy > 0;
		if (game.gameState == GameState::Dying && i == caughtBy) {
			away = false;   // the ghost that caught you turns to look at you
		}
		
		drawGhost(i, gsx[i], gd[i], gsz[i], away);

	}

}


void mapPix(const Rect &window, int16_t x, int16_t y, uint8_t color = WHITE) {
	
	if (x < 0 || y < 0 || x >= window.width || y >= window.height) {
		return;
	}

	arduboy.drawPixel(window.x + x, window.y + y, color);

}


// Draw the maze at 3px per cell into a window. offset is the map pixel at
// the window's top-left corner ..

void drawMap(Rect window, Point offset) {

	bool blink = arduboy.frameCount & 8;

	int16_t cyy = (offset.y + 30) / 3 - 10;   // floor div / mod for negatives
	int16_t syy = offset.y - cyy * 3;
	
	for (uint8_t y = 0; y < window.height; y++) {

		uint8_t *row = sbuf + ((window.y + y) >> 3) * 128 + window.x;
		uint8_t bit = 1 << ((window.y + y) & 7);

		if (cyy >= 0 && cyy < Constants::MazeHeight) {

			int16_t cxx = (offset.x + 30) / 3 - 10;
			int16_t sxx = offset.x - cxx * 3;
			uint8_t c = 0;
			uint8_t edge = 0;
		
			for (uint8_t x = 0; x < window.width; x++) {
		
				if (cxx >= 0 && cxx < Constants::MazeWidth) {

					if (x == 0 || sxx == 0) {
						// entering a new cell: walls are drawn as outlines, lighting only
						// the 3x3 pixels that face an open neighbour on this pixel row
						// (bit0 = left column, bit1 = middle, bit2 = right)
						int8_t cellX = cxx;
						int8_t cellY = cyy;
						c = game.maze.at(cellX, cellY);                    // no wrap: past the side edges stays blank
						edge = 0;

						if (c & Constants::CellWall) {

							bool leftOpen = game.maze.cellOpen(cellX - 1, cellY);
							bool rightOpen = game.maze.cellOpen(cellX + 1, cellY);
							bool vertOpen = false;   // the cell above (top pixel row) or below (bottom), and its diagonals
							bool diagLeftOpen = false;
							bool diagRightOpen = false;
							
							if (syy != 1) {
								int8_t ny = syy == 0 ? cellY - 1 : cellY + 1;
								vertOpen = game.maze.cellOpen(cellX, ny);
								diagLeftOpen = game.maze.cellOpen(cellX - 1, ny);               // diagonals close inside corners
								diagRightOpen = game.maze.cellOpen(cellX + 1, ny);
							}

							if (leftOpen || vertOpen || diagLeftOpen) {
								edge |= 1;
							}

							if (vertOpen) {
								edge |= 2;
							}

							if (rightOpen || vertOpen || diagRightOpen) {
								edge |= 4;
							}

						}

					}

					bool on;

					if (c & Constants::CellWall) 			{ on = edge & (1 << sxx); }
					else if (c & Constants::CellPellet) 	{ on = sxx == 1 && syy == 1; }
					else if (c & Constants::CellPower) 		{ on = blink ? (sxx == 1 || syy == 1) : (sxx == 1 && syy == 1); }
					else 									{ on = false; }

					if (on) {
						row[x] |= bit;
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

	// Draw Ghosts ..

	for (uint8_t i = 0; i < Constants::NumberGhosts; i++) {

		Ghost &g = game.ghosts[i];
		Point pos = g.position();   // no wrap: a ghost across the side tunnel isn't shown on the near side
		int16_t ghostX = (((int32_t)pos.x * 3) >> 8) - offset.x;   // in the window
		int16_t ghostY = (((int32_t)pos.y * 3) >> 8) - offset.y;

		if (g.fright) {
		
			if (blink) {
				mapPix(window, ghostX, ghostY);
			}
		
		}
		else {
		
			// tiny ghost: domed top, body, ragged hem
			mapPix(window, ghostX, ghostY - 1);
			mapPix(window, ghostX - 1, ghostY);
			mapPix(window, ghostX, ghostY);
			mapPix(window, ghostX + 1, ghostY);
			mapPix(window, ghostX - 1, ghostY + 1);
			mapPix(window, ghostX + 1, ghostY + 1);
		
		}
	
	}

	// Draw player: an arrow pointing the way you're facing ..

	int16_t playerX = (((int32_t)game.player.x * 3) >> 8) - offset.x;   // in the window
	int16_t playerY = (((int32_t)game.player.y * 3) >> 8) - offset.y;
	uint8_t frame = (uint8_t)(game.player.angle + 16) >> 5;
	Sprites::drawExternalMask(window.x + playerX - 2, window.y + playerY - 2, Images::Arrows, Images::Arrows_Mask, frame, frame);  

}


// Print a numeric of length digits (zero pad) ..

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

	arduboy.fillRect(Constants::WidthOf3DView - 1, 0, 129 - Constants::WidthOf3DView, 64, BLACK);   // incl. a black gap column before the divider
	arduboy.drawFastVLine(Constants::WidthOf3DView, 0, 64, WHITE);
	// local map: 30x30 px window = 10x10 cells around the player
	Point offset(((game.player.x * 3) >> 8) - 15, ((game.player.y * 3) >> 8) - 15);   // fits 16 bits: the maze is under 22 cells
	drawMap(Rect(98, 0, 30, 30), offset);
	arduboy.drawFastHLine(Constants::WidthOf3DView, 31, 128 - Constants::WidthOf3DView, WHITE);

	font4x6.setCursor(100, 34);   // 25px wide: centred in the 98..127 HUD
	printNum(game.score, 5);
	// lives: 5px icons 7px apart, centred under the score however many are left.
	// The score covers x 100..123 (centre 111.5, worked in half pixels as 223);
	// an odd number of icons has a whole-pixel centre, so it sits at 111.
	uint8_t n = game.lives < 4 ? game.lives : 4;
	int16_t cx0 = (223 - (n - 1) * 7) / 2;
	for (uint8_t i = 0; i < n; i++) {
		int16_t cx = cx0 + i * 7;
		int16_t cy = 47;
		arduboy.fillCircle(cx, cy, 2, WHITE);
		arduboy.drawPixel(cx + 2, cy, BLACK); // little chomp
		arduboy.drawPixel(cx + 1, cy, BLACK);
	}

	// power left after a power orb: a bar under the lives, lined up with the score
	// (x 100..123), emptying as the fright wears off and gone once it ends. The fill
	// sits inside a 1px black gap, and blinks with the ghosts when they're about to recover.
	if (game.powerTimer) {
		arduboy.drawRect(100, 54, 24, 8, WHITE);
		uint8_t fill = game.powerTimer * 19 / game.powerDuration() + 1;   // 1..20: inside the gap when full (fits 16 bits: 240 * 19)
		if (game.powerTimer >= 60 || !(arduboy.frameCount & 4)) {      // off on the frames the ghosts flash off
			arduboy.fillRect(102, 56, fill, 4, WHITE);
		}
	}

}


// Eating a power orb: the 3D view flashes white for 2 frames, then 16 sparks
// fly out from the middle, each a 2x2 dot with a black edge so it shows against the walls ..

void drawPowerBurst() {

	if (game.powerBurst > Constants::PowerBurstFrames - 2) {
		arduboy.fillRect(0, 0, Constants::WidthOf3DView, HEIGHT, WHITE);
		return;
	}

	uint8_t r = (Constants::PowerBurstFrames - 1 - game.powerBurst) * 6;   // 6 .. 60, past the view's corners

	for (uint8_t a = 0; a < 16; a++) {
		int16_t x = Constants::WidthOf3DView / 2 + ((icos(a * 16) * r) >> 8);
		int16_t y = 32 + ((isin(a * 16) * r) >> 8);
		arduboy.fillRect(x - 2, y - 2, 4, 4, BLACK);
		arduboy.fillRect(x - 1, y - 1, 2, 2, WHITE);
	}

}


// Warning arrows for ghosts close by but out of sight: on the left or right edge
// of the view, or at the bottom for one behind you. They blink while the ghost is
// a few cells off, and stay lit once it's close. Frightened ghosts don't count ..

void drawGhostWarnings() {

	uint8_t sides = 0;   // bit 0 left, bit 1 right, bit 2 behind

	for (uint8_t i = 0; i < Constants::NumberGhosts; i++) {

		Ghost &g = game.ghosts[i];

		if (g.fright || g.state == GhostStates::Wait) {
			continue;
		}

		Point pos = g.position();
		int16_t dx = Maze::wrapDX(pos.x - game.player.x);
		int16_t dy = pos.y - game.player.y;
		uint16_t far = abs(dx) + abs(dy);   // cells across plus cells down

		if (far >= Constants::GhostWarning_Range * 256) {
			continue;
		}

		if (far >= Constants::GhostWarning_Solid * 256 && (arduboy.frameCount & 8)) {
			continue;   // blinking off
		}

		int8_t rel = angleTo(dx >> 3, dy >> 3) - game.player.angle;   // + is to the right

		if (rel > 96 || rel < -96) {
			sides |= 4;   // within 45 degrees of straight behind
		}
		else if (rel < -24) {
			sides |= 1;   // outside the view (it's about 34 degrees either side)
		}
		else if (rel > 24) {
			sides |= 2;
		}

	}

	// Each arrow sits one pixel in from the edge of the view ..

	if (sides & 1) {
		Sprites::drawExternalMask(1, 25, Images::WarningSide, Images::WarningSide_Mask, 0, 0);
	}

	if (sides & 2) {
		Sprites::drawExternalMask(Constants::WidthOf3DView - 8, 25, Images::WarningSide, Images::WarningSide_Mask, 1, 1);
	}

	if (sides & 4) {
		Sprites::drawExternalMask(41, 56, Images::WarningBehind, Images::WarningBehind_Mask, 0, 0);
	}

}

void renderView() {
	castWalls();
	drawPellets();
	drawGhosts();
}


// ---------------------------------------------------------------- text
// Width in pixels of a Font4x6 string: letters advance 5px, spaces 3px.
uint8_t textWidth(const __FlashStringHelper *s) {
	const char *p = (const char *)s;
	uint8_t w = 0;
	for (char c; (c = pgm_read_byte(p++));) {
		w += c == ' ' ? 3 : 5;
	}
	return w ? w - 1 : 0;
}

// Text on a black box with 3 clear pixels on every side
// (Font4x6 glyphs occupy y+1 .. y+6).

void textBox(int16_t x, int16_t y, const __FlashStringHelper *s) {
	arduboy.fillRect(x - 3, y + 1 - 3, textWidth(s) + 2 * 3, 6 + 2 * 3, BLACK);
	font4x6.setCursor(x, y);
	font4x6.print(s);
}

void centerBox(int16_t y, const __FlashStringHelper *s) {
	textBox((viewW - textWidth(s)) / 2, y, s);
}
