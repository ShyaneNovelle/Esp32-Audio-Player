#pragma once
#include <cstdint>
#include <cstdlib>

// Hardware-independent decision logic. Nothing here touches GPIO, UART,
// or the flash, so it can be compiled and tested on the PC.
namespace logic {

enum class PlayState : uint8_t { IDLE, PLAYING, PAUSED };
enum class PlayAction : uint8_t { START, PAUSE, RESUME };

// Volume on the 0-100 scale, changed in steps of 10 and kept in range
inline uint8_t volumeUp(uint8_t v) {
  return v < 100 ? static_cast<uint8_t>(v + 10) : v;
}
inline uint8_t volumeDown(uint8_t v) {
  return v > 0 ? static_cast<uint8_t>(v - 10) : v;
}

// The DFPlayer accepts 0-30, so the 0-100 scale is converted
inline uint8_t dfpVolume(uint8_t v) {
  return static_cast<uint8_t>((v * 30 + 50) / 100);
}

// Playlist position with wraparound
inline int nextIndex(int pos, int count) { return (pos + 1) % count; }
inline int prevIndex(int pos, int count) { return (pos + count - 1) % count; }

// What the middle button does in playlist mode
inline PlayAction playAction(PlayState s, bool sameFile) {
  if (s == PlayState::PLAYING) return PlayAction::PAUSE;
  if (s == PlayState::PAUSED && sameFile) return PlayAction::RESUME;
  return PlayAction::START;
}

// Track number from a name such as "0003.mp3". Returns 0 when there is no number.
inline int trackNumber(const char *fileName) { return std::atoi(fileName); }

}  // namespace logic