#ifndef BT_TEST_MAIN_H
#define BT_TEST_MAIN_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "../../../Core/Inc/step_motor.h"
#define MOTION_PROFILE_ENABLE 1
#define MOTION_START_PPS 2000U
#define MOTION_ACCEL_PPS2 100000U
#define TIME_DELAY 1
#define BT_or_TFCard 0
#define DELAY_QUEUE_SIZE 16
#define STEP_DIVIDE 16U
#define LASER_POWER 6U
#define GOTO_POINT_TIMEOUT (5U * 25000U)
#define X_ALL_POINT 0x11
#define Y_ALL_POINT 0x22
#define WorkSpeed 0x33
#define X_Work_Orgin 0x44
#define Y_Work_Orgin 0x55
#define RX_Gray_Data 0x11
#define RX_NewLine 0x22
#define RX_waiting 0x66
#define TX_Ready 0x77
#define TX_Next 0x44
#define GPIO_PIN_SET 1
#define GPIO_PIN_RESET 0
#define OLED_FONT_08 0
#define TIM_FLAG_UPDATE 1
#define TIM_SR_UIF 1
#define CoreDebug_DEMCR_TRCENA_Msk 1
#define DWT_CTRL_CYCCNTENA_Msk 1
#define __DMB() ((void)0)
typedef struct { uint32_t CYCCNT, CTRL; } TestDwt;
typedef struct { uint32_t DEMCR; } TestDebug;
typedef struct { uint32_t SR, ARR, CR1; } TestTimer;
#define TIM_CR1_ARPE 0x80U
#define SET_BIT(reg, bit) ((reg) |= (bit))
#define CLEAR_BIT(reg, bit) ((reg) &= ~(bit))
extern TestDwt test_dwt;
extern TestDebug test_debug;
extern TestTimer test_timer;
#define DWT (&test_dwt)
#define CoreDebug (&test_debug)
#define TIM2 (&test_timer)
typedef struct { TestTimer *Instance; struct { uint32_t Period, Prescaler; } Init; } TIM_HandleTypeDef;
extern TIM_HandleTypeDef htim2;
typedef struct {
    uint32_t all_point, cur_point;
    volatile uint8_t add_flag, lock, divide_step;
} conformation;
typedef enum { homing_1, homing_2, homing_3, homing_4, idle, working } state;
extern conformation x, y;
extern volatile state sys_state;
extern volatile uint32_t RX_write_cusor, work_cusor;
extern uint8_t RX_data[1024][2];
extern uint32_t x_work_orgin, y_work_orgin;
extern uint16_t RASTER_TIM2_PERIOD;
typedef struct alarm_node {
    struct alarm_node *front;
    uint8_t id, lock;
    uint32_t end, start, ticks;
    struct alarm_node *next;
} alarm_node;
extern uint8_t alarm[DELAY_QUEUE_SIZE];
typedef enum { HAL_OK, HAL_ERROR, HAL_BUSY } HAL_StatusTypeDef;
#define x_limit_r_grop 0
#define x_limit_l_grop 0
#define y_limit_d_grop 0
#define y_limit_u_grop 0
#define x_limit_r_pin 10
#define x_limit_l_pin 11
#define y_limit_d_pin 12
#define y_limit_u_pin 13
#define x_limit_r_active 1
#define x_limit_l_active 1
#define y_limit_d_active 1
#define y_limit_u_active 1
#define x_plus_grop 0
#define y_plus_grop 0
#define x_dir_grop 0
#define y_dir_grop 0
#define x_plus_pin 0
#define y_plus_pin 1
#define x_dir_pin 2
#define y_dir_pin 3
uint32_t HAL_GetTick(void);
uint32_t HAL_RCC_GetHCLKFreq(void);
uint32_t HAL_RCC_GetPCLK1Freq(void);
void HAL_Delay(uint32_t ms);
int HAL_GPIO_ReadPin(int group, int pin);
void HAL_GPIO_WritePin(int group, int pin, int value);
void HAL_GPIO_TogglePin(int group, int pin);
HAL_StatusTypeDef HAL_TIM_Base_Init(TIM_HandleTypeDef *timer);
HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *timer);
HAL_StatusTypeDef HAL_TIM_Base_Stop_IT(TIM_HandleTypeDef *timer);
#define __HAL_TIM_SET_COUNTER(timer, value) ((void)0)
#define __HAL_TIM_CLEAR_FLAG(timer, flag) ((void)0)
#define __HAL_TIM_SET_AUTORELOAD(timer, value) ((timer)->Instance->ARR = (value))
int laser_open(void);
int laser_close(void);
int goto_home(void);
int goto_point(int x_point, int y_point);
void OLED_Clear(void);
void OLED_ShowString(int a, int b, char *s, int font, int color);
void OLED_Refresh(void);
void BSP_DelayInit(void);
int8_t Creat_alarm(uint32_t us);
int8_t Realase_Node(uint8_t id);
void delay_till(void);
uint8_t BT_MotionReady(void);
#endif
