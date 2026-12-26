/* The big shared variables, in the RAM under the KERNAL. See shell64.h. */
#include "shell64.h"

Campaign camp;
Mission mis;
BitJumperConfig deck_cfg;
uint8_t deck_why, deck_auto, deck_played, job_resume;
uint8_t music_off, saved_game, fresh_hub;
char log_text[3][40];
