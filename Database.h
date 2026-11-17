#pragma once
// Just a simple layer onto EEPROM for persistent storage

// Note:
//   Currently the memory is allocated as 2 256-byte pages:
//     * CountDown (tqCD) starting at byte 0 (actually 8)
//     * Prefs (pref) starting at byte 256
//   YearView (tqYV) and PongClock (tqPC) have no persistent settings.

namespace Database
{
  // Reads Size EEPROM bytes, starting at EEPROM[idx] into pData. Increments idx
  void Read(uint16_t& idx, uint8_t* pData, size_t Size);
  // Writes Size EEPROM bytes, starting at EEPROM[idx] from pData. Increments idx
  void Write(uint16_t& idx, uint8_t* pData, size_t Size);
};
