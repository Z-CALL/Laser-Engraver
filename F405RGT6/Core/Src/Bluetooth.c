#include "main.h"
#include "usart.h"
#include "oled.h"

/* v2: 55 cmd gray AA downstream; 33 cmd gray CC after exposure.
 * Startup requests pipeline up to 16 points. Once running, each report grants
 * exactly one replacement point. There is deliberately no last-frame retry.
 */
#define BT_CAPACITY       1024U
#define BT_REQUEST_WINDOW 16U
#define BT_RESUME_POINTS  64U
#define BT_TIMEOUT_MS     5000U
#define BT_ABORT          0x99U
#define BT_ERROR          0x10U

typedef enum {
    BT_WAIT, BT_CONFIG, BT_POSITION, BT_PREFILL, BT_RUNNING, BT_DRAIN, BT_FAILED
} bt_state;
static bt_state s_state;
static volatile uint8_t s_running, s_point_active, s_paused;
static volatile uint32_t s_total;
static uint32_t s_completed, s_requests, s_last_rx, s_deadline, s_ready_ms;
static uint8_t s_cfg_index, s_cfg_pending, s_error_sent, s_rehome, s_had_job;
static uint8_t s_frame[4], s_frame_len, s_cmd, s_gray, s_exposure_done;
static uint16_t s_cfg[5];
static int8_t s_alarm_id = -1;
static uint32_t bt_available(void);
#if MOTION_PROFILE_ENABLE
static motion_profile s_motion_profile;
static uint8_t s_motion_axis;
static uint32_t bt_timer_hz(void)
{
    uint32_t clock = HAL_RCC_GetPCLK1Freq();
    return HAL_RCC_GetHCLKFreq() == clock ? clock : clock * 2U;
}

static void bt_motion_reset(void)
{
    MotionProfile_Reset(&s_motion_profile);
    s_motion_axis = 0U;
}

static void bt_motion_prepare(void)
{
    const uint32_t pulses = STEP_DIVIDE * 3U;
    uint8_t axis = y.lock ? 2U : 1U;
    uint32_t edges = y.lock ? y.divide_step : x.divide_step;
    uint32_t remaining;
    if ((edges & 1U) != 0U) return; /* Keep each STEP high/low pair equal. */
    if (axis != s_motion_axis) {
        MotionProfile_Reset(&s_motion_profile);
        s_motion_axis = axis;
    }
    if (y.lock) remaining = pulses - edges / 2U;
    else {
        uint32_t available = bt_available();
        uint32_t row_points = x.all_point - x.cur_point;
        if (available < row_points) row_points = available;
        remaining = row_points * pulses - edges / 2U;
    }
    if (remaining != 0U) {
        uint32_t ticks = MotionProfile_NextTicks(&s_motion_profile, remaining);
        __HAL_TIM_SET_AUTORELOAD(&htim2, ticks - 1U);
    }
}
#endif
#if !TIME_DELAY
static uint32_t s_laser_start, s_laser_ticks;
#endif
static const uint8_t s_fields[5] = {
    X_ALL_POINT, Y_ALL_POINT, WorkSpeed, X_Work_Orgin, Y_Work_Orgin
};

static uint32_t bt_available(void) { return RX_write_cusor - work_cusor; }

static uint8_t bt_control(uint8_t code)
{
    const uint8_t frame[3] = {0x55U, code, 0xAAU};
    return USART3_QueueTx(frame, sizeof(frame)) == HAL_OK;
}

static void bt_status(char *message)
{
    /* OLED refresh is blocking: never call it during an exposure. */
    OLED_Clear();
    OLED_ShowString(0, 0, message, OLED_FONT_08, 1);
    OLED_Refresh();
}

static void bt_stop_motion(void)
{
    s_running = 0U;
    HAL_TIM_Base_Stop_IT(&htim2);
    sys_state = idle;
    laser_close();
    x.add_flag = 0U;
#if MOTION_PROFILE_ENABLE
    bt_motion_reset();
    __HAL_TIM_SET_AUTORELOAD(&htim2, RASTER_TIM2_PERIOD);
    SET_BIT(htim2.Instance->CR1, TIM_CR1_ARPE);
#endif
}

static void bt_fail(void)
{
    bt_stop_motion();
    s_point_active = 0U;
    s_state = BT_FAILED;
    s_error_sent = 0U;
}

static void bt_start_job(void)
{
    s_rehome = s_had_job;
    s_had_job = 1U;
    s_cfg_index = s_cfg_pending = 0U;
    s_completed = s_requests = 0U;
    RX_write_cusor = work_cusor = 0U;
    s_total = 0U;
    s_point_active = s_paused = 0U;
    s_state = BT_CONFIG;
    bt_status("BT CONFIG");
}

/* Called only by TIM2. Gate at pixel boundaries, so the timer cannot skip a
 * pixel while the main loop is servicing UART. Homing/TF do not use this gate.
 */
uint8_t BT_MotionReady(void)
{
    if (!s_running || s_paused || x.add_flag || work_cusor >= s_total) return 0U;
    if (y.lock && s_point_active) return 0U; /* finish exposure before Y moves */
    if (x.divide_step == 0U && bt_available() == 0U) return 0U;
    if (x.divide_step >= STEP_DIVIDE * 6U - 1U && s_point_active) return 0U;
#if MOTION_PROFILE_ENABLE
    bt_motion_prepare();
#endif
    return 1U;
}

static void bt_handle_frame(void)
{
    if (s_frame[0] == 0x55U && s_frame[1] == BT_ABORT && s_frame[2] == 0xAAU) {
        if (s_state != BT_WAIT) bt_fail();
        return;
    }
    if (s_state == BT_WAIT) {
        if (s_frame[0] == 0x55U && s_frame[1] == RX_waiting && s_frame[2] == 0xAAU)
            bt_start_job();
        return;
    }
    if (s_frame[0] == 0x44U && s_state == BT_CONFIG && s_cfg_pending) {
        s_cfg[s_cfg_index++] = ((uint16_t)s_frame[1] << 8) | s_frame[2];
        s_cfg_pending = 0U;
        if (s_cfg_index == 5U) {
            if (s_cfg[0] == 0U || s_cfg[1] == 0U ||
                s_cfg[2] == 0U || s_cfg[2] > 100U) { bt_fail(); return; }
            x.all_point = s_cfg[0];
            y.all_point = s_cfg[1];
            x_work_orgin = s_cfg[3];
            y_work_orgin = s_cfg[4];
            s_total = x.all_point * y.all_point;
            s_state = BT_POSITION;
        }
        return;
    }
    if (s_frame[0] == 0x55U &&
        (s_frame[1] == RX_Gray_Data || s_frame[1] == RX_NewLine) &&
        (s_state == BT_PREFILL || s_state == BT_RUNNING)) {
        uint8_t expected_cmd;
        if (RX_write_cusor >= s_total || bt_available() >= BT_CAPACITY ||
            RX_write_cusor >= s_requests + s_completed) { bt_fail(); return; }
        expected_cmd = ((RX_write_cusor + 1U) % x.all_point == 0U)
                     ? RX_NewLine : RX_Gray_Data;
        if (s_frame[1] != expected_cmd) { bt_fail(); return; }
        RX_data[RX_write_cusor % BT_CAPACITY][0] = s_frame[1];
        RX_data[RX_write_cusor % BT_CAPACITY][1] = s_frame[2];
        ++RX_write_cusor;
        s_last_rx = HAL_GetTick();
        return;
    }
    if (s_state != BT_FAILED && s_state != BT_DRAIN) bt_fail();
}

static void bt_receive(void)
{
    uint8_t bytes[64];
    uint16_t n = USART3_Read(bytes, sizeof(bytes)), i;
    for (i = 0U; i < n; ++i) {
        uint8_t needed;
        if (s_frame_len == 0U && bytes[i] != 0x55U && bytes[i] != 0x44U) {
            if (s_state != BT_WAIT && s_state != BT_FAILED) bt_fail();
            continue;
        }
        s_frame[s_frame_len++] = bytes[i];
        if (s_frame_len < 2U) continue;
        needed = (s_frame[0] == 0x44U || s_frame[1] == RX_Gray_Data ||
                  s_frame[1] == RX_NewLine) ? 4U : 3U;
        if (s_frame_len < needed) continue;
        s_frame_len = 0U;
        if (s_frame[needed - 1U] != ((s_frame[0] == 0x44U) ? 0xBBU : 0xAAU)) {
            if (s_state != BT_WAIT) bt_fail();
            continue;
        }
        bt_handle_frame();
    }
}

static uint8_t bt_exposure_finished(void)
{
#if TIME_DELAY
    delay_till();
    if (s_alarm_id >= 0) {
        if (!alarm[(uint8_t)s_alarm_id]) return 0U;
        Realase_Node((uint8_t)s_alarm_id);
        s_alarm_id = -1;
    }
    return 1U;
#else
    return (uint32_t)(DWT->CYCCNT - s_laser_start) >= s_laser_ticks;
#endif
}

static uint8_t bt_limits_active(void)
{
    return HAL_GPIO_ReadPin(x_limit_r_grop, x_limit_r_pin) == x_limit_r_active ||
           HAL_GPIO_ReadPin(x_limit_l_grop, x_limit_l_pin) == x_limit_l_active ||
           HAL_GPIO_ReadPin(y_limit_d_grop, y_limit_d_pin) == y_limit_d_active ||
           HAL_GPIO_ReadPin(y_limit_u_grop, y_limit_u_pin) == y_limit_u_active;
}

static void bt_tick(void)
{
    uint32_t now = HAL_GetTick();
    USART3_Service();
    if (USART3_HasError() && s_state != BT_FAILED) bt_fail();
    switch (s_state) {
    case BT_WAIT:
        if (now - s_ready_ms >= 500U && bt_control(TX_Ready)) s_ready_ms = now;
        break;
    case BT_CONFIG:
        if (!s_cfg_pending) {
            uint8_t request[3] = {0x44U, s_fields[s_cfg_index], 0xBBU};
            if (USART3_QueueTx(request, sizeof(request)) == HAL_OK) {
                s_cfg_pending = 1U;
                s_deadline = now;
            }
        } else if (now - s_deadline > BT_TIMEOUT_MS) bt_fail();
        break;
    case BT_POSITION:
        bt_stop_motion();
        bt_status("BT POSITION");
        /* After a completed/aborted job, rehome before interpreting a new origin. */
        if (s_rehome) {
            /* goto_home() assumes the same directions as power-on GPIO init. */
            HAL_GPIO_WritePin(x_dir_grop, x_dir_pin, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(y_dir_grop, y_dir_pin, GPIO_PIN_RESET);
            if (goto_home() != 1) { bt_fail(); break; }
        }
#if MOTION_PROFILE_ENABLE
        if (!MotionProfile_Configure(bt_timer_hz(), (uint32_t)RASTER_TIM2_PERIOD + 1U,
                s_cfg[2], MOTION_START_PPS, MOTION_ACCEL_PPS2)) { bt_fail(); break; }
#endif
        if (goto_point((int)x_work_orgin, (int)y_work_orgin) != 1) { bt_fail(); break; }
        HAL_GPIO_WritePin(x_dir_grop, x_dir_pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(y_dir_grop, y_dir_pin, GPIO_PIN_SET);
        x.lock = y.lock = x.divide_step = y.divide_step = 0U;
        x.add_flag = y.add_flag = 0U;
        x.cur_point = y.cur_point = 0U;
        s_last_rx = HAL_GetTick();
        s_state = BT_PREFILL;
        bt_status("BT PREFILL");
        break;
    case BT_PREFILL: {
        uint32_t target = s_total < BT_CAPACITY ? s_total : BT_CAPACITY;
        if (RX_write_cusor == target) {
            bt_status("BT ENGRAVING");
            htim2.Init.Period = RASTER_TIM2_PERIOD;
            htim2.Init.Prescaler = 0U;
            if (HAL_TIM_Base_Init(&htim2) != HAL_OK) { bt_fail(); break; }
#if MOTION_PROFILE_ENABLE
            /* ARR must take effect in this ISR; no forced update events. */
            CLEAR_BIT(htim2.Instance->CR1, TIM_CR1_ARPE);
            bt_motion_reset();
            HAL_GPIO_WritePin(x_plus_grop, x_plus_pin, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(y_plus_grop, y_plus_pin, GPIO_PIN_RESET);
            __HAL_TIM_SET_AUTORELOAD(&htim2, MotionProfile_StartTicks() - 1U);
#endif
            __HAL_TIM_SET_COUNTER(&htim2, 0U);
            __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
            s_state = BT_RUNNING;
            s_running = 1U;
            sys_state = working;
            if (HAL_TIM_Base_Start_IT(&htim2) != HAL_OK) bt_fail();
        } else if (s_requests < target && s_requests - RX_write_cusor < BT_REQUEST_WINDOW) {
            if (bt_control(TX_Next)) ++s_requests;
        }
        if (now - s_last_rx > BT_TIMEOUT_MS) bt_fail();
        break;
    }
    case BT_RUNNING:
        if (bt_limits_active()) { bt_fail(); break; }
        if (s_point_active && !s_exposure_done && bt_exposure_finished()) {
            laser_close();
            s_exposure_done = 1U;
        }
        if (s_point_active && s_exposure_done) {
            uint8_t report[4] = {0x33U, s_cmd, s_gray, 0xCCU};
            if (USART3_QueueTx(report, sizeof(report)) == HAL_OK) {
                ++s_completed;
                s_point_active = 0U;
                if (s_completed == s_total) {
                    bt_stop_motion();
                    s_state = BT_DRAIN;
                    break;
                }
            }
        }
        if (x.add_flag && !s_point_active) {
            if (bt_available() == 0U) { bt_fail(); break; }
            s_cmd = RX_data[work_cusor % BT_CAPACITY][0];
            s_gray = RX_data[work_cusor % BT_CAPACITY][1];
            s_exposure_done = 0U;
#if TIME_DELAY
            s_alarm_id = Creat_alarm((uint32_t)s_gray * LASER_POWER);
            if (s_alarm_id < 0) { bt_fail(); break; }
#else
            s_laser_ticks = (uint32_t)s_gray * LASER_POWER * (HAL_RCC_GetHCLKFreq() / 1000000U);
            s_laser_start = DWT->CYCCNT;
#endif
            s_point_active = 1U;
            ++work_cusor;
            if (s_gray != 0U) laser_open();
            else laser_close();
            __DMB();
            x.add_flag = 0U;
        }
        if (!s_point_active && work_cusor < s_total && bt_available() == 0U) {
            s_paused = 1U;
            laser_close();
#if MOTION_PROFILE_ENABLE
            bt_motion_reset();
#endif
        }
        if (s_paused) {
            uint32_t threshold = s_total - work_cusor;
            if (threshold > BT_RESUME_POINTS) threshold = BT_RESUME_POINTS;
            if (bt_available() >= threshold) s_paused = 0U;
            else if (now - s_last_rx > BT_TIMEOUT_MS) bt_fail();
        }
        break;
    case BT_DRAIN:
        if (!USART3_TxBusy()) {
            bt_status("BT DONE");
            s_state = BT_WAIT;
            s_ready_ms = now;
        }
        break;
    case BT_FAILED:
        /* A pending V1 alarm must expire and leave its list before release. */
        if (!s_error_sent) s_error_sent = bt_control(BT_ERROR);
        if (bt_exposure_finished() && s_error_sent && !USART3_TxBusy()) {
            bt_status("BT STOPPED");
            USART3_StopReceiveDMA();
            if (USART3_RxStart() == HAL_OK) {
                s_frame_len = 0U;
                s_state = BT_WAIT;
                s_ready_ms = now;
            }
        }
        break;
    }
}

void BT_Run(void)
{
    s_state = BT_WAIT;
    s_ready_ms = HAL_GetTick() - 500U;
    bt_stop_motion();
    bt_status("BT WAIT START");
    (void)USART3_RxStart();
    for (;;) {
        bt_receive();
        bt_tick();
    }
}
