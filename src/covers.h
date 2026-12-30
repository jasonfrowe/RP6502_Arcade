#ifndef COVERS_H
#define COVERS_H

#include <stdbool.h>
#include <stdint.h>

void covers_init(void);
void covers_show(uint8_t section, uint8_t item); // At once, without sliding
void covers_move(int8_t by);                     // 1 or -1
uint8_t covers_item(void);                       // The one in the middle, within its section
void covers_frame(uint8_t frames);
bool covers_load(void); // Reads a piece. False if there's nothing to read

#endif
