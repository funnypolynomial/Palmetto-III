#include <Arduino.h>
#include "RTC.h"

#include "PDA.h"
#include "Database.h"
#include "Time.h"
#include "AppsForm.h"
#include "PrefsApp.h"
#include "tqCDApp.h"
#include "tqPCApp.h"
#include "tqPCGraphicsData.h"

// Bhaskara I's sine approximation, r*sin(t) (t in degrees)
int32_t rsint(int32_t r, int32_t t)
{
  //  r*4L*t*(180L-t)/(40500L - t*(180L-t));
  while (t < 0)
  {
    t += 180;
    r = -r;
  }
  while (t > 180)
  {
    t -= 180;
    r = -r;
  }
  int32_t numerator = r*4L*t*(180L-t);
  int32_t denominator = (40500L - t*(180L-t));
  int32_t result = numerator/denominator;
  // round!
  if (result >= 0)
  {
    if ((numerator % denominator) >= denominator/2)
      result++;
  }
  else
  {
    numerator = abs(numerator);
    denominator = abs(denominator);
    if ((numerator % denominator) >= denominator/2)
      result--;
  }
  return result;
}

int32_t rcost(int32_t r, int32_t t)
{
  return rsint(r, 90L - t);
}

const uint32_t kFramePeriodMS = 100UL;
// numbers are PDA
const int kGameWidth    = FORM_NORMAL_SIZE;
const int kGameHeight   = FORM_NORMAL_SIZE;
const int kPaddleWidth  = 6;
const int kPaddleHeight = 24;
const int kBallSize     = 6;
const int kNetWidth     = 3;
const int kNetRepeat    = 6;
const int kNetX         = (kGameWidth - kNetWidth)/2;
const int kFontCellSize = 5;
const int kFontHeight   = 5; // in cells
const int kFontWidth    = 3; // in cells
const int kHourScoreX   = 35;
const int kMinuteScoreX = 90;
const int kScoreY       = 6;
const int kScoreWidth   = 2*(kFontWidth + 1)*kFontCellSize;
const int kScoreHeight  = kFontHeight*kFontCellSize;
const int kDwellFrames  = 20;
const int kMinBallSpeed = 1;
const int kMaxBallSpeed = 4;
const int kMinBallAngle = 45;
const int kMaxBallAngle = 135;

enum
{
  // PROGMEM static text
  STR_PONGCLOCK,
};

// PROGMEM static labels
const char pMainStaticText_P[] PROGMEM = MSTR("Pong Clock");

TQPCAppForm::TQPCAppForm() :
  Form(FORM_NORMAL_BORDER, FORM_NORMAL_BORDER, FORM_NORMAL_SIZE, FORM_NORMAL_SIZE, false)
{
  rtc.ReadTime(true); // get the date too, for the prng seed
  _24HourMode = ::strchr(PREF_TIME_FORMAT, 'H');
  _LastLosingSide = eNoSide;
#if !defined(DEBUG)
  uint32_t seed = 0UL;
  seed |= rtc.m_Year;       // 0..99
  seed <<= 4;
  seed |= rtc.m_Month;      // 1..12
  seed <<= 5;
  seed |= rtc.m_DayOfMonth; // 1..31
  seed <<= 3;
  seed |= rtc.m_DayOfWeek;  // 1..7 
  seed <<= 5;
  seed |= rtc.m_Hour24;     // 0..23
  seed <<= 5;
  seed |= rtc.m_Minute;     // 0..59
  seed <<= 5;
  seed |= rtc.m_Second;     // 0..59
  // seed is roughly 0bYYYYYMMMMDDDDDWWWhhhhhmmmmmsssss
  ::randomSeed(seed);
#endif
  InitGame();
}

void TQPCAppForm::OnIcon(uint8_t icon)
{
  // If an icon was clicked (Apps, Menu) exit the loop to process
  PDA::ExitLoop(icon);
}

void TQPCAppForm::OnDraw()
{
  // Paint in full
  Form::OnDraw();
  PaintGame();
  _LastFrameMS = ::millis();
}

void TQPCAppForm::OnIdle()
{
  // draw a frame
  uint32_t nowMS = ::millis();
  if (nowMS - _LastFrameMS >= kFramePeriodMS)
  {
    AnimateGame();
    _LastFrameMS = nowMS;
  }
}

// Painting logic
//--------------------------------------
void TQPCAppForm::PaintNet(int fromY, int toY)
{
  // Paint the net, numbers are PDA
  // snap the start/top
  fromY = max(fromY, 0);
  fromY -= fromY % kNetRepeat;
  // snap the end/bottom
  toY += toY % kNetRepeat;
  toY = min(toY, kGameHeight);
  LCD_BEGIN_FILL(PDA2LCD(kNetX), PDA2LCD(fromY), PDA2LCD(kNetWidth), PDA2LCD(toY-fromY));
  bool background = !((fromY / kNetRepeat) % 2);
  if (rtc.m_Hour24 % 2) // flip the on/off pixels hourly, to prevent "burn-in" :-)
    background = !background;
  int y0 = fromY;
  while (y0 < (toY - kNetRepeat))
  {
    PDA_FILL_COLOUR(PDA2LCD(kNetWidth)*PDA2LCD(kNetRepeat), background?SCREEN_BG_COLOUR:SCREEN_FG_COLOUR);
    y0 += kNetRepeat;
    background = !background;
  }
  // last partial repeat
  PDA_FILL_COLOUR(PDA2LCD(kNetWidth)*PDA2LCD(toY - y0), background?SCREEN_BG_COLOUR:SCREEN_FG_COLOUR);
}

void TQPCAppForm::PaintPaddle(tSide side)
{
  // Paint entire paddle column.
  int atY = (side == eLeftHour)?_hourPaddleY:_minutePaddleY;
  LCD_BEGIN_FILL(PDA2LCD(((side == eLeftHour)?0:kGameWidth-kPaddleWidth)), PDA2LCD(0), PDA2LCD(kPaddleWidth), PDA2LCD(kGameHeight));
  PDA_FILL_COLOUR(PDA2LCD(kPaddleWidth)*PDA2LCD(atY), SCREEN_BG_COLOUR);
  PDA_FILL_COLOUR(PDA2LCD(kPaddleWidth)*PDA2LCD(kPaddleHeight), SCREEN_FG_COLOUR);
  PDA_FILL_COLOUR(PDA2LCD(kPaddleWidth)*PDA2LCD(kGameWidth-kPaddleHeight-atY), SCREEN_BG_COLOUR);
}

void TQPCAppForm::PaintBall(bool erase)
{
  // Paint the ball
  PDA_FILL_COLOUR(LCD_BEGIN_FILL(PDA2LCD(_ballX), PDA2LCD(_ballY), PDA2LCD(kBallSize), PDA2LCD(kBallSize)), erase?SCREEN_BG_COLOUR:SCREEN_FG_COLOUR);
  if (erase)
  {
    // redraw things that were damaged
    if ((kNetX - kBallSize) <= _ballX  && _ballX <= (kNetX + kNetWidth))
      PaintNet(_ballY, _ballY + kBallSize); // net
    if ((kScoreY - kBallSize) <= _ballY && _ballY <= (kScoreY + kScoreHeight))
    {
      if ((kHourScoreX - kBallSize) <=_ballX && _ballX <= (kHourScoreX + kScoreWidth))
        PaintScore(eLeftHour, &_DisplayedHour24);
      else if ((kMinuteScoreX - kBallSize) <=_ballX && _ballX <= (kMinuteScoreX + kScoreWidth))
        PaintScore(eRightMinute, &_DisplayedMinute);
    }
  }
}

void TQPCAppForm::PaintScore(tSide side, int* pValue)
{
  // Paint the 2-digit number.
  // digits are 3x5 "cells", cells are 5x5 pixels (PDA)
  // if pValue is non-null, it is used
  int score = (side == eLeftHour)?rtc.m_Hour24:rtc.m_Minute;
  if (pValue)
    score = *pValue;
  bool leading0 = side == eRightMinute;
  if (side == eLeftHour)
  {
    if (_24HourMode)
      leading0 = true;
    else
    {
      score %= 12;
      score = score?score:12;
    }
  }
  int x0 = (side == eLeftHour)?kHourScoreX:kMinuteScoreX;
  int digit = score/10;
  if (!digit && !leading0)
    digit = 0;
  else
    digit++;
  Graphics::Draw1BPP(PDA2LCD(x0), PDA2LCD(kScoreY), kFontWidth, kFontHeight, tqPCGraphicsData::pDigitsImage_P + 5*digit, PDA2LCD(kFontCellSize), SCREEN_FG_COLOUR, SCREEN_BG_COLOUR);
  x0 += (kFontWidth + 1)*kFontCellSize;
  digit = (score % 10) + 1;
  Graphics::Draw1BPP(PDA2LCD(x0), PDA2LCD(kScoreY), kFontWidth, kFontHeight, tqPCGraphicsData::pDigitsImage_P + 5*digit, PDA2LCD(kFontCellSize), SCREEN_FG_COLOUR, SCREEN_BG_COLOUR);
}

// Game logic
//--------------------------------------
void TQPCAppForm::InitGame()
{
  int32_t speed = random(kMinBallSpeed, kMaxBallSpeed);
  int32_t angle = random(kMinBallAngle, kMaxBallAngle);
  _ballX = (kGameWidth - kBallSize)/2;
  _ballY = (kGameHeight - kBallSize)/2;
  _ballXStep = ::rsint(speed, angle);
  _ballYStep = ::rcost(speed, angle);
  if (_ballYStep >= 0 && _ballYStep < kMinBallSpeed)
      _ballYStep = kMinBallSpeed;
  else if (_ballYStep < 0 && _ballYStep > -kMinBallSpeed)
    _ballYStep = -kMinBallSpeed;

  // Serve toward last losing side
  if (_LastLosingSide == eLeftHour)
    _ballXStep = -_ballXStep; // serve to left

  _MissingSide = eNoSide;
  _DisplayedHour24 = rtc.m_Hour24;
  _DisplayedMinute = rtc.m_Minute;
  _hourPaddleY = PaddleY(eLeftHour, NULL);
  _minutePaddleY = PaddleY(eRightMinute, NULL);
  _DwellOnMissCountdown = _DwellOnServeCountdown = 0;
}

void TQPCAppForm::PaintGame()
{
  // Paint all elements
  PaintNet(0, kGameHeight);
  PaintPaddle(eLeftHour);
  PaintPaddle(eRightMinute);
  PaintBall(false);
  PaintScore(eLeftHour);
  PaintScore(eRightMinute);
}

void TQPCAppForm::AnimateGame()
{
  // process a "frame"
  if (_DwellOnMissCountdown)
  {
    // just dwell on the miss a while
    _DwellOnMissCountdown--;
    if (_DwellOnMissCountdown == 0)
    {
      InitGame();
      PaintGame();
      _DwellOnServeCountdown = kDwellFrames;
    }
  }
  else if (_DwellOnServeCountdown)
  {
    // just dwell on the serve a while
    _DwellOnServeCountdown--;
  }
  else
  {
    PaintPaddle(eLeftHour);
    PaintPaddle(eRightMinute);
    PaintBall(true);
    UpdateGame();
    PaintBall(false);
  }
}

void TQPCAppForm::UpdateGame()
{
  // Move/bounce ball and position paddles, update time, etc

  // Step
  _ballX += _ballXStep;
  _ballY += _ballYStep;

  // the ball hits the *edge* on a miss
  int sideWidth = (_MissingSide == eNoSide)?kPaddleWidth:0;

  // Bounce
  if (_ballX <= sideWidth) // left
  {
    _ballX = sideWidth;
    _ballXStep = -_ballXStep;
    CheckHasMissed(eLeftHour);
    CheckShouldMiss(eRightMinute);
    RandomizeBounce();
  }
  else if (_ballX >= kGameWidth - sideWidth - kBallSize) // right
  {
    _ballX = kGameWidth - sideWidth - kBallSize;
    _ballXStep = -_ballXStep;
    CheckHasMissed(eRightMinute);
    CheckShouldMiss(eLeftHour); // bounced off minutes side, approaching hour.  should it miss?
    RandomizeBounce();
  }
  // Bounce
  if (_ballY <= 0)
  {
    _ballY = 0;
    _ballYStep = -_ballYStep;
  }
  else if (_ballY >= kGameHeight - kBallSize)
  {
    _ballY = kGameHeight - kBallSize;
    _ballYStep = -_ballYStep;
  }

  // Paddle
#ifdef PREF_BOTH_SIDES_TRACK
  _hourPaddleY = PaddleY(eLeftHour, &_hourPaddleY);
  _minutePaddleY = PaddleY(eRightMinute, &_minutePaddleY);
#else
  if (_ballXStep < 0)
    _hourPaddleY = PaddleY(eLeftHour, &_hourPaddleY);
  else
    _minutePaddleY = PaddleY(eRightMinute, &_minutePaddleY);
#endif
}

int TQPCAppForm::PaddleY(tSide side, int* pCurrentY)
{
  // Centre the paddle on the ball at y, constrained by top and bottom edges
  // if pCurrentY non-null, goes half way, rather than a huge initial jump
  int y = _ballY + kBallSize/2; // middle of ball
  if (side == _MissingSide)
  {
    // paddle avoids ball!
    // (the paddle missing wasn't part of my original app)
    int offset = kPaddleHeight*((side == eLeftHour)?kGameWidth - _ballX:_ballX)/kGameWidth;
    if (y <= kGameHeight/2)
      y += offset; // paddle below ball
    else
      y -= offset; // paddle above ball
  }
  int newY = y - kPaddleHeight/2; // top of paddle
  newY = constrain(newY, 0, kGameHeight - kPaddleHeight);
  if (pCurrentY && abs(newY - *pCurrentY) > kPaddleHeight) // arbitrary max size
    newY = (newY + *pCurrentY)/2;
  return newY;
}

void TQPCAppForm::CheckShouldMiss(tSide side)
{
  // Ball bounced and is now approaching <side>
  // Should it miss?
  rtc.ReadTime(false);
  bool change = false;
  if (side == eLeftHour)
    change = rtc.m_Minute != _DisplayedMinute; // the hour side should miss (minute should gain a point) if minute has changed
  else
    change = rtc.m_Hour24 != _DisplayedHour24;
  _MissingSide = change?side:eNoSide;
}

void TQPCAppForm::CheckHasMissed(tSide side)
{
  // Ball has hit side, was it a miss?
  if (side == _MissingSide)
  {
    _DwellOnMissCountdown = kDwellFrames; // yes. dwell then serve
    _LastLosingSide = side;
  }
}

void TQPCAppForm::RandomizeBounce()
{
  // Randomize the bounce off a paddle a little, bump boring loops
  int r = ::random(100);
  if (r <= 10 && _ballYStep > 0) // 10% of downward bounces
  {
    if (r % 2)  // flatter
      _ballYStep = (_ballYStep > kMinBallSpeed)?_ballYStep - 1:_ballYStep;
    else        // steeper
      _ballYStep = (_ballYStep < kMaxBallSpeed)?_ballYStep + 1:_ballYStep;
  }
}

//--------------------------------------
// About form text
const char pAboutStaticText_P[] PROGMEM = MSTR("About Pong Clock") MSTR("Triquetral Software") MSTR("Pong Clock") MSTR("Version 1.00") MSTR("Mark Wilson, 2010");
void TQPCAppForm::RunForm()
{
  // Run the form
  uint8_t res = 0;
  while (PDA::_LoopExitCode != ID_APPS_ICON)
  {
    {
      TQPCAppForm tqYV;
      res = PDA::FormLoop(&tqYV);
    }
    if (res == ID_MENU_ICON)
      RunTQAboutForm(pAboutStaticText_P, NULL);
  }
}

void* TQPCAppForm::AppFunc(AppsForm::tAppAction action)
{
  // Perform the app func actions
  switch (action)
  {
  case AppsForm::eAppInit:
  {
    break;
  }
  case AppsForm::eAppName:
    return (void*)Text::MSTR_StrN(pMainStaticText_P, STR_PONGCLOCK);
  case AppsForm::eAppIcon:
    return (void*)tqPCGraphicsData::pTQPCImage_P;
  case AppsForm::eAppRun:
    RunForm();
    break;
  default:
    break;
  }
  return NULL;
}
