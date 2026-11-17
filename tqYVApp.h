#pragma once
// The YearView app form

// If defined, date is show at bottom of screen
#define PREF_TQYV_SHOW_DATE

// If defined, week starts on Sunday, otherwise Monday
#define PREF_TQYV_FIRST_DAY_OF_WEEK_SUNDAY

// If defined it is a list of <date, month> pairs denoting special
// events which will be highlighted in the calendar.
// This is inserted as an array of bytes. 
//                                  Date   Month
#define PREF_TQYV_EVENTS_DATE_MONTH   13,    3, /* Retired  */ \
                                      25,   12, /* Xmas     */

struct TQYVAppForm :Form
{
  TQYVAppForm();

  Title _TITLE;
  int _thisYear = 2026;
  int _thisMonth = 1;
  int _thisDayOfMonth = 1;
  int _SecondsCounter = 0;

  void OnIcon(uint8_t icon) override;
  const char* GetText(tResID id, bool& progmem) override;
  void OnDraw() override;
  void OnSecond() override;

  void GetDate();
  void PaintMonth(int month, int& dayOfWeek, int& todayDayOfWeek);
  void PaintCalendar();

  static void* AppFunc(AppsForm::tAppAction action);
  static void RunForm();
};
