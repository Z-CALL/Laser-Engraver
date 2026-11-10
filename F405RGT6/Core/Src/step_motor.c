#include "step_motor.h"

static uint32_t s_half_ticks[MOTION_RAMP_TABLE_STEPS + 1U];
static uint32_t s_ramp_steps, s_timer_hz;
static uint8_t s_configured;

/* Integer square root is used only when preparing the table, never in TIM2. */
static uint32_t motion_sqrt(uint64_t value)
{
    uint64_t root = 0U, bit = (uint64_t)1U << 62;
    while (bit > value) bit >>= 2;
    while (bit != 0U) {
        if (value >= root + bit) {
            value -= root + bit;
            root = (root >> 1) + bit;
        } else root >>= 1;
        bit >>= 2;
    }
    return (uint32_t)root;
}

uint8_t MotionProfile_Configure(uint32_t timer_hz, uint32_t nominal_half_ticks,
                               uint16_t percent, uint32_t start_pps,
                               uint32_t acceleration_pps2)
{
    uint32_t i, cruise_pps, cruise_ticks;
    uint64_t start_squared, delta, ramp_steps;
    s_configured = 0U;
    if (timer_hz == 0U || nominal_half_ticks == 0U || percent == 0U ||
        percent > 100U || start_pps == 0U || acceleration_pps2 == 0U) return 0U;
    /* Percentages can only reduce the existing maximum scan speed. */
    delta = ((uint64_t)nominal_half_ticks * 100U + percent - 1U) / percent;
    if (delta > 0x7FFFFFFFU) return 0U;
    cruise_ticks = (uint32_t)delta;
    cruise_pps = (uint32_t)((uint64_t)timer_hz / (2ULL * cruise_ticks));
    if (cruise_pps == 0U) return 0U;
    if (start_pps > cruise_pps) start_pps = cruise_pps;
    start_squared = (uint64_t)start_pps * start_pps;
    delta = (uint64_t)cruise_pps * cruise_pps - start_squared;
    ramp_steps = (delta + 2ULL * acceleration_pps2 - 1U) / (2ULL * acceleration_pps2);
    s_ramp_steps = ramp_steps > MOTION_RAMP_TABLE_STEPS
                 ? MOTION_RAMP_TABLE_STEPS : (uint32_t)ramp_steps;
    /* If the ramp exceeds the table, cap the reachable speed rather than
       silently increasing acceleration. v(n)^2 = v(start)^2 + 2*a*n. */
    for (i = 0U; i <= s_ramp_steps; ++i) {
        uint32_t rate = motion_sqrt(start_squared + 2ULL * acceleration_pps2 * i);
        uint32_t ticks;
        if (rate > cruise_pps) rate = cruise_pps;
        ticks = (uint32_t)(((uint64_t)timer_hz + 2ULL * rate - 1U) / (2ULL * rate));
        if (ticks < cruise_ticks) ticks = cruise_ticks;
        s_half_ticks[i] = ticks;
    }
    s_timer_hz = timer_hz;
    s_configured = 1U;
    return 1U;
}

uint8_t MotionProfile_IsConfigured(void) { return s_configured; }
void MotionProfile_Reset(motion_profile *profile)
{
    profile->ramp_index = 0U;
    profile->started = 0U;
}
uint32_t MotionProfile_StartTicks(void) { return s_half_ticks[0]; }

uint32_t MotionProfile_NextTicks(motion_profile *profile, uint32_t remaining_steps)
{
    uint32_t limit = remaining_steps > 0U ? remaining_steps - 1U : 0U;
    if (limit > s_ramp_steps) limit = s_ramp_steps;
    if (profile->started && profile->ramp_index < s_ramp_steps) ++profile->ramp_index;
    if (profile->ramp_index > limit) profile->ramp_index = limit;
    profile->started = 1U;
    return s_half_ticks[profile->ramp_index];
}

uint32_t MotionProfile_MoveBudgetMs(uint32_t steps)
{
    uint64_t ticks, milliseconds;
    if (!s_configured) return 0U;
    ticks = 2ULL * steps * s_half_ticks[s_ramp_steps] +
            4ULL * s_ramp_steps * s_half_ticks[0];
    milliseconds = (ticks * 1000U + s_timer_hz - 1U) / s_timer_hz;
    /* Includes microsecond rounding and software overhead of blocking moves. */
    milliseconds += (uint64_t)steps / 100U + 2000U;
    return milliseconds > 0x7FFFFFFFU ? 0x7FFFFFFFU : (uint32_t)milliseconds;
}

void MotionLine_Init(motion_line *line, uint32_t x_steps, uint32_t y_steps)
{
    line->x_steps = x_steps; line->y_steps = y_steps;
    line->total = x_steps > y_steps ? x_steps : y_steps;
    line->completed = line->x_error = line->y_error = 0U;
}

uint8_t MotionLine_Next(motion_line *line)
{
    uint8_t axes = 0U;
    if (line->completed >= line->total) return 0U;
    line->x_error += line->x_steps;
    line->y_error += line->y_steps;
    if (line->x_error >= line->total) { line->x_error -= line->total; axes |= 1U; }
    if (line->y_error >= line->total) { line->y_error -= line->total; axes |= 2U; }
    ++line->completed;
    return axes;
}

