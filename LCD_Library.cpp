#include "Prefs.h"
#ifndef LCD_DIRECT
#include <MCUFRIEND_kbv.h>
#include <ResistiveTouchScreen.h>
#include "LCD_Library.h"

#ifdef LCD_LIB_DATA_CMD_BYPASS
// In the bypass case, include this "private" file
#include <utility/mcufriend_shield.h>
#endif

namespace LCD_Library
{
  void InitTouch();

  // My interface is "open a window" then repeatedly "send <n> copies of <colour>" to it
  // MCUFRIEND can only send a *buffer* of colour data, so I fill and send
  // A fairly simple implementation: 
  // pre-filled foreground & background buffers and a temp/scratch buffer for other colours.
  MCUFRIEND_kbv lib;
  bool     _First = true; // required by the library

  const uint16_t kBufferSize = 640;
  const uint16_t kNumPaletteEntries = 3; 
  uint16_t _pPaletteBuffer[kNumPaletteEntries][kBufferSize]; // pre-filled buffers of foreground/background
  uint32_t _PrevTempSize = 0; // size of last temp buffer
  uint16_t _pTempBuffer[kBufferSize]; // temp buffer for other colours

  void Initialise()
  {
#ifdef LCD_LIB_DISPLAY_ID    
    lib.begin(LCD_LIB_DISPLAY_ID);
#else
    lib.begin(lib.readID());
#endif

#if defined(LCD_PORTRAIT_TOP)
    lib.setRotation(0);
#elif defined(LCD_PORTRAIT_BOT) 
    lib.setRotation(2);
#elif defined(LCD_LANDSCAPE_LEFT) 
    lib.setRotation(1);
#else    
    lib.setRotation(3);
#endif
    InitTouch();
    for (uint16_t pal = 0; pal < kNumPaletteEntries; pal++)
      ::memset(_pPaletteBuffer[pal], 0, sizeof(_pPaletteBuffer[pal]));
    ::memset(_pTempBuffer, 0, sizeof(_pTempBuffer));
  }

  uint32_t BeginFill(int16_t x, int16_t y, int16_t w, int16_t h)
  {
    // Open a window onto the LCD
    lib.setAddrWindow(x, y, x + w - 1, y + h - 1);
 #ifdef LCD_LIB_DATA_CMD_BYPASS
    // In the bypass case, after defining the window, send the data cmd, expecting data to follow
    // AND leave CS active
    CS_ACTIVE;
    WriteCmd(LCD_LIB_DATA_CMD_BYPASS);
 #endif    
    _First = true;
    return (uint32_t)w * (uint32_t)h;
  }

  void SendBuffer(uint32_t n, uint16_t* pBuffer)
  {
    // Send n elements of the buffer to the LCD
    while (n)
    {
      // whole or partial buffer
      int16_t size = (n <= kBufferSize)?n:kBufferSize;
      lib.pushColors(pBuffer, size, _First);
      n -= size;
      _First = false;
    }
  }

#ifdef LCD_LIB_DATA_CMD_BYPASS
  void FillColour(uint32_t n, uint16_t rgb)
  {
    // In the bypass case, just send the data
    uint8_t hi = rgb >> 8;
    uint8_t lo = rgb;
    while (n--)
    {
      write_8(hi); WR_STROBE; 
      write_8(lo); WR_STROBE; 
    }
  }
#else
  void FillColour(uint32_t n, uint16_t rgb)
  {
    // Send n copies of the colour to the LCD
    // check palette colour
    for (uint16_t pal = 0; pal < kNumPaletteEntries; pal++)
      if (*_pPaletteBuffer[pal] == rgb)
      {
        SendBuffer(n, _pPaletteBuffer[pal]);
        return;
      }
    // use scratch buffer
    if (*_pTempBuffer != rgb || n > _PrevTempSize)
    {
      // need to fill first
      uint16_t size = (n <= kBufferSize)?n:kBufferSize;
      for (uint16_t i = 0; i < size; i++)
        _pTempBuffer[i] = rgb;
      _PrevTempSize = n;
    }
    SendBuffer(n, _pTempBuffer);
  }
#endif

#ifdef LCD_LIB_DATA_CMD_BYPASS
  void FillByte(uint32_t n, uint8_t b)
  {
    // Send n copies of the 1-byte colour to the LCD
    // In the bypass case, just send the data byte once and strobe it 2n times
    write_8(b);
    while (n--)
    {
      WR_STROBE;
      WR_STROBE;
    }
  }
#else
  void FillByte(uint32_t n, uint8_t b)
  {
    // Send n copies of the 1-byte colour to the LCD
    uint16_t rgb = b | (b << 8);
    FillColour(n, rgb);
  }
#endif

  void SetPalette(uint16_t pal, uint16_t rgb)
  {
    // fill fore/background palette buffer
    if (pal < kNumPaletteEntries)
      for (uint16_t i = 0; i < kBufferSize; i++)
        _pPaletteBuffer[pal][i] = rgb;
  }

  // =================== Touch ===================
// Show touches as red '+'
//#define DBG_TOUCH

  #define XP A1
  #define YP A2
  #define XM  7
  #define YM  6

  ResistiveTouchScreen touch(XP, YP, XM, YM);
  RtsTouchPoint_s lastPoint;

  #define Z_THRESHOLD 0
  #define TOUCH_CALIB_X_MIN 140
  #define TOUCH_CALIB_X_MAX 870
  #define TOUCH_CALIB_Y_MIN 140
  #define TOUCH_CALIB_Y_MAX 870

  int TouchCalibMinX = TOUCH_CALIB_X_MIN;
  int TouchCalibMaxX = TOUCH_CALIB_X_MAX;
  int TouchCalibMinY = TOUCH_CALIB_Y_MIN;
  int TouchCalibMaxY = TOUCH_CALIB_Y_MAX;  
  
  void InitTouch()
  {
    touch.mirrorX(true);
    // These may need tweaking
    touch.setNumSamples(1);       // default is 1
    touch.setThreshold(100);      // default is 100
    touch.setPinSettlingUs(20);   // default is 20us
  }

  RtsTouchPoint_s ReadTouch() 
  {
    // Return a raw touch point
#ifdef LCD_LIB_DATA_CMD_BYPASS
    CS_IDLE;    // temporarily disable the LCD
#endif    
    RtsTouchPoint_s temp = touch.getTouchPoint();
    // restore pins for LCD!
    pinMode(XP, OUTPUT);
    pinMode(XM, OUTPUT);
#ifdef LCD_LIB_DATA_CMD_BYPASS
    CS_ACTIVE;  // re-enable LCD
#endif    
    return temp;
  }

  bool GetTouch(int& x, int& y)
  {
    // true if there's a touch. x & y are oriented
    static bool discardFirst = true;
    RtsTouchPoint_s temp = ReadTouch();
    if (temp.z > Z_THRESHOLD)
    {
      if (discardFirst)
      {
        discardFirst = false;
        return false;
      }
      int rawX = temp.x;
      int rawY = temp.y;
#if defined(LCD_PORTRAIT_TOP)
      // pixel = map(measured ADC,  calib ADC range, calib ADC range,  LCD pixel range, LCD pixel range)
      x = map(rawY, TouchCalibMinY, TouchCalibMaxY, LCD_WIDTH - 1, 0);
      y = map(rawX, TouchCalibMinX, TouchCalibMaxX, LCD_HEIGHT - 1, 0);
#elif defined(LCD_PORTRAIT_BOT) 
      x = map(rawY, TouchCalibMinY, TouchCalibMaxY, 0, LCD_WIDTH - 1);
      y = map(rawX, TouchCalibMinX, TouchCalibMaxX, 0, LCD_HEIGHT - 1);
#elif defined(LCD_LANDSCAPE_LEFT) 
      x = map(rawX, TouchCalibMinX, TouchCalibMaxX, LCD_WIDTH - 1, 0);
      y = map(rawY, TouchCalibMinY, TouchCalibMaxY, 0, LCD_HEIGHT - 1);
#else    
      x = map(rawX, TouchCalibMinX, TouchCalibMaxX, 0, LCD_WIDTH - 1);
      y = map(rawY, TouchCalibMinY, TouchCalibMaxY, LCD_HEIGHT - 1, 0);
#endif
#ifdef DBG_TOUCH    
      //Serial.print(x);Serial.print(",");Serial.println(y);
      FillColour(BeginFill(x, 0, 1, LCD_HEIGHT), RGB(255, 0, 0));
      FillColour(BeginFill(0, y, LCD_WIDTH, 1), RGB(255, 0, 0));
#endif 
      discardFirst = false;
      lastPoint = temp;
      return true;
    }
    return false;
  }

  bool CheckTouch()
  {
    return ReadTouch().z > Z_THRESHOLD;
  }

  void GetLastRawTouch(int& rawX, int& rawY)
  {
    rawX = (int)lastPoint.x;
    rawY = (int)lastPoint.y;
  }

  void SetTouchCalib(int minX, int maxX, int minY, int maxY)
  {
    if (minX < 0)
    {
      // reset!
      TouchCalibMinX = TOUCH_CALIB_X_MIN;
      TouchCalibMaxX = TOUCH_CALIB_X_MAX;
      TouchCalibMinY = TOUCH_CALIB_Y_MIN;
      TouchCalibMaxY = TOUCH_CALIB_Y_MAX;
    }
    else
    {
      TouchCalibMinX = minX;
      TouchCalibMaxX = maxX;
      TouchCalibMinY = minY;
      TouchCalibMaxY = maxY;
    }
  }
};
#endif