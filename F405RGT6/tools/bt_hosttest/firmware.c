/* Execute the real Bluetooth, V1 alarm and TIM2 code against simulated I/O. */
#include <assert.h>
#include "main.h"
TestDwt test_dwt;
TestDebug test_debug;
TestTimer test_timer;
TIM_HandleTypeDef htim2;
conformation x, y;
volatile state sys_state;
volatile uint32_t RX_write_cusor, work_cusor;
uint8_t RX_data[1024][2];
uint32_t x_work_orgin, y_work_orgin;
uint16_t RASTER_TIM2_PERIOD = 2625;
static uint64_t host_us, irq_fraction;
static int laser_on, timer_on, limit_on, tx_blocked;
static int x_direction, y_direction;
static int x_step_level, y_step_level;
static uint8_t rx_bytes[65536], tx_bytes[65536];
static uint32_t rx_in, rx_out, tx_in, tx_out;
static uint32_t x_edges, y_edges;
static uint32_t first_scan_ticks, last_scan_ticks, fastest_scan_ticks;
uint32_t HAL_GetTick(void) { return (uint32_t)(host_us / 1000); }
uint32_t HAL_RCC_GetHCLKFreq(void) { return 168000000; }
uint32_t HAL_RCC_GetPCLK1Freq(void) { return 42000000; }
void HAL_Delay(uint32_t ms) { host_us += ms * 1000U; }
int HAL_GPIO_ReadPin(int group, int pin) { (void)group; (void)pin; return limit_on; }
void HAL_GPIO_WritePin(int group, int pin, int v) {
    (void)group;
    if (pin == x_dir_pin) x_direction = v;
    if (pin == y_dir_pin) y_direction = v;
    if (pin == x_plus_pin && v != x_step_level) { ++x_edges; x_step_level = v; }
    if (pin == y_plus_pin && v != y_step_level) { ++y_edges; y_step_level = v; }
}
void HAL_GPIO_TogglePin(int group, int pin) {
    (void)group;
    if (pin == x_plus_pin) {
        if (sys_state == working && x.divide_step % 2U == 0U) {
            uint32_t ticks = test_timer.ARR + 1U;
            if (first_scan_ticks == 0U) first_scan_ticks = ticks;
            last_scan_ticks = ticks;
            if (ticks < fastest_scan_ticks) fastest_scan_ticks = ticks;
        }
        ++x_edges; x_step_level ^= 1;
    }
    if (pin == y_plus_pin) { ++y_edges; y_step_level ^= 1; }
    if (pin == x_dir_pin) x_direction ^= 1;
    if (pin == y_dir_pin) y_direction ^= 1;
}
HAL_StatusTypeDef HAL_TIM_Base_Init(TIM_HandleTypeDef *t) { t->Instance->ARR = t->Init.Period; return HAL_OK; }
HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *t) { (void)t; timer_on = 1; return HAL_OK; }
HAL_StatusTypeDef HAL_TIM_Base_Stop_IT(TIM_HandleTypeDef *t) { (void)t; timer_on = 0; return HAL_OK; }
int laser_open(void) { laser_on = 1; return 1; }
int laser_close(void) { laser_on = 0; return 1; }
int goto_home(void) {
    assert(x_direction == GPIO_PIN_RESET && y_direction == GPIO_PIN_RESET);
    x.cur_point = y.cur_point = 0; return 1;
}
void OLED_Clear(void) {}
void OLED_ShowString(int a, int b, char *s, int f, int c) { (void)a; (void)b; (void)s; (void)f; (void)c; }
void OLED_Refresh(void) {}
HAL_StatusTypeDef USART3_RxStart(void) { return HAL_OK; }
void USART3_StopReceiveDMA(void) { rx_in = rx_out = 0; }
void USART3_Service(void) {}
uint8_t USART3_HasError(void) { return 0; }
uint8_t USART3_TxBusy(void) { return tx_in != tx_out; }
uint16_t USART3_Read(uint8_t *buf, uint16_t len) {
    uint16_t n = 0;
    while (n < len && rx_out != rx_in) buf[n++] = rx_bytes[rx_out++ % sizeof(rx_bytes)];
    return n;
}
HAL_StatusTypeDef USART3_QueueTx(const uint8_t *buf, uint16_t len) {
    if (tx_blocked) return HAL_BUSY;
    assert(tx_in - tx_out + len < sizeof(tx_bytes));
    while (len--) tx_bytes[tx_in++ % sizeof(tx_bytes)] = *buf++;
    return HAL_OK;
}
#include "../../Core/Src/bsp_delay.c"
#include "../../Core/Src/step_motor.c"
#include "../../Core/Src/Bluetooth.c"
static uint32_t step_divide_x2 = STEP_DIVIDE * 6U;
#include "tim2_irq_under_test.h"
/* Run the production positioning code; only the DWT busy-wait is advanced
 * deterministically because a host counter cannot tick on its own. */
static uint8_t test_move_delay(uint32_t us) {
    host_us += us; test_dwt.CYCCNT += us * 168U; return 0U;
}
#define BSP_DelayUs test_move_delay
#include "position_under_test.h"
#undef BSP_DelayUs

void fw_reset(void) {
    memset(&x, 0, sizeof(x)); memset(&y, 0, sizeof(y));
    memset(alarmGather, 0, sizeof(alarmGather)); memset(alarm, 0, sizeof(alarm));
    host_us = irq_fraction = 0;
    first_scan_ticks = last_scan_ticks = 0U; fastest_scan_ticks = 0xFFFFFFFFU;
    rx_in = rx_out = tx_in = tx_out = x_edges = y_edges = 0;
    limit_on = laser_on = timer_on = tx_blocked = 0;
    x_direction = y_direction = GPIO_PIN_RESET;
    x_step_level = y_step_level = GPIO_PIN_RESET;
    s_state = BT_WAIT; s_ready_ms = 0U - 500U;
    s_running = s_point_active = s_paused = s_frame_len = s_had_job = 0;
    s_alarm_id = -1; s_total = s_completed = s_requests = 0;
    RX_write_cusor = work_cusor = 0;
    BSP_DelayInit();
    s_configured = 0U;
    htim2.Instance = &test_timer;
    test_timer.ARR = RASTER_TIM2_PERIOD; test_timer.CR1 = TIM_CR1_ARPE;
}
void fw_input(const char *buf, int n) {
    assert(rx_in - rx_out + n < sizeof(rx_bytes));
    while (n--) rx_bytes[rx_in++ % sizeof(rx_bytes)] = (uint8_t)*buf++;
}
int fw_output(char *buf, int max) {
    int n = 0;
    while (n < max && tx_out != tx_in) buf[n++] = (char)tx_bytes[tx_out++ % sizeof(tx_bytes)];
    return n;
}
void fw_step(unsigned us) {
    host_us += us;
    test_dwt.CYCCNT += us * 168U;
    bt_receive(); bt_tick();
    if (timer_on) irq_fraction += (uint64_t)us * 84000000U;
    while (timer_on && irq_fraction >= ((uint64_t)test_timer.ARR + 1U) * 1000000U) {
        irq_fraction -= ((uint64_t)test_timer.ARR + 1U) * 1000000U;
        test_timer.SR |= TIM_SR_UIF; TIM2_IRQHandler();
    }
    bt_tick();
}
unsigned fw_completed(void) { return s_completed; }
unsigned fw_taken(void) { return work_cusor; }
unsigned fw_received(void) { return RX_write_cusor; }
unsigned fw_xedges(void) { return x_edges; }
unsigned fw_yedges(void) { return y_edges; }
int fw_laser(void) { return laser_on; }
int fw_paused(void) { return s_paused; }
int fw_running(void) { return s_state == BT_RUNNING; }
int fw_waiting(void) { return s_state == BT_WAIT; }
void fw_limit(int on) { limit_on = on; }
void fw_block_tx(int on) { tx_blocked = on; }
int fw_position(int from_x, int from_y, int to_x, int to_y) {
    x.cur_point = (uint32_t)from_x; y.cur_point = (uint32_t)from_y;
    return goto_point(to_x, to_y);
}
unsigned fw_xposition(void) { return x.cur_point; }
unsigned fw_yposition(void) { return y.cur_point; }
unsigned fw_first_ticks(void) { return first_scan_ticks; }
unsigned fw_last_ticks(void) { return last_scan_ticks; }
unsigned fw_fastest_ticks(void) { return fastest_scan_ticks; }
