#include "main.h"
#include "bsp_delay.h"
#include "oled.h"

int goto_home(){
    laser_close();
    uint32_t timeout = 0;
    sys_state = homing_1;
    x.lock = 0;
    y.lock = 0;

    //阶段1
    HAL_TIM_Base_Start_IT(&htim2);
    while(1)
    {
        if(HAL_GPIO_ReadPin(x_limit_l_grop,x_limit_l_pin) == x_limit_l_active){
            x.lock = 1;
        }
        if(HAL_GPIO_ReadPin(y_limit_d_grop,y_limit_d_pin) == y_limit_d_active){
            y.lock = 1;
        }
        BSP_DelayUs(10);
        if(x.lock == 1 && y.lock == 1){
            x.lock = 0;
            y.lock = 0;
            break;
        }
        timeout++;
        if(timeout >= HOMEING_TIMEOUT){
            HAL_TIM_Base_Stop_IT(&htim2);
            return -1;
        }
    }
    HAL_TIM_Base_Stop_IT(&htim2);
    BSP_DelayUs(1000);


    //阶段2
    sys_state = homing_2;
    RASTER_TIM2_PERIOD = 3 * RASTER_TIM2_PERIOD;
    __HAL_TIM_SET_AUTORELOAD(&htim2, RASTER_TIM2_PERIOD);
    HAL_GPIO_TogglePin(y_dir_grop, y_dir_pin);
    HAL_GPIO_TogglePin(x_dir_grop, x_dir_pin);
    HAL_TIM_Base_Start_IT(&htim2);
    while(sys_state != homing_3);
    HAL_TIM_Base_Stop_IT(&htim2);
    BSP_DelayUs(1000);

    //阶段3
    timeout = 0;
    HAL_GPIO_TogglePin(y_dir_grop, y_dir_pin);
    HAL_GPIO_TogglePin(x_dir_grop, x_dir_pin);
    HAL_TIM_Base_Start_IT(&htim2);
    while(1)
    {
        if(HAL_GPIO_ReadPin(x_limit_l_grop,x_limit_l_pin) == x_limit_l_active){
            x.lock = 1;
        }
        if(HAL_GPIO_ReadPin(y_limit_d_grop,y_limit_d_pin) == y_limit_d_active){
            y.lock = 1;
        }
        if(x.lock == 1 && y.lock == 1){
            x.lock = 0;
            y.lock = 0;
            break;
        }
        BSP_DelayUs(10);
        timeout++;
        if(timeout >= HOMEING_TIMEOUT){
            HAL_TIM_Base_Stop_IT(&htim2);
            BSP_DelayUs(1000);
            RASTER_TIM2_PERIOD = RASTER_TIM2_PERIOD / 3;
            __HAL_TIM_SET_AUTORELOAD(&htim2, RASTER_TIM2_PERIOD);
            return -1;
        }
    }
    HAL_TIM_Base_Stop_IT(&htim2);
    BSP_DelayUs(1000);

    //阶段4
    sys_state = homing_4;
    
    HAL_GPIO_TogglePin(y_dir_grop, y_dir_pin);
    HAL_GPIO_TogglePin(x_dir_grop, x_dir_pin);
    HAL_TIM_Base_Start_IT(&htim2);
    while(sys_state != idle);
    HAL_TIM_Base_Stop_IT(&htim2);
    BSP_DelayUs(1000);
    RASTER_TIM2_PERIOD = RASTER_TIM2_PERIOD / 3;
    __HAL_TIM_SET_AUTORELOAD(&htim2, RASTER_TIM2_PERIOD);
    x.cur_point = 0;
    y.cur_point = 0;
    return 1;
}

void homing(){
  if(goto_home() == 1){
	char program_error[] = {"Homing success!"};
	OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
	OLED_Refresh();
  }else{
	char program_error[] = {"Homing error!!!"};
	OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
	OLED_Refresh();
  }
}

static int goto_point_fail(void)
{
    x.lock        = 0;
    y.lock        = 0;
    x.divide_step = 0;
    y.divide_step = 0;
    return -1;
}

#if !BT_or_TFCard && MOTION_PROFILE_ENABLE
static int goto_point_planned(int x_point, int y_point)
{
    motion_line line;
    motion_profile profile;
    uint32_t x_start = x.cur_point, y_start = y.cur_point;
    uint32_t x_done = 0U, y_done = 0U, start_ms, budget, clock;
    uint32_t dx, dy;
    uint8_t x_positive, y_positive;
    if (x_point < 0 || y_point < 0) return -1;
    x_positive = (uint32_t)x_point >= x_start;
    y_positive = (uint32_t)y_point >= y_start;
    dx = x_positive ? (uint32_t)x_point - x_start : x_start - (uint32_t)x_point;
    dy = y_positive ? (uint32_t)y_point - y_start : y_start - (uint32_t)y_point;
    if (dx > 65535U || dy > 65535U) return -1;
    HAL_TIM_Base_Stop_IT(&htim2);
    sys_state = idle;
    laser_close();
    HAL_GPIO_WritePin(x_plus_grop, x_plus_pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(y_plus_grop, y_plus_pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(x_dir_grop, x_dir_pin, x_positive ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(y_dir_grop, y_dir_pin, y_positive ? GPIO_PIN_SET : GPIO_PIN_RESET);
    (void)BSP_DelayUs(10U); /* DIR setup time before first STEP. */
    MotionLine_Init(&line, dx * STEP_DIVIDE * 3U, dy * STEP_DIVIDE * 3U);
    MotionProfile_Reset(&profile);
    clock = HAL_RCC_GetPCLK1Freq();
    if (HAL_RCC_GetHCLKFreq() != clock) clock *= 2U;
    budget = MotionProfile_MoveBudgetMs(line.total);
    start_ms = HAL_GetTick();
    while (line.completed < line.total) {
        uint32_t ticks, us;
        uint8_t axes;
        if (HAL_GPIO_ReadPin(x_limit_r_grop, x_limit_r_pin) == x_limit_r_active ||
            HAL_GPIO_ReadPin(x_limit_l_grop, x_limit_l_pin) == x_limit_l_active ||
            HAL_GPIO_ReadPin(y_limit_d_grop, y_limit_d_pin) == y_limit_d_active ||
            HAL_GPIO_ReadPin(y_limit_u_grop, y_limit_u_pin) == y_limit_u_active ||
            HAL_GetTick() - start_ms > budget) return goto_point_fail();
        ticks = MotionProfile_NextTicks(&profile, line.total - line.completed);
        us = (uint32_t)(((uint64_t)ticks * 1000000U + clock - 1U) / clock);
        axes = MotionLine_Next(&line);
        if (axes & 1U) HAL_GPIO_WritePin(x_plus_grop, x_plus_pin, GPIO_PIN_SET);
        if (axes & 2U) HAL_GPIO_WritePin(y_plus_grop, y_plus_pin, GPIO_PIN_SET);
        (void)BSP_DelayUs(us);
        if (axes & 1U) {
            HAL_GPIO_WritePin(x_plus_grop, x_plus_pin, GPIO_PIN_RESET);
            ++x_done;
            x.cur_point = x_positive ? x_start + x_done / (STEP_DIVIDE * 3U)
                                     : x_start - x_done / (STEP_DIVIDE * 3U);
        }
        if (axes & 2U) {
            HAL_GPIO_WritePin(y_plus_grop, y_plus_pin, GPIO_PIN_RESET);
            ++y_done;
            y.cur_point = y_positive ? y_start + y_done / (STEP_DIVIDE * 3U)
                                     : y_start - y_done / (STEP_DIVIDE * 3U);
        }
        (void)BSP_DelayUs(us);
    }
    x.lock = y.lock = x.divide_step = y.divide_step = 0U;
    return 1;
}
#endif

int goto_point(int x_point,int y_point){
#if !BT_or_TFCard && MOTION_PROFILE_ENABLE
    if (MotionProfile_IsConfigured()) return goto_point_planned(x_point, y_point);
#endif
    laser_close();
	int8_t x_dir = 0;
	int8_t y_dir = 0;
	uint32_t times = 0;
	x.lock = 0;
	y.lock = 0;
	if(x.cur_point == x_point){
		x.lock = 1;
	}
	if(y.cur_point == y_point){
		y.lock = 1;
	}
    if(x.cur_point > x_point){
        HAL_GPIO_WritePin(x_dir_grop, x_dir_pin, GPIO_PIN_RESET);
		x_dir = -1;
    }else{
        HAL_GPIO_WritePin(x_dir_grop, x_dir_pin, GPIO_PIN_SET);
		x_dir = 1;
	}
    if(y.cur_point > y_point){
        HAL_GPIO_WritePin(y_dir_grop, y_dir_pin, GPIO_PIN_RESET);
		y_dir = -1;
    }else{
        HAL_GPIO_WritePin(y_dir_grop, y_dir_pin, GPIO_PIN_SET);
		y_dir = 1;
	}
	
	while(1){
		if(HAL_GPIO_ReadPin(x_limit_r_grop,x_limit_r_pin) == x_limit_r_active){
			goto_point_fail();
			return -1;
		}
		if(HAL_GPIO_ReadPin(x_limit_l_grop,x_limit_l_pin) == x_limit_l_active){
			goto_point_fail();
			return -1;
		}
		if(HAL_GPIO_ReadPin(y_limit_d_grop,y_limit_d_pin) == y_limit_d_active){
			goto_point_fail();
			return -1;
		}
		if(HAL_GPIO_ReadPin(y_limit_u_grop,y_limit_u_pin) == y_limit_u_active){
			goto_point_fail();
			return -1;
		}
		if(x.lock == 0){
			HAL_GPIO_TogglePin(x_plus_grop, x_plus_pin);
			if(x.divide_step >= STEP_DIVIDE*6){
				if(x_dir == 1){
					x.cur_point++;
				}
				if(x_dir == -1){
					x.cur_point--;
				}
				x.divide_step = 0;
			}else{
				x.divide_step++;
			}
		}
		if(y.lock == 0){
			HAL_GPIO_TogglePin(y_plus_grop, y_plus_pin);
			if(y.divide_step >= STEP_DIVIDE*6){
				if(y_dir == 1){
					y.cur_point++;
				}
				if(y_dir == -1){
					y.cur_point--;
				}
				y.divide_step = 0;
			}else{
				y.divide_step++;
			}
		}
		times++;
		if(x.cur_point == x_point){
			x.lock = 1;
		}
		if(y.cur_point == y_point){
			y.lock = 1;
		}
		if(x.lock ==1 && y.lock ==1){
			x.lock = 0;
			y.lock = 0;
			x.divide_step = 0;
			y.divide_step = 0;
			return 1;
		}
		if(times > GOTO_POINT_TIMEOUT){
			goto_point_fail();
			return -1;
		}
		BSP_DelayUs(40);
	}
	
}
