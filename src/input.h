#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

typedef enum {
    ACTION_NONE,
    ACTION_LEFT,
    ACTION_RIGHT,
    ACTION_PREVIOUS, // Section
    ACTION_NEXT,
    ACTION_PLAY,
    ACTION_LIKE,
    ACTION_BACK,
    ACTION_MENU,
    ACTION_LEAVE, // Asks first. In the question it's BACK
} action_t;

void input_init(void);
uint8_t input_read(uint8_t frames); // Once a frame. Left and right repeat when held

#endif
