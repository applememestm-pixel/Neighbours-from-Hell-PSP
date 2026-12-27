#ifndef CEZEOS_INTRO_H
#define CEZEOS_INTRO_H
/* Call once after graphics and controls initialize, before the game's menu.
   Return 1 if shown, 0 if the optional atlas could not be loaded. */
int cezeos_intro_play(const char *atlas_path, unsigned int *consumed);
#endif
