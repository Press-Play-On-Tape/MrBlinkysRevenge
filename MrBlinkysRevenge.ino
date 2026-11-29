#include "src/utils/Arduboy2Ext.h"
#include <EEPROM.h>
#include "src/Enums.h"
#include "src/Images.h"
#include "src/Maze.h"
#include "src/Ghost.h"
#include "src/Player.h"
#include "src/Tables.h"
#include "src/Game.h"
#include "src/fonts/Font4x6.h"

Arduboy2Ext arduboy;
BeepPin1 beep;
Font4x6 font4x6;   // all text: A-Z a-z 0-9 ! . (anything else prints as a gap)

const uint8_t CORNER_X[4] = { 1, 17, 1, 17 };
const uint8_t CORNER_Y[4] = { 1, 1, 19, 19 };

uint8_t viewW = Constants::WidthOf3DView;   		// current 3D view width: Constants::WidthOf3DView in play, full screen on the title
uint16_t wallK = Constants::WallProjectionScale;   // wall projection scale: Constants::WallProjectionScale in play, smaller on the title so the scenery sits further back
uint16_t zbuf[WIDTH];
uint8_t fkey[WIDTH];
uint8_t *sbuf;
Point camera;            // camera direction: a unit vector in Q8 (x = cos, y = sin of the player's angle)

Game game;

uint8_t chain;
uint8_t dyingAngle;     // facing when caught
uint16_t dyingTurn;     // how far to spin while dying: over a full turn, ending facing the ghost
uint8_t caughtBy;       // the ghost that caught you: it turns to face you while you spin


void setup() {

	arduboy.boot();
	arduboy.audio.begin();   // boot() skips this: sound on or off as set in the Arduboy's system settings
	arduboy.setFrameRate(30);
	arduboy.initRandomSeed();
	beep.begin();

	if (EEPROM.read(Constants::EEPROM_Address) == Constants::EEPROM_Magic) {
		EEPROM.get(Constants::EEPROM_Address + 1, game.highScores);
		EEPROM.get(Constants::EEPROM_Address + 1 + sizeof(game.highScores), game.showArrows);
	}
	else {
		for (uint8_t i = 0; i < Constants::NumberHighScores; i++) {
			game.highScores[i] = { { '.', '.', '.' }, 0 };   // Font4x6 has no '-'
		}
	}

	game.loadLevel();
	game.resetPositions();

}

// Forward declaration due to optional parameters ..

void drawGhost(uint8_t i, int16_t renderXPos, uint16_t depth, int16_t size, bool away = false, int8_t yOff = 0, bool seeThrough = false);


// The player's collision box is almost the full corridor width (a cell is
// 256 units), so you always stay centred in the tunnel and can't drift into
// corners when moving at an angle.
#define PLAYER_R 127   // max: a cell is 256 wide, so 127 leaves no room to drift off-centre

bool blocked(int16_t x, int16_t y) {
	return game.maze.wallAt(x - PLAYER_R, y - PLAYER_R) || game.maze.wallAt(x + PLAYER_R, y - PLAYER_R) ||
		game.maze.wallAt(x - PLAYER_R, y + PLAYER_R) || game.maze.wallAt(x + PLAYER_R, y + PLAYER_R);
}


// Cornering assist: a move along one axis hit a wall. If the cell in that
// direction (from the cell we're in) is open, slide along the other axis
// toward the cell centre so we line up with the side passage.
// 'along' is the coordinate being blocked, 'across' the one we nudge.

void cornerAssist(int16_t &across, int8_t dirX, int8_t dirY, int16_t amount) {

	int8_t cx = game.player.x >> 8;
	int8_t cy = game.player.y >> 8;

	if (!game.maze.cellOpen(cx + dirX, cy + dirY)) {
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

	if (blocked(game.player.x, game.player.y)) {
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

	int16_t &p = isX ? game.player.x : game.player.y;
	int8_t s = m > 0 ? 1 : -1;

	if (!blocked(game.player.x + (isX ? m : 0), game.player.y + (isX ? 0 : m))) {
		p += m;
		return;
	}

	if (assist) {

		cornerAssist(isX ? game.player.y : game.player.x, isX ? s : 0, isX ? 0 : s, m);

		if (!blocked(game.player.x + (isX ? m : 0), game.player.y + (isX ? 0 : m))) {
			p += m;
			return;
		}

	}

	while (m != 0 && blocked(game.player.x + (isX ? m : 0), game.player.y + (isX ? 0 : m))) {
		m -= s;
	}

	p += m;

}


// Move along the axis we're mostly heading first (with cornering assist),
// then the minor axis without it, so the two never fight at junctions ..

void tryMove(int16_t mx, int16_t my) {
	if (abs(mx) >= abs(my)) {
		moveAxis(true, mx, true);
		moveAxis(false, my, false);
	}
	else {
		moveAxis(false, my, true);
		moveAxis(true, mx, false);
	}

	// Test to see if the word has wrapped (ie we have moved X from one side to another) ..

	game.player.wrap();

}

void updatePlayer() {

	const int16_t SPD = 22;
	bool strafe = arduboy.pressed(A_BUTTON);

	// move along the way being turned to, so a turn into a side corridor takes at once ..

	int16_t fx = (icos(game.player.targetAngle) * SPD) >> 8;
	int16_t fy = (isin(game.player.targetAngle) * SPD) >> 8;

	if (strafe) {

		if (arduboy.pressed(LEFT_BUTTON)) {
			tryMove(fy, -fx);
		}

		if (arduboy.pressed(RIGHT_BUTTON)) {
			tryMove(-fy, fx);
		}

	}
	else {

		// each press turns a quarter turn. Running forward, the turn waits (while the
		// button is held) until there's an opening to turn into ..

		if (arduboy.justPressed(LEFT_BUTTON)) {
			game.player.waitingTurn = -64;
		}

		if (arduboy.justPressed(RIGHT_BUTTON)) {
			game.player.waitingTurn = 64;
		}

		if (game.player.waitingTurn) {

			bool held = arduboy.pressed(game.player.waitingTurn < 0 ? LEFT_BUTTON : RIGHT_BUTTON);
			uint8_t newDir = (uint8_t)(game.player.targetAngle + game.player.waitingTurn) >> 6;
			int8_t cx = game.player.x >> 8;
			int8_t cy = game.player.y >> 8;

			if (!held) {
				game.player.waitingTurn = 0;
			}
			else if (!arduboy.pressed(UP_BUTTON) || game.maze.cellOpen(cx + DX[newDir], cy + DY[newDir])) {
				game.player.targetAngle += game.player.waitingTurn;
				game.player.waitingTurn = 0;
			}

		}

	}

	// .. which the view swings round to over a few frames

	int8_t turnLeft = game.player.targetAngle - game.player.angle;

	if (turnLeft > 0) {
		game.player.angle += Constants::TurnSpeed;
	}
	else if (turnLeft < 0) {
		game.player.angle -= Constants::TurnSpeed;
	}

	if (arduboy.pressed(UP_BUTTON)) {
		tryMove(fx, fy);
	}

	if (arduboy.pressed(DOWN_BUTTON)) {
		tryMove(-fx / 2, -fy / 2);
	}

	uint8_t cx = game.player.x >> 8;
	uint8_t cy = game.player.y >> 8;
	uint8_t &cell = game.maze.cells[cy][cx];

	if (cell & Constants::CellPellet) {

		cell &= ~Constants::CellPellet;
		game.score += 1;
		game.maze.pelletsLeft--;
		sfx((game.maze.pelletsLeft & 1) ? 660 : 880, 1);

	}
	else if (cell & Constants::CellPower) {

		cell &= ~Constants::CellPower;
		game.score += 5;
		game.maze.pelletsLeft--;
		game.powerTimer = game.powerDuration();
		game.powerBurst = Constants::PowerBurstFrames;
		chain = 0;

		for (uint8_t i = 0; i < Constants::NumberGhosts; i++) {

			Ghost &g = game.ghosts[i];

			if (g.state != GhostStates::Wait) {

				if (!g.fright && g.state == GhostStates::Active) {
					g.reverse();
				}

				g.fright = 1;

			}

		}

		sfx(220, 6);

	}

}

void checkCollisions() {

	for (uint8_t i = 0; i < Constants::NumberGhosts; i++) {
	
		Ghost &g = game.ghosts[i];
		Point pos = g.position();
		int16_t dx = Maze::wrapDX(pos.x - game.player.x);
		int16_t dy = pos.y - game.player.y;

		if (abs(dx) < 150 && abs(dy) < 150) {

			if (g.fright) {
				game.score += 20 << chain;
				if (chain < 3) {
					chain++;
				}
				g.cx = 9;
				g.cy = 9;
				g.dir = 3;
				g.prog = 0;
				g.state = GhostStates::Wait;
				g.timer = 75;
				g.fright = 0;
				sfx(1400, 5);
			}
			else if (g.state != GhostStates::Wait) {
				game.gameState = GameState::Dying;
				game.stateTimer = Constants::DyingFramesCount;
				dyingAngle = game.player.angle;
				caughtBy = i;
				dyingTurn = 256 + (uint8_t)(angleTo(dx, dy) - dyingAngle);   // one full turn plus whatever's left to face it
				return;
			}

		}

	}

}

void updatePlay() {

	updatePlayer();

	// alternate between scattering to corners and hunting
	game.modeTimer++;
	if (game.scatter && game.modeTimer > 210) {
		game.scatter = false;
		game.modeTimer = 0;
	}
	else if (!game.scatter && game.modeTimer > 600) {
		game.scatter = true;
		game.modeTimer = 0;
	}

	if (game.powerTimer) {
		game.powerTimer--;
		if (!game.powerTimer) {
			for (uint8_t i = 0; i < Constants::NumberGhosts; i++) {
				game.ghosts[i].fright = 0;
			}
		}
	}

	checkCollisions();
	if (game.gameState != GameState::Play) {
		return;
	}
	updateGhosts();
	checkCollisions();
	if (game.gameState != GameState::Play) {
		return;
	}

	if (game.maze.pelletsLeft == 0) {
		game.gameState = GameState::Clear;
		game.stateTimer = 75;
	}
}

void loop() {

	if (!arduboy.nextFrame()) {
		return;
	}

	arduboy.pollButtons();
	beep.timer();
	sbuf = arduboy.getBuffer();

	viewW = (game.gameState == GameState::Title || game.gameState == GameState::HighScore) ? WIDTH : Constants::WidthOf3DView;   // title / high scores: full screen
	wallK = game.gameState == GameState::Title ? Constants::WallProjectionScale / 2 : Constants::WallProjectionScale;   // title: walls at half height

	switch (game.gameState) {

		case GameState::SplashScreen:
			splashScreen();
			break;
			
		case GameState::Title:

			title();
			break;

		case GameState::Ready:

			renderView();
			drawHud();
			arduboy.fillRect(22, 18, 52, 22, BLACK);
			font4x6.setCursor(game.level < 10 ? 32 : 30, 21);   // centred in the 96px view
			font4x6.print(F("LEVEL "));
			font4x6.print(game.level);
			font4x6.setCursor(33, 30);
			font4x6.print(F("READY!"));
			if (!--game.stateTimer) {
				game.gameState = GameState::Play;
			}
			break;

		case GameState::Play:

			#if DEBUG_CLEAR_LEVEL

				if (arduboy.pressed(A_BUTTON) && arduboy.justPressed(B_BUTTON)) {

					for (uint8_t y = 0; y < Constants::MazeHeight; y++) {

						for (uint8_t x = 0; x < Constants::MazeWidth; x++) {
							game.maze.cells[y][x] &= ~(Constants::CellPellet | Constants::CellPower);
						}

					}

					game.maze.pelletsLeft = 0;
					game.gameState = GameState::Clear;
					game.stateTimer = 75;

					break;

				}
			#endif

			#if DEBUG_END_GAME

				if (arduboy.justPressed(B_BUTTON)) {

					game.lives = 0;
					enterHighScores();
					break;

				}
			#endif

			updatePlay();
			renderView();
			if (game.showArrows) {
				drawGhostWarnings();
			}

			if (game.powerBurst) {
				drawPowerBurst();
				game.powerBurst--;
			}


			// Draw full size map?

			if (arduboy.pressed(B_BUTTON)) {
				arduboy.fillRect(17, 0, 61, 64, BLACK);
				drawMap(Rect(19, 0, Constants::MazeWidth * 3, Constants::MazeHeight * 3), Point(0, 0));
			}

			drawHud();
			break;

		case GameState::Dying:

			{
				// spin out, slowing down so the turn ends facing the ghost that caught you
				// ease out: progress p = 1 - (1 - e/N)^2, from Constants::DeathSpin (64 steps) so p = 64 lands exactly on the ghost
				uint8_t p = pgm_read_byte(&Constants::DeathSpin[Constants::DyingFramesCount - game.stateTimer]);
				game.player.angle = dyingAngle + (uint8_t)((dyingTurn * p) >> 6);
			}
			renderView();
			drawHud();
			centerBox(28, F("CAUGHT!"));   // steady while the view spins (blinking it every 2 frames just flickered)
			sfx(200 + game.stateTimer * 16, 1);

			if (!--game.stateTimer) {

				if (--game.lives == 0) {
					game.gameState = GameState::Over;
				}
				else {
					game.resetPositions();
					game.gameState = GameState::Ready;
					game.stateTimer = 45;
				}

			}
			break;

		case GameState::Clear:

			renderView();
			drawHud();

			if (arduboy.frameCount & 4) {
				centerBox(28, F("ALL CLEAR!"));
			}

			if ((game.stateTimer & 7) == 0) {
				sfx(400 + (75 - game.stateTimer) * 12, 3);
			}

			if (!--game.stateTimer) {
				game.level++;
				game.loadLevel();
				game.resetPositions();
				game.gameState = GameState::Ready;
				game.stateTimer = 45;
			}

			break;

		case GameState::Over:

			renderView();
			drawHud();

			Sprites::drawExternalMask(5, 4, Images::GameOver, Images::GameOver_Mask, 0, 0);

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
