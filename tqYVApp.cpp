#include <Arduino.h>
#include "RTC.h"

#include "PDA.h"
#include "Database.h"
#include "Time.h"
#include "AppsForm.h"
#include "PrefsApp.h"
#include "tqCDApp.h"
#include "tqCDGraphicsData.h"
#include "tqYVApp.h"
#include "tqYVGraphicsData.h"

enum
{
  // PROGMEM static text
  STR_YEARVIEW,
};

// PROGMEM static labels
const char pMainStaticText_P[] PROGMEM = MSTR("Year View");

TQYVAppForm::TQYVAppForm() :
  Form(FORM_NORMAL_BORDER, FORM_NORMAL_BORDER, FORM_NORMAL_SIZE, FORM_NORMAL_SIZE, false),
  _TITLE(STR_YEARVIEW)
{
  _SecondsCounter = 0;
  rtc.ReadTime(true);
  GetDate();
}

void TQYVAppForm::OnIcon(uint8_t icon)
{
  // If an icon was clicked (Apps, Menu) exit the loop to process
  PDA::ExitLoop(icon);
}

const char* TQYVAppForm::GetText(tResID id, bool& progmem)
{
  // Text for title
  progmem = true;
  return Text::MSTR_StrN(pMainStaticText_P, id);
}

void TQYVAppForm::OnDraw()
{
  // Draw the title and calendar
  Form::OnDraw();
  PaintCalendar();
}

void TQYVAppForm::OnSecond()
{
  // Count seconds. Every (elpased) hour, check the date and update calendar if different
  _SecondsCounter++;
  if (_SecondsCounter > 3600)
  {
    _SecondsCounter = 0;
    rtc.ReadTime(true);
    if (_thisYear       != (2000 + rtc.m_Year)  ||
        _thisMonth      != rtc.m_Month          ||
        _thisDayOfMonth != rtc.m_DayOfMonth)
    {
      GetDate();
      PaintCalendar();
    }
  }
}

void TQYVAppForm::GetDate()
{
  // Get the current date from the RTC
  _thisYear = 2000 + rtc.m_Year;
  _thisMonth = rtc.m_Month;
  _thisDayOfMonth = rtc.m_DayOfMonth;
}


// Painting logic
//--------------------------------------
enum tTiles 
{ 
  // the order is a little weird, but from the original app
  LetterJ, LetterM, LetterF, LetterA, LetterS, LetterO, LetterN, LetterD,
  InvalidDay, PastDay, FutureEvent, PastEvent, Today, TodayEvent, FutureDay
};

// todo "abcegloprtuv"
// We just use the first letter of the month         Jan      Feb      Mar      Apr      May      Jun      Jul      Aug      Sep      Oct      Nov      Dec
const uint8_t pMonthLetterTiles_P[] PROGMEM = {LetterJ, LetterF, LetterM, LetterA, LetterM, LetterJ, LetterJ, LetterA, LetterS, LetterO, LetterN, LetterD};

#define CAL_ORG_X     4
#define CAL_ORG_Y     (Title::kTitleHeight + 4)
#define TILE_WIDTH    6
#define TILE_HEIGHT   5
#define MONTH_WIDTH   36
#define MONTH_HEIGHT  39
#define MONTH_GAP_X   3
#define MONTH_GAP_Y   1
#define MONTH_NAME_DX 15
#define MONTH_ROWS    6
#define MONTH_COLS    7

#define REF_YEAR 2026
// 0 = Mon, Sun = 6
#define REF_FIRST_DAY_OF_YEAR 3 // Thu, 1 Jan 2026

// About form text
const char pAboutStaticText_P[] PROGMEM = MSTR("About Year View") MSTR("Triquetral Software") MSTR("Year View") MSTR("Version 1.00a") MSTR("Copyright \xA9 Mark Wilson, 2001"); // 0xA9 is (c).  I don't consider this copyright any more!
// Show the day
const char pDaysText_P[] PROGMEM = MSTR("Mon") MSTR("Tue") MSTR("Wed") MSTR("Thu") MSTR("Fri") MSTR("Sat") MSTR("Sun");
// Can't do years before refernce
const char pBadYearText_P[] PROGMEM = "Invalid Year";

// Special events
#ifdef PREF_TQYV_EVENTS_DATE_MONTH
const byte pEventsDateMonth_P[] PROGMEM = 
{
  PREF_TQYV_EVENTS_DATE_MONTH
};

bool IsEvent(int month, int date)
{
  // True if the date is a special event
  for (int event = 0; event < (int)sizeof(pEventsDateMonth_P)/2; event++)
    if (date  == pgm_read_byte(pEventsDateMonth_P + 2*event) && 
        month == pgm_read_byte(pEventsDateMonth_P + 2*event + 1))
      return true;
  return false;
}
#else
bool IsEvent(int , int )
{
  // No special events
  return false;
}
#endif

void TQYVAppForm::PaintMonth(int month, int& dayOfWeek, int& todayDayOfWeek)
{
  // Paint the given month
  // updates rolling dayOfWeek
  // fills-in todayDayOfWeek with day or week for today's date
  int DaysInMonth = Time::DaysInMonth(month, _thisYear);
  month--;
  int x0 = CAL_ORG_X + (month % 4)*(MONTH_WIDTH + MONTH_GAP_X);
  int y0 = CAL_ORG_Y + (month / 4)*(MONTH_HEIGHT + MONTH_GAP_Y);
  // Top frame
  Graphics::DrawFrame(CtrlX_LCD(x0), CtrlY_LCD(y0 + 3), PDA2LCD(MONTH_WIDTH), PDA2LCD(6), SCREEN_FG_COLOUR, SCREEN_BG_COLOUR, false, LCD_SCALE);
  // Month name (letter)
  tTiles tile = (tTiles)pgm_read_byte(pMonthLetterTiles_P + month);
  Graphics::FillRect(CtrlX_LCD(x0 + MONTH_NAME_DX), CtrlY_LCD(y0), PDA2LCD((tile == LetterM)?TILE_WIDTH + 1:TILE_WIDTH), PDA2LCD(7), SCREEN_FG_COLOUR, SCREEN_BG_COLOUR);
  Graphics::Draw1BPP(CtrlX_LCD(x0 + MONTH_NAME_DX + 1), CtrlY_LCD(y0 + 1), (tile == LetterM)?TILE_WIDTH:TILE_WIDTH - 1, TILE_HEIGHT, tqYVGraphicsData::pTilesImage_P + tile*TILE_HEIGHT, LCD_SCALE, SCREEN_FG_COLOUR, SCREEN_BG_COLOUR);
  // tracks the "date" for each cell in the month grid values <= 0 are initial N/A's, value > DaysInMonth are final N/A's. Otherwise the actual date of the cell:
  int dayCounter; 
  // Week-day bar
#ifdef PREF_TQYV_FIRST_DAY_OF_WEEK_SUNDAY
  dayCounter = -dayOfWeek;
  if (dayCounter == -6)
    dayCounter = 1; // Sunday is a special case
  Graphics::DrawLine(CtrlX_LCD(x0 + TILE_WIDTH - 1), CtrlY_LCD(y0 + 7), PDA2LCD(MONTH_WIDTH - 2*(TILE_WIDTH - 1)), true, SCREEN_FG_COLOUR, SCREEN_BG_COLOUR, false, LCD_SCALE);
#else
  dayCounter = -dayOfWeek + 1;
  Graphics::DrawLine(CtrlX_LCD(x0), CtrlY_LCD(y0 + 7), PDA2LCD(MONTH_WIDTH - 2*(TILE_WIDTH - 1)), true, SCREEN_FG_COLOUR, SCREEN_BG_COLOUR, false, LCD_SCALE);
#endif

  month++;
  // Draw the day tiles
  int lastValidX, lastValidY, lastValidTile = InvalidDay;
  for (int row = 0; row < MONTH_ROWS; row++)
  {
    if (dayCounter > DaysInMonth)
      break; // actually, don't draw trailing N/A cells, not in original, probably
    for (int col = 0; col < MONTH_COLS; col++)
    {
      if (dayCounter > DaysInMonth)
        break;
      int x = x0 + col*(TILE_WIDTH - 1);
      int y = y0 + row*TILE_HEIGHT + 9;
      tile = InvalidDay;
      bool isEvent = IsEvent(month, dayCounter);
      if (isEvent)
        isEvent = true;
      if (dayCounter <= 0 || dayCounter > DaysInMonth)
        tile = InvalidDay;
      else if (dayCounter == _thisDayOfMonth && month == _thisMonth)
      {
        tile = isEvent?TodayEvent:Today;
        todayDayOfWeek = (dayOfWeek % 7);
      }
      else if ((dayCounter < _thisDayOfMonth && month == _thisMonth) || (month < _thisMonth))
        tile = isEvent?PastEvent:PastDay;
      else
        tile = isEvent?FutureEvent:FutureDay;
      if (tile != InvalidDay)
      {
        dayOfWeek++;
        lastValidX = x;
        lastValidY = y;
        lastValidTile = tile;
      }
      // Not very efficient, there's some overlap
      Graphics::Draw1BPP(CtrlX_LCD(x), CtrlY_LCD(y), TILE_WIDTH, TILE_HEIGHT, tqYVGraphicsData::pTilesImage_P + tile*TILE_HEIGHT, LCD_SCALE, SCREEN_FG_COLOUR, SCREEN_BG_COLOUR);
      dayCounter++;
    }
  }
  if (lastValidTile != InvalidDay)  // redraw last valid day to fix the RHS
    Graphics::Draw1BPP(CtrlX_LCD(lastValidX), CtrlY_LCD(lastValidY), TILE_WIDTH, TILE_HEIGHT, tqYVGraphicsData::pTilesImage_P + lastValidTile*TILE_HEIGHT, LCD_SCALE, SCREEN_FG_COLOUR, SCREEN_BG_COLOUR);
  dayOfWeek %= 7;
}

void TQYVAppForm::PaintCalendar()
{
  // Paint the entire calendar
  tFontID font = BoldFont;
  int todayDayOfWeek = -1;
  if (_thisYear >= REF_YEAR)
  {
    int dayOfWeek = REF_FIRST_DAY_OF_YEAR;
    int year = REF_YEAR;
    while (year < _thisYear)
      dayOfWeek += Time::DaysInYear(year++);
    dayOfWeek %= 7;
    for (int month = 1; month <= 12; month++)
      PaintMonth(month, dayOfWeek, todayDayOfWeek);
  }
  else
  {
    // Can't deal with years before reference
    ::strcpy_P(Form::_pTextBuffer, pBadYearText_P);
    Text::Draw(font, (LCD_WIDTH - Text::StringWidth(font, Form::_pTextBuffer))/2, PDA2LCD(FORM_NORMAL_SIZE/2), Form::_pTextBuffer, SCREEN_FG_COLOUR, SCREEN_BG_COLOUR);
  }
#ifdef PREF_TQYV_SHOW_DATE
  // (the date wasn't shown in my original (incomplete) app)
  if (todayDayOfWeek != -1)
  {
    ::strcpy_P(Form::_pTextBuffer, Text::MSTR_StrN(pDaysText_P, todayDayOfWeek));
    ::strcat(Form::_pTextBuffer, " ");
  }
  else
    Form::_pTextBuffer[0] = 0;
  Text::FormatDate(_thisYear, _thisMonth, _thisDayOfMonth, Form::_pTextBuffer + ::strlen(Form::_pTextBuffer));
  Text::Draw(font, (LCD_WIDTH - Text::StringWidth(font, Form::_pTextBuffer))/2, PDA2LCD(FORM_NORMAL_SIZE - Text::FontHeight(font) - 2), Form::_pTextBuffer, SCREEN_FG_COLOUR, SCREEN_BG_COLOUR);
#endif
}
//--------------------------------------

void TQYVAppForm::RunForm()
{
  // Run the form
  uint8_t res = 0;
  while (PDA::_LoopExitCode != ID_APPS_ICON)
  {
    {
      TQYVAppForm tqYV;
      res = PDA::FormLoop(&tqYV);
    }
    if (res == ID_MENU_ICON)
      RunTQAboutForm(pAboutStaticText_P, tqCDGraphicsData::pURLImage_P);
  }
}

void* TQYVAppForm::AppFunc(AppsForm::tAppAction action)
{
  // Perform the app func actions
  switch (action)
  {
  case AppsForm::eAppInit:
  {
    break;
  }
  case AppsForm::eAppName:
    return (void*)Text::MSTR_StrN(pMainStaticText_P, STR_YEARVIEW);
  case AppsForm::eAppIcon:
    return (void*)tqYVGraphicsData::pTQYVImage_P;
  case AppsForm::eAppRun:
    RunForm();
    break;
  default:
    break;
  }
  return NULL;
}
