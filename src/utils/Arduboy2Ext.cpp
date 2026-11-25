#include "Arduboy2Ext.h"

Arduboy2Ext::Arduboy2Ext() : Arduboy2() { }

uint8_t Arduboy2Ext::justPressedButtons() const {

  return (~this->previousButtonState & this->currentButtonState);

}

uint8_t Arduboy2Ext::pressedButtons() const {

  return this->currentButtonState;

}

void Arduboy2Ext::clearButtonState() {

  this->currentButtonState = this->previousButtonState = 0;

}


void Arduboy2Ext::resetFrameCount() {

  this->frameCount = 0;

}

uint16_t Arduboy2Ext::getFrameCount() const {

  return this->frameCount;

}

uint16_t Arduboy2Ext::getFrameCount(uint16_t mod) const {

  return this->frameCount % mod;

}

bool Arduboy2Ext::getFrameCountHalf(uint8_t mod) const {

	return this->getFrameCount(mod) > (mod / 2);

}

bool Arduboy2Ext::isFrameCount(uint16_t mod) const {

    return (this->frameCount % mod) == 0;

}

bool Arduboy2Ext::isFrameCount(uint16_t mod, uint16_t val) const {

    return (this->frameCount % mod) == val;

}



/* ----------------------------------------------------------------------------
 *  Draw a horizontal dotted line. 
 */
void Arduboy2Ext::drawHorizontalDottedLine(uint8_t x1, uint8_t x2, uint8_t y, uint8_t colour) {

	uint8_t diff = (x2 - x1);

	for (uint8_t x = 0; x <= diff; x += 2) {

		this->drawPixel(x1 + x, y, colour);

  }

}


/* ----------------------------------------------------------------------------
 *  Draw a vertical dotted line. 
 */
void Arduboy2Ext::drawVerticalDottedLine(uint8_t y1, uint8_t y2, uint8_t x, uint8_t colour) {

	uint8_t diff = (y2 - y1);

	for (uint8_t y = 0; y <= diff; y += 2) {

		this->drawPixel(x, y1 + y, colour);

  }

}
  
