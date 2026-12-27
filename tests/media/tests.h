// SPDX-License-Identifier: MIT
//
// All tests; main.cpp has the list with their names.
#pragma once

// address_test.cpp
void test_join_url();
void test_header_value();

// hls_playlist_test.cpp
void test_playlist_kinds();
void test_choice_of_quality();
void test_separate_sound();
void test_segments();
void test_ranges_and_init_sections();
void test_keys();
void test_live_playlist();

// player_test.cpp
void test_plays_to_the_end();
void test_pause_and_seek();
void test_held();
void test_loop();
void test_hidden();
void test_slow_processor();
void test_broken_connections();
void test_errors();

// player_hls_test.cpp
void test_discontinuity();
void test_sound_in_own_files();
void test_sound_ends_early();
void test_encrypted();
void test_live();
