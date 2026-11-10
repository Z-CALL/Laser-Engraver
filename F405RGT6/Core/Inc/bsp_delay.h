#ifndef __BSP_DELAY_H
#define __BSP_DELAY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern uint64_t delay_block;

extern uint8_t alarm[DELAY_QUEUE_SIZE];

typedef struct alarm_node{
    struct alarm_node* front;
	uint8_t id;
	uint8_t lock;
	uint32_t end;
    uint32_t start;
    uint32_t ticks;
    struct alarm_node* next;
}alarm_node;

typedef struct clock_alarm {
    uint8_t  start_lock;
    uint32_t start_time;
    uint32_t delay_ticks;
    uint8_t  alarm;
} clock_alarm;

extern clock_alarm clock;


#if TIME_DELAY
void BSP_DelayInit(void);
int8_t Creat_alarm(uint32_t time);
void delay_till(void);
int8_t Realase_Node(uint8_t delayId);
uint8_t BSP_DelayUs(uint32_t us);
#else
void BSP_DelayInit(void);
void BSP_DelayUs(uint32_t us);
void set_delay_time(uint64_t us_time);
void delay_till(void);
#endif

void BSP_DelayMs(uint32_t ms);

#ifdef __cplusplus
}
#endif

#endif
