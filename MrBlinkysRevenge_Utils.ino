#include "src/utils/Arduboy2Ext.h"

// ---------------------------------------------------------------- math
int16_t isin(uint8_t a) {
	uint8_t i = a & 127;
	if (i > 64) {
		i = 128 - i;
	}
	int16_t v = pgm_read_byte(&SIN_T[i]);
	return (a & 128) ? -v : v;
}

int16_t icos(uint8_t a) {
	return isin(a + 64);
}

// ---------------------------------------------------------------- sound
void sfx(uint16_t hz, uint8_t dur) {

	if (arduboy.audio.enabled()) {
		beep.tone(BeepPin1::freq(hz), dur);
	}
	
}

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

// Pick the next direction at a cell centre: never reverse unless forced.
uint8_t chooseDir(uint8_t i) {
	Ghost &g = ghosts[i];
	uint8_t rev = (g.dir + 2) & 3;
	int8_t tx, ty;
	bool randomPick = g.fright || (i == 3 && g.state == G_ACTIVE && !scatter);

	if (g.state == G_LEAVE) {
		tx = 9;
		ty = 7;
	}
	else if (scatter) {
		tx = CORNER_X[i];
		ty = CORNER_Y[i];
	}
	else {
		int8_t pcx = player.x >> 8, pcy = player.y >> 8;
		uint8_t pd = ((uint8_t)(player.angle + 32) >> 6) & 3;
		switch (i) {
		case 0: // hunter
			tx = pcx;
			ty = pcy;
			break;
		case 1: // cutter
			tx = pcx + 4 * DX[pd];
			ty = pcy + 4 * DY[pd];
			break;
		case 2: { // shy
			int16_t ddx = pcx - g.cx, ddy = pcy - g.cy;
			if (ddx * ddx + ddy * ddy > 36) {
				tx = pcx;
				ty = pcy;
			}
			else {
				tx = CORNER_X[2];
				ty = CORNER_Y[2];
			}
			break;
		}
		default: // wanderer
			tx = pcx;
			ty = pcy;
			break;
		}
	}

	uint8_t best = 255;
	int16_t bestScore = 32767;
	for (uint8_t d = 0; d < 4; d++) {
		if (d == rev) {
			continue;
		}
		int8_t nx = g.cx + DX[d], ny = g.cy + DY[d];
		if (!maze.cellOpen(nx, ny)) {
			continue;
		}
		// don't wander back into the den from outside
		if (g.state == G_ACTIVE && nx == 9 && ny == 8 && d == 1) {
			continue;
		}
		int16_t s;
		if (randomPick) {
			s = random(1000);
		}
		else {
			int16_t ex = tx - nx, ey = ty - ny;
			s = ex * ex + ey * ey;
		}
		if (s < bestScore) {
			bestScore = s;
			best = d;
		}
	}
	return best == 255 ? rev : best;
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
