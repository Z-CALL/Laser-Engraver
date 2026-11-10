#ifndef __BLUETOOTH_H
#define __BLUETOOTH_H

#include <stdint.h>

/* Main-loop protocol engine and TIM2 pixel-boundary gate. */
void BT_Run(void);
uint8_t BT_MotionReady(void);

#endif
