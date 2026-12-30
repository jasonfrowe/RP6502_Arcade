#ifndef SOUND_H
#define SOUND_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { SOUND_MOVE, SOUND_SECTION, SOUND_LIKE, SOUND_UNLIKE, SOUND_PLAY } sound_t;

void sound_init(void);
void sound_start(sound_t sound);
bool sound_frame(uint8_t frames); // False when it has ended

#endif
