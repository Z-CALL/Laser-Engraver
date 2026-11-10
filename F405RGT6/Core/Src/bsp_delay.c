#include "bsp_delay.h"
#include "stdlib.h"
#include "laser.h"

static uint32_t s_cpu_freq_mhz = 168U;
static uint8_t  s_delay_inited = 0U;

#if TIME_DELAY

static alarm_node alarmGather[DELAY_QUEUE_SIZE] = {0};
uint8_t alarm[DELAY_QUEUE_SIZE] = {0};
static alarm_node delay_First_Node;
static alarm_node* delayFirstNode = &delay_First_Node;
alarm_node* curDelay;


void BSP_DelayInit(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    s_cpu_freq_mhz = HAL_RCC_GetHCLKFreq() / 1000000U;
    if (s_cpu_freq_mhz == 0U)
    {
        s_cpu_freq_mhz = 168U;
    }

	*delayFirstNode = (alarm_node){NULL, 0, 0, 0, 0, 0xFFFFFFFF, NULL};
	curDelay = NULL;
    s_delay_inited = 1U;
}

int8_t Creat_alarm(uint32_t time){

	uint8_t index = 0;
    alarm_node* pos = &alarmGather[index];
    while(pos->lock == 1){
		index++;
		if(index >= DELAY_QUEUE_SIZE){
			return -1;
		}
		pos = &alarmGather[index];
    }
	pos->lock = 1;
	pos->id = index;
    pos->start = DWT->CYCCNT;
    pos->ticks = time * s_cpu_freq_mhz;
	pos->end = pos->start + pos->ticks;

	alarm_node* cur = delayFirstNode->next;
	alarm_node* lastNode = NULL;
	if(cur == NULL){
		delayFirstNode->next = pos;
		pos->front = delayFirstNode;
		pos->next = NULL;
		curDelay = pos;
	}else{
		while(cur != NULL && cur->lock == 1 && (int32_t)(pos->end - cur->end) >= 0){
			lastNode = cur;
			cur = cur->next;
		}
		if(cur != NULL && cur->lock == 1){
			pos->front = cur->front;
			pos->front->next = pos;
			cur->front = pos;
			pos->next = cur;
		}
		else
		{
			pos->front = lastNode;
			lastNode->next = pos;
			pos->next = NULL;
		}

        curDelay = delayFirstNode->next;

	}

    return pos->id;
}

void delay_till(void){

	if ((curDelay != NULL) && (DWT->CYCCNT - curDelay->start) >= curDelay->ticks)
	{
		alarm[curDelay->id] = 1;
		if(curDelay->next != NULL){
			curDelay->next->front = delayFirstNode;
			delayFirstNode->next = curDelay->next;
		}else{
			curDelay->front->next = NULL;
		}
		curDelay = curDelay->next;
	}

    return;
}

int8_t Realase_Node(uint8_t delayId){
	if(delayId < DELAY_QUEUE_SIZE){
		alarm[delayId] = 0;
		alarmGather[delayId] = (alarm_node){NULL, 0, 0, 0, 0, 0, NULL};
		return 1;
	}else{
		return -1;
	}
}

uint8_t BSP_DelayUs(uint32_t us){
    int8_t id = Creat_alarm(us);
    if (id < 0) {
        return 1;
    }

    while(alarm[id] == 0){
        delay_till();
    }

    Realase_Node(id);
	return 0;
}

#else
clock_alarm clock;

void BSP_DelayInit(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    s_cpu_freq_mhz = HAL_RCC_GetHCLKFreq() / 1000000U;
    if (s_cpu_freq_mhz == 0U)
    {
        s_cpu_freq_mhz = 168U;
    }

    s_delay_inited = 1U;
}

void BSP_DelayUs(uint32_t us)
{
    uint32_t start_cycle;
    uint32_t need_cycle;

    if (us == 0U)
    {
        return;
    }

    if (s_delay_inited == 0U)
    {
        BSP_DelayInit();
    }

    need_cycle = us * s_cpu_freq_mhz;

    start_cycle = DWT->CYCCNT;

    while ((DWT->CYCCNT - start_cycle) < need_cycle)
    {

    }
}

void set_delay_time(uint64_t us_time){
    uint64_t ticks;

    if(clock.start_lock == 0){
        ticks = us_time * (uint64_t)s_cpu_freq_mhz;
        if(ticks > 0xFFFFFFFFULL){
            ticks = 0xFFFFFFFFULL;
        }

        clock.start_time  = DWT->CYCCNT;
        clock.delay_ticks = (uint32_t)ticks;
        clock.alarm       = 0U;
    }
    return;
}
void delay_till(void){
    if (s_delay_inited == 0U)
    {
        BSP_DelayInit();
    }

    if ((DWT->CYCCNT - clock.start_time) < clock.delay_ticks)
    {
        clock.start_lock = 1;
    }else{
    clock.start_lock = 0;
    clock.alarm = 1;
    laser_close();
    }
    return;
}
#endif



void BSP_DelayMs(uint32_t ms)
{
    if (ms == 0U)
    {
        return;
    }

    HAL_Delay(ms);
}
