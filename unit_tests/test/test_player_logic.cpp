#include <unity.h>
#include "PlayerLogic.hpp"

void setUp(void) {}
void tearDown(void) {}

// Volume
void test_volume_up_adds_10(void) {
  TEST_ASSERT_EQUAL_UINT8(60, logic::volumeUp(50));
}
void test_volume_up_stops_at_100(void) {
  TEST_ASSERT_EQUAL_UINT8(100, logic::volumeUp(100));
}
void test_volume_down_subtracts_10(void) {
  TEST_ASSERT_EQUAL_UINT8(40, logic::volumeDown(50));
}
void test_volume_down_stops_at_0(void) {
  TEST_ASSERT_EQUAL_UINT8(0, logic::volumeDown(0));
}
void test_dfp_volume_50_maps_to_15(void) {
  TEST_ASSERT_EQUAL_UINT8(15, logic::dfpVolume(50));
}
void test_dfp_volume_100_maps_to_30(void) {
  TEST_ASSERT_EQUAL_UINT8(30, logic::dfpVolume(100));
}

// Playlist navigation
void test_next_moves_forward(void) {
  TEST_ASSERT_EQUAL_INT(2, logic::nextIndex(1, 4));
}
void test_next_wraps_to_first(void) {
  TEST_ASSERT_EQUAL_INT(0, logic::nextIndex(3, 4));
}
void test_prev_moves_back(void) {
  TEST_ASSERT_EQUAL_INT(0, logic::prevIndex(1, 4));
}
void test_prev_wraps_to_last(void) {
  TEST_ASSERT_EQUAL_INT(3, logic::prevIndex(0, 4));
}

// Middle button (play, pause, resume)
void test_play_from_idle_starts_track(void) {
  TEST_ASSERT_TRUE(logic::playAction(logic::PlayState::IDLE, false) == logic::PlayAction::START);
}
void test_play_while_playing_pauses(void) {
  TEST_ASSERT_TRUE(logic::playAction(logic::PlayState::PLAYING, true) == logic::PlayAction::PAUSE);
}
void test_play_while_paused_same_file_resumes(void) {
  TEST_ASSERT_TRUE(logic::playAction(logic::PlayState::PAUSED, true) == logic::PlayAction::RESUME);
}
void test_play_while_paused_other_file_starts_new(void) {
  TEST_ASSERT_TRUE(logic::playAction(logic::PlayState::PAUSED, false) == logic::PlayAction::START);
}

// Track numbers
void test_track_number_from_file_name(void) {
  TEST_ASSERT_EQUAL_INT(3, logic::trackNumber("0003.mp3"));
}
void test_track_number_rejects_non_track_name(void) {
  TEST_ASSERT_EQUAL_INT(0, logic::trackNumber("dog.mp3"));
}

// Runs all 16 tests. Needed here because the native runner does not
// generate main() in this setup.
int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_volume_up_adds_10);
  RUN_TEST(test_volume_up_stops_at_100);
  RUN_TEST(test_volume_down_subtracts_10);
  RUN_TEST(test_volume_down_stops_at_0);
  RUN_TEST(test_dfp_volume_50_maps_to_15);
  RUN_TEST(test_dfp_volume_100_maps_to_30);
  RUN_TEST(test_next_moves_forward);
  RUN_TEST(test_next_wraps_to_first);
  RUN_TEST(test_prev_moves_back);
  RUN_TEST(test_prev_wraps_to_last);
  RUN_TEST(test_play_from_idle_starts_track);
  RUN_TEST(test_play_while_playing_pauses);
  RUN_TEST(test_play_while_paused_same_file_resumes);
  RUN_TEST(test_play_while_paused_other_file_starts_new);
  RUN_TEST(test_track_number_from_file_name);
  RUN_TEST(test_track_number_rejects_non_track_name);
  return UNITY_END();
}