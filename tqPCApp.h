#pragma once
// The Pong Clock app form

// If defined, both paddles track the ball. Otherwise just the one the ball is approaching
//#define PREF_BOTH_SIDES_TRACK

struct TQPCAppForm:Form
{
  TQPCAppForm();

  void OnIcon(uint8_t icon) override;
  void OnDraw() override;
  void OnIdle() override;

  enum tSide {eLeftHour, eRightMinute, eNoSide};
  void PaintNet(int fromY, int toY);
  void PaintPaddle(tSide side);
  void PaintBall(bool erase);
  void PaintScore(tSide side, int* pValue = NULL);

  void InitGame();
  void PaintGame();
  void AnimateGame();
  void UpdateGame();
  int PaddleY(tSide side, int* pCurrentY);
  void CheckShouldMiss(tSide side);
  void CheckHasMissed(tSide side);
  void RandomizeBounce();

  // mode determined from PREF_TIME_FORMAT
  bool _24HourMode;

  int _ballX; // ball pos
  int _ballY;
  int _ballXStep; // ball movement
  int _ballYStep;
  int _hourPaddleY; // paddle pos
  int _minutePaddleY;
  int _DisplayedHour24; // current display
  int _DisplayedMinute;
  tSide _MissingSide; // side which should miss the ball
  tSide _LastLosingSide; // side which lost
  int _DwellOnMissCountdown; // frames to wait showing the miss
  int _DwellOnServeCountdown; // frames to wait showing the serve
  uint32_t _LastFrameMS;

  static void* AppFunc(AppsForm::tAppAction action);
  static void RunForm();
};
