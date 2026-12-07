#pragma once
// Uses MCUFRIEND_kbv and ResistiveTouchScreen libraries vs direct register access.

// *** DETECTION ***
// If defined, uses the ID, otherwise detects it at runtime
#define LCD_LIB_DISPLAY_ID        0x6814

// *** SPEED ***
// If defined, bypasses the very slow buffer-based MCUFRIEND_kbv::pushColors() and
// uses lower-level library logic to send colour data much FASTER. 
// This combined with PDA_MONOCHROME is faster still.
//#define LCD_LIB_DATA_CMD_BYPASS   0x2C    // Value corresponds to private MCUFRIEND_kbv::_MW. Usually either 0x22 or 0x2C.


// *** ORIENTATION ***
// Orientation is Landscape right (USB bottom right) UNLESS one of these is defined:
#define LCD_PORTRAIT_BOT    // Portrait, USB connector at bottom
//#define LCD_PORTRAIT_TOP    // Portrait, USB connector at top
//#define LCD_LANDSCAPE_LEFT  // Landscape, USB connector at top left

#define RGB_565(_r, _g, _b) (uint16_t)(((_b & 0x00F8) >> 3) | ((_g & 0x00FC) << 3) | ((_r & 0x00F8) << 8))
#define RGB(_r, _g, _b) RGB_565(_r, _g, _b)

namespace LCD_Library
{
  // Interface onto MCUFRIEND_kbv using buffers for pixel data
  void Initialise();
  uint32_t BeginFill(int16_t x, int16_t y, int16_t w, int16_t h);
  void FillColour(uint32_t n, uint16_t rgb);
  void FillByte(uint32_t n, uint8_t b);
  void SetPalette(uint16_t pal, uint16_t rgb);
  bool GetTouch(int& x, int& y);
  bool CheckTouch();
  void GetLastRawTouch(int& rawX, int& rawY);
  void SetTouchCalib(int minX, int maxX, int minY, int maxY);  
};

// The LCD interface
// Initialise
#define LCD_INIT() LCD_Library::Initialise();
// Set foreground/background colour buffers
#define LCD_SET_PALETTE(_idx, _colorWord) LCD_Library::SetPalette(_idx, _colorWord)

// Define a window to fill with pixels at (_x,_y) width _w, height _h
// Returns the number of pixels to fill (unsigned long)
#define LCD_BEGIN_FILL(_x,_y,_w,_h) LCD_Library::BeginFill(_x,_y,_w,_h)
// Sends _sizeUL (unsigned long) pixels of the 16-bit colour
#define LCD_FILL_COLOUR(_sizeUL, _colorWord) LCD_Library::FillColour(_sizeUL, _colorWord)
// Sends _sizeUL (unsigned long) pixels of the 8-bit colour.
// The byte is duplicated, makes less sense with the library, no speed advantage.
#define LCD_FILL_BYTE(_sizeUL, _colorByte) LCD_Library::FillByte(_sizeUL, _colorByte)
// Sends a single white pixel
#define LCD_ONE_WHITE() LCD_Library::FillByte(1, 0xFF)
// Sends a single black pixel
#define LCD_ONE_BLACK() LCD_Library::FillByte(1, 0x00)
// True if there is a touch. Returns position in (int) _x_PDA, _y_PDA
#define LCD_GET_TOUCH(_x, _y) LCD_Library::GetTouch(_x, _y)
// True if touch, does no filtering etc
#define LCD_CHECK_TOUCH() LCD_Library::CheckTouch()
// True if touch. Returns most recent raw ADC readings in (int) _x, _y, landscape. From LCD_GET_TOUCH
#define LCD_GET_LAST_RAW_TOUCH(_x, _y) LCD_Library::GetLastRawTouch(_x, _y)
// Sets calib/map ranges, portrait
#define LCD_SET_TOUCH_CALIB(_xMin, _xMax, yMin, yMax) LCD_Library::SetTouchCalib(_xMin, _xMax, yMin, yMax)
// Scroll left/right number of columns
#define LCD_SCROLL(_left,_cols)

#define LCD_FILL_RECT(_x,_y,_w,_h, _colorWord) LCD_Library::FillColour(LCD_Library::BeginFill(_x,_y,_w,_h), _colorWord)

#define LCD_HAS_TOUCH

#ifdef PDA_MONOCHROME
#define PDA_FILL_COLOUR(_sizeUL, _colorWord)    LCD_Library::FillByte(_sizeUL, ((byte)(_colorWord)))
#define PDA_FILL_RECT(_x,_y,_w,_h, _colorWord)  LCD_Library::FillByte(LCD_Library::BeginFill(_x,_y,_w,_h), ((byte)(_colorWord)))
#else
#define PDA_FILL_COLOUR LCD_FILL_COLOUR
#define PDA_FILL_RECT   LCD_FILL_RECT
#endif

// The whole LCD
#define LCD_WIDTH  320
#define LCD_HEIGHT 480

// Serialise not implemented
#define SERIALISE_ON(_on)
#define SERIALISE_COMMENT(_c)

