/* The sprite shapes Bit Jumper uses. */
#ifndef DECK_H
#define DECK_H

#include <stdint.h>

enum {
    SPR_RUNNER = 0,          /* three frames                                */
    SPR_ICE = 3, SPR_BOLT, SPR_SHIELD, SPR_CART,
    SPR_SHAPES
};

extern uint8_t sprite_data[SPR_SHAPES * 64];

#endif
