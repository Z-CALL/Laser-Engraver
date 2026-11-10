#ifndef __STEP_MOTOR_H
#define __STEP_MOTOR_H

#include <stdint.h>

/* Full STEP pulses, not GPIO toggles. Build once with the timer stopped. */
#define MOTION_RAMP_TABLE_STEPS 2048U
typedef struct {
    uint32_t ramp_index;
    uint8_t started;
} motion_profile;

typedef struct {
    uint32_t x_steps, y_steps, total, completed;
    uint32_t x_error, y_error;
} motion_line;

uint8_t MotionProfile_Configure(uint32_t timer_hz, uint32_t nominal_half_ticks,
                               uint16_t percent, uint32_t start_pps,
                               uint32_t acceleration_pps2);
uint8_t MotionProfile_IsConfigured(void);
void MotionProfile_Reset(motion_profile *profile);
uint32_t MotionProfile_StartTicks(void);
uint32_t MotionProfile_NextTicks(motion_profile *profile, uint32_t remaining_steps);
uint32_t MotionProfile_MoveBudgetMs(uint32_t steps);
void MotionLine_Init(motion_line *line, uint32_t x_steps, uint32_t y_steps);
/* One full pulse on X=bit0 / Y=bit1, using coordinated Bresenham stepping. */
uint8_t MotionLine_Next(motion_line *line);

#endif
