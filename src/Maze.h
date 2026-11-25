// The maze: the cell grid, level loading/generation and wall queries.
#pragma once
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "Enums.h"


// The maze wraps left/right (the side tunnel); top and bottom are solid.
#define WORLD_W (Constants::MazeWidth * 256)


const int8_t DX[4] = { 1, 0, -1, 0 };   // E S W N
const int8_t DY[4] = { 0, 1, 0, -1 };


namespace Constants {

	// level 1 layout: '#' wall, '.' pellet, 'o' power orb, ' ' empty, 'P' player start, 'G' den.
	// PROGMEM keeps it in flash, not RAM.
	const char MazeOne[Constants::MazeHeight][Constants::MazeWidth + 1] PROGMEM = {
		"###################",
		"#o...#.......#...o#",
		"#.##.#.#####.#.##.#",
		"#.................#",
		"#.##.##.###.##.##.#",
		"#....#...#...#....#",
		"####.###.#.###.####",
		"####.#.......#.####",
		"####.#.## ##.#.####",
		" ......#GGG#...... ",   // side tunnel: wraps around
		"####.#.#####.#.####",
		"####.#.......#.####",
		"####.#.#####.#.####",
		"#........#........#",
		"#.##.###.#.###.##.#",
		"#o.#.....P.....#.o#",
		"##.#.#.#####.#.#.##",
		"#....#...#...#....#",
		"#.######.#.######.#",
		"#.................#",
		"###################",
	};

};

class Maze {

	public:
	
		uint8_t cells[Constants::MazeHeight][Constants::MazeWidth];   // CellWall / CellPellet / CellPower / CellInner flags
		uint16_t pelletsLeft;    // pellets + power orbs still to eat


		// Wrap a cell x coordinate that is at most one maze-width out of range ..

		static int8_t wrapCX(int8_t cx) { 
		
			return cx < 0 ? cx + Constants::MazeWidth : (cx >= Constants::MazeWidth ? cx - Constants::MazeWidth : cx); 
			
		}


		// Shortest horizontal offset between two world x positions, across the wrap ..
		
		static int16_t wrapDX(int16_t d) {

			if (d > WORLD_W / 2) {
				d -= WORLD_W;
			}
			else if (d < -WORLD_W / 2) {
				d += WORLD_W;
			}

			return d;

		}


		// Cell at (cx, cy), x wrapped for the side tunnel ..

		uint8_t &at(int8_t cx, int8_t cy) { return this->cells[cy][wrapCX(cx)]; }


		// Is there a wall at this world position (8.8 fixed-point cells)?

		bool wallAt(int16_t x, int16_t y) const {

			if (y < 0) {
				return true;
			}

			if (x < 0) {
				x += WORLD_W;
			}
			else if (x >= WORLD_W) {
				x -= WORLD_W;
			}

			uint8_t cx = x >> 8;
			uint8_t cy = y >> 8;

			if (cy >= Constants::MazeHeight) {
				return true;
			}

			return this->cells[cy][cx] & Constants::CellWall;

		}


		// Can you walk into this cell? (x wraps, outside top/bottom is closed) ..

		bool cellOpen(int8_t cx, int8_t cy) const {

			if (cy < 0 || cy >= Constants::MazeHeight) {
				return false;
			}

			return !(this->cells[cy][wrapCX(cx)] & Constants::CellWall);

		}


		// level 1 is the hand-made maze, later levels are generated ..

		void load(uint8_t level) {

			if (level <= 1) {
				this->loadClassic();
			}
			else {
				this->generate(level);
			}

			this->pelletsLeft = 0;

			for (uint8_t y = 0; y < Constants::MazeHeight; y++) {

				for (uint8_t x = 0; x < Constants::MazeWidth; x++) {

					if (this->cells[y][x] & (Constants::CellPellet | Constants::CellPower)) {
						this->pelletsLeft++;
					}

				}

			}

			this->markInner();

		}

	private:

		uint16_t rng;


		// Home rolled random function that allows levels to be the same across multiple plays ..

		uint8_t rnd(uint8_t n) {
			this->rng ^= this->rng << 7;
			this->rng ^= this->rng >> 9;
			this->rng ^= this->rng << 8;
			return (this->rng >> 4) % n;
		}


		// Is this the den area?

		static bool denArea(int8_t x, int8_t y) { 

			return y >= 8 && y <= 10 && x >= 7 && x <= 11; 

		}


		// Is it a valid room in the left half (odd coords, inside the border, not the den) ..

		static bool roomOK(int8_t x, int8_t y) {

			return x >= 1 && x <= 9 && y >= 1 && y <= Constants::MazeHeight - 2 && (x & 1) && (y & 1) && !denArea(x, y);

		}


		// Open exits from a left-half room (centre column: east mirrors west) ..

		uint8_t roomExits(int8_t x, int8_t y) const {

			uint8_t exits = 0;

			for (uint8_t d = 0; d < 4; d++) {

				int8_t wx = (x == 9 && d == 0) ? 8 : x + DX[d];

				if (!(this->cells[y + DY[d]][wx] & Constants::CellWall)) {
					exits++;
				}

			}

			return exits;

		}


		// Can every left-half room still be reached from the player start?
		// Rooms are numbered (y / 2) * 5 + x / 2, so 50 fit in a byte stack ..

		bool allJoined(uint8_t total) {

			uint8_t stack[50];
			uint8_t n = 0;
			uint8_t reached = 1;
			this->cells[15][9] |= Constants::Temp_CellSeen;
			stack[n++] = 7 * 5 + 4;

			while (n) {

				uint8_t i = stack[--n];
				int8_t x = (i % 5) * 2 + 1;
				int8_t y = (i / 5) * 2 + 1;

				for (uint8_t d = 0; d < 4; d++) {

					if (x == 9 && d == 0) {
						continue;
					}

					int8_t nx = x + 2 * DX[d];
					int8_t ny = y + 2 * DY[d];

					if (!roomOK(nx, ny) || (this->cells[y + DY[d]][x + DX[d]] & Constants::CellWall) || (this->cells[ny][nx] & Constants::Temp_CellSeen)) {
						continue;
					}

					this->cells[ny][nx] |= Constants::Temp_CellSeen;
					stack[n++] = (ny >> 1) * 5 + (nx >> 1);
					reached++;

				}

			}

			for (int8_t y = 1; y < Constants::MazeHeight - 1; y += 2) {

				for (int8_t x = 1; x <= 9; x += 2) {
					this->cells[y][x] &= ~Constants::Temp_CellSeen;
				}

			}

			return reached == total;

		}


		// Wall in 1 or 2 gaps (at (x0,y0) and (x1,y1)) if every room beside them keeps 2+ exits and the maze stays connected; 
		// otherwise leave them open.

		bool tryClose(uint8_t total, int8_t x0, int8_t y0, int8_t x1, int8_t y1) {

			this->cells[y0][x0] = Constants::CellWall;
			this->cells[y1][x1] = Constants::CellWall;

			bool ok = this->allJoined(total);

			for (uint8_t k = 0; ok && k < 2; k++) {

				int8_t x = k ? x1 : x0;
				int8_t y = k ? y1 : y0;
				// a gap at odd x joins the rooms above and below it, at even x left and right
				int8_t ax = (x & 1) ? x : x - 1;
				int8_t ay = (x & 1) ? y - 1 : y;
				int8_t bx = (x & 1) ? x : x + 1;
				int8_t by = (x & 1) ? y + 1 : y;

				if ((roomOK(ax, ay) && this->roomExits(ax, ay) < 2) || (roomOK(bx, by) && this->roomExits(bx, by) < 2)) {
					ok = false;
				}

			}

			if (!ok) {
				this->cells[y0][x0] = 0;
				this->cells[y1][x1] = 0;
			}

			return ok;

		}


		// Load level 1: the hand-made maze ..

		void loadClassic() {

			for (uint8_t y = 0; y < Constants::MazeHeight; y++) {

				for (uint8_t x = 0; x < Constants::MazeWidth; x++) {

					char c = pgm_read_byte(&Constants::MazeOne[y][x]);
					uint8_t v = 0;

					if (c == '#') {
						v = Constants::CellWall;
					}
					else if (c == '.') {
						v = Constants::CellPellet;
					}
					else if (c == 'o') {
						v = Constants::CellPower;
					}

					this->cells[y][x] = v;

				}

			}

		}


		// level 2+: generated mazes
		// Rooms sit on odd coordinates with 1-cell walls between them. A random spanning tree is carved over the left 
		// half (x <= 9), dead ends are removed so every corridor loops, a few extra shortcuts are opened, lone wall pillars
		// are grown into L shapes, then the half is mirrored and the ghost den stamped in the middle. Seeded by the level 
		// number so each level always has the same layout.

		void generate(uint8_t lv) {
		
			this->rng = 0xACE1 ^ ((uint16_t)lv * 0x9E37);
			if (!this->rng) {
				this->rng = 1;
			}

			memset(this->cells, Constants::CellWall, sizeof(this->cells));


			// 1) spanning tree (randomised growing tree) over the left-half rooms ..
			
			uint8_t total = 0;

			for (int8_t y = 1; y < Constants::MazeHeight - 1; y += 2) {
			
				for (int8_t x = 1; x <= 9; x += 2) {

					if (roomOK(x, y)) {
						total++;
					}

				}

			}

			this->cells[15][9] = Constants::Temp_CellMark;                 // grow from the player start
			uint8_t joined = 1;
			
			while (joined < total) {
			
				int8_t x = 1 + 2 * this->rnd(5);
				int8_t y = 1 + 2 * this->rnd(10);
			
				if (!(this->cells[y][x] & Constants::Temp_CellMark)) {
					continue;
				}
			
				uint8_t d = this->rnd(4);
				int8_t nx = x + 2 * DX[d];
				int8_t ny = y + 2 * DY[d];
			
				if (!roomOK(nx, ny) || (this->cells[ny][nx] & Constants::Temp_CellMark)) {
					continue;
				}
			
				this->cells[y + DY[d]][x + DX[d]] = 0;     // knock out the wall between
				this->cells[ny][nx] = Constants::Temp_CellMark;
				joined++;
			
			}


			// 2) Braid: give every dead end a second exit so the player can't be cornered ..

			for (int8_t y = 1; y < Constants::MazeHeight - 1; y += 2) {
			
				for (int8_t x = 1; x <= 9; x += 2) {
			
					if (!roomOK(x, y)) {
						continue;
					}
			
					uint8_t exits = this->roomExits(x, y);
					uint8_t d0 = this->rnd(4);
			
					for (uint8_t k = 0; exits < 2 && k < 4; k++) {   // try every direction, random start
			
						uint8_t d = (d0 + k) & 3;
			
						if (x == 9 && d == 0) {
							continue;
						}
			
						if (!roomOK(x + 2 * DX[d], y + 2 * DY[d])) {
							continue;
						}
			
						uint8_t &w = this->cells[y + DY[d]][x + DX[d]];
			
						if (w & Constants::CellWall) {
							w = 0;
							exits++;
						}
			
					}
			
				}

			}


			// 3) Extra shortcuts: more on early levels, fewer later ..

			int8_t extra = 7 - lv / 4;
			
			if (extra < 2) {
				extra = 2;
			}
			
			for (uint8_t guard = 0; extra > 0 && guard < 200; guard++) {
			
				int8_t x;
				int8_t y;
				int8_t ax;
				int8_t ay;
				int8_t bx;
				int8_t by;
			
				if (this->rnd(2)) {
					x = 2 + 2 * this->rnd(4);
					y = 1 + 2 * this->rnd(10);
					ax = x - 1;
					bx = x + 1;
					ay = by = y;
				}
				else {
					x = 1 + 2 * this->rnd(5);
					y = 2 + 2 * this->rnd(9);
					ay = y - 1;
					by = y + 1;
					ax = bx = x;
				}
			
				if (!roomOK(ax, ay) || !roomOK(bx, by) || denArea(x, y)) {
					continue;
				}
			
				if (this->cells[y][x] & Constants::CellWall) {
					this->cells[y][x] = 0;
					extra--;
				}
			
			}


			// 3b) grow lone wall pillars (all four gaps around them open) into L shapes by walling in two neighbouring 
			// gaps, or a single gap if that's all the maze can spare. Joined-up Ls make Z and longer runs ..

			for (int8_t py = 2; py < Constants::MazeHeight - 2; py += 2) {

				for (int8_t px = 2; px <= 8; px += 2) {

					if (denArea(px, py)) {
						continue;
					}

					bool lone = true;

					for (uint8_t d = 0; d < 4; d++) {

						if (this->cells[py + DY[d]][px + DX[d]] & Constants::CellWall) {
							lone = false;
						}

					}
					if (!lone) {
						continue;
					}

					uint8_t d0 = this->rnd(4);
					uint8_t k;

					for (k = 0; k < 4; k++) {

						uint8_t d = (d0 + k) & 3;
						uint8_t e = (d + 1) & 3;

						if (this->tryClose(total, px + DX[d], py + DY[d], px + DX[e], py + DY[e])) {
							break;
						}

					}

					for (uint8_t j = 0; k == 4 && j < 4; j++) {

						uint8_t d = (d0 + j) & 3;
						int8_t x = px + DX[d];
						int8_t y = py + DY[d];

						if (this->tryClose(total, x, y, x, y)) {
							break;
						}

					}

				}

			}


			// 4) mirror left half onto the right ..

			for (uint8_t y = 0; y < Constants::MazeHeight; y++) {

				for (uint8_t x = 0; x < 9; x++) {
					this->cells[y][Constants::MazeWidth - 1 - x] = this->cells[y][x];
				}

			}


			// 5) pellets everywhere open, power orbs near the four corners ..

			for (uint8_t y = 0; y < Constants::MazeHeight; y++) {

				for (uint8_t x = 0; x < Constants::MazeWidth; x++) {

					this->cells[y][x] = (this->cells[y][x] & Constants::CellWall) ? Constants::CellWall : Constants::CellPellet;

				}

			}

			int8_t ty = this->rnd(2) ? 1 : 3;
			int8_t by2 = this->rnd(2) ? Constants::MazeHeight - 2 : Constants::MazeHeight - 4;
			
			this->cells[ty][1] = this->cells[ty][Constants::MazeWidth - 2] = Constants::CellPower;
			this->cells[by2][1] = this->cells[by2][Constants::MazeWidth - 2] = Constants::CellPower;

			
			// 6) ghost den with its exit at (9,8), opening onto the room at (9,7) ..

			for (int8_t y = 8; y <= 10; y++) {

				for (int8_t x = 7; x <= 11; x++) {
					this->cells[y][x] = Constants::CellWall;
				}

			}

			this->cells[9][8] = this->cells[9][9] = this->cells[9][10] = 0;
			this->cells[8][9] = 0;


			// 7) side tunnel on the den row, wrapping left <-> right ..

			this->cells[9][0] = this->cells[9][Constants::MazeWidth - 1] = 0;

		}


		// flag walls with no open neighbour so the map can skip them ..

		void markInner() {

			for (int8_t y = 0; y < Constants::MazeHeight; y++) {

				for (int8_t x = 0; x < Constants::MazeWidth; x++) {

					if (!(this->cells[y][x] & Constants::CellWall)) {
						continue;
					}

					bool inner = true;

					for (int8_t j = -1; j <= 1; j++) {
						for (int8_t i = -1; i <= 1; i++) {
							if (this->cellOpen(x + i, y + j)) {
								inner = false;
							}
						}
					}

					if (inner) {
						this->cells[y][x] |= Constants::CellInner;
					}

				}

			}

		}
};
