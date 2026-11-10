/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32f4xx_it.c
  * @brief   Interrupt Service Routines.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "stm32f4xx_it.h"
#include "usart.h"   /* USART3_DMA_xxxCallback 声明 */
#include "sdio.h"    /* hsd：HAL_SD 的中断收尾要它 */
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN TD */
static uint32_t step_divide_x2 = STEP_DIVIDE * 6;             //一个脉冲翻转两次GPIO
/* USER CODE END TD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* External variables --------------------------------------------------------*/
extern TIM_HandleTypeDef htim2;
extern DMA_HandleTypeDef hdma_usart3_rx;
extern UART_HandleTypeDef huart5;
extern DMA_HandleTypeDef hdma_usart3_tx;
/* ★ SDIO(HAL_SD) 的 DMA 句柄 —— 从新建的 HAL 工程拷过来。
   CubeMX 的约定是在 it.c 里 extern（sdio.h 只声明 hsd）。 */
extern DMA_HandleTypeDef hdma_sdio_rx;
extern DMA_HandleTypeDef hdma_sdio_tx;

/* USER CODE BEGIN EV */

/* USER CODE END EV */

/******************************************************************************/
/*           Cortex-M4 Processor Interruption and Exception Handlers          */
/******************************************************************************/
/**
  * @brief This function handles Non maskable interrupt.
  */
void NMI_Handler(void)
{
  /* USER CODE BEGIN NonMaskableInt_IRQn 0 */

  /* USER CODE END NonMaskableInt_IRQn 0 */
  /* USER CODE BEGIN NonMaskableInt_IRQn 1 */
   while (1)
  {
  }
  /* USER CODE END NonMaskableInt_IRQn 1 */
}

/**
  * @brief This function handles Hard fault interrupt.
  */
void HardFault_Handler(void)
{
  /* USER CODE BEGIN HardFault_IRQn 0 */

  /* USER CODE END HardFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_HardFault_IRQn 0 */
    /* USER CODE END W1_HardFault_IRQn 0 */
  }
}

/**
  * @brief This function handles Memory management fault.
  */
void MemManage_Handler(void)
{
  /* USER CODE BEGIN MemoryManagement_IRQn 0 */

  /* USER CODE END MemoryManagement_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_MemoryManagement_IRQn 0 */
    /* USER CODE END W1_MemoryManagement_IRQn 0 */
  }
}

/**
  * @brief This function handles Pre-fetch fault, memory access fault.
  */
void BusFault_Handler(void)
{
  /* USER CODE BEGIN BusFault_IRQn 0 */

  /* USER CODE END BusFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_BusFault_IRQn 0 */
    /* USER CODE END W1_BusFault_IRQn 0 */
  }
}

/**
  * @brief This function handles Undefined instruction or illegal state.
  */
void UsageFault_Handler(void)
{
  /* USER CODE BEGIN UsageFault_IRQn 0 */

  /* USER CODE END UsageFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_UsageFault_IRQn 0 */
    /* USER CODE END W1_UsageFault_IRQn 0 */
  }
}

/**
  * @brief This function handles System service call via SWI instruction.
  */
void SVC_Handler(void)
{
  /* USER CODE BEGIN SVCall_IRQn 0 */

  /* USER CODE END SVCall_IRQn 0 */
  /* USER CODE BEGIN SVCall_IRQn 1 */

  /* USER CODE END SVCall_IRQn 1 */
}

/**
  * @brief This function handles Debug monitor.
  */
void DebugMon_Handler(void)
{
  /* USER CODE BEGIN DebugMonitor_IRQn 0 */

  /* USER CODE END DebugMonitor_IRQn 0 */
  /* USER CODE BEGIN DebugMonitor_IRQn 1 */

  /* USER CODE END DebugMonitor_IRQn 1 */
}

/**
  * @brief This function handles Pendable request for system service.
  */
void PendSV_Handler(void)
{
  /* USER CODE BEGIN PendSV_IRQn 0 */

  /* USER CODE END PendSV_IRQn 0 */
  /* USER CODE BEGIN PendSV_IRQn 1 */

  /* USER CODE END PendSV_IRQn 1 */
}

/**
  * @brief This function handles System tick timer.
  */
void SysTick_Handler(void)
{
  /* USER CODE BEGIN SysTick_IRQn 0 */

  /* USER CODE END SysTick_IRQn 0 */
  HAL_IncTick();
  /* USER CODE BEGIN SysTick_IRQn 1 */

  /* USER CODE END SysTick_IRQn 1 */
}

/******************************************************************************/
/* STM32F4xx Peripheral Interrupt Handlers                                    */
/* Add here the Interrupt Handlers for the used peripherals.                  */
/* For the available peripheral interrupt handler names,                      */
/* please refer to the startup file (startup_stm32f4xx.s).                    */
/******************************************************************************/

/**
  * @brief This function handles DMA1 stream1 global interrupt.
  * @note  DMA1_Stream1 = USART3_RX(蓝牙) 的搬运通道。
  *        在调用 HAL_DMA_IRQHandler 之前，先把 HAL 的回调槽指向我们自己的
  *        USART3_DMA_xxxCallback，这样 HAL 的双缓冲分支就会回调到应用层，
  *        而不是默认的弱函数。
  */
void DMA1_Stream1_IRQHandler(void)
{
  /* USER CODE BEGIN DMA1_Stream1_IRQn 0 */

  /* USER CODE END DMA1_Stream1_IRQn 0 */
  HAL_DMA_IRQHandler(&hdma_usart3_rx);
  /* USER CODE BEGIN DMA1_Stream1_IRQn 1 */

  /* USER CODE END DMA1_Stream1_IRQn 1 */
}

void DMA1_Stream3_IRQHandler(void)
{
  HAL_DMA_IRQHandler(&hdma_usart3_tx);
}


/**
  * @brief This function handles TIM2 global interrupt.
  */
void TIM2_IRQHandler(void)
{
    if ((TIM2->SR & TIM_SR_UIF) != 0U)
    {
        TIM2->SR &= ~TIM_SR_UIF;

        switch(sys_state)
        {
            case working:
#if !BT_or_TFCard
                if (!BT_MotionReady()) return;
#endif
                if(HAL_GPIO_ReadPin(x_limit_r_grop,x_limit_r_pin) == x_limit_r_active){
                    return;
                }
                if(HAL_GPIO_ReadPin(x_limit_l_grop,x_limit_l_pin) == x_limit_l_active){
                    return;
                }
                if(HAL_GPIO_ReadPin(y_limit_d_grop,y_limit_d_pin) == y_limit_d_active){
                    return;
                }
                if(HAL_GPIO_ReadPin(y_limit_u_grop,y_limit_u_pin) == y_limit_u_active){
                    return;
                }
                
                if(y.lock == 1){
                    HAL_GPIO_TogglePin(y_plus_grop, y_plus_pin);
                    y.divide_step++;
                    if( y.divide_step >= step_divide_x2){
                        y.cur_point++;
                        y.divide_step = 0U;
                        y.lock = 0;
                    }
                }else{
                    if(x.lock == 1)return;
                    HAL_GPIO_TogglePin(x_plus_grop, x_plus_pin);
                    x.divide_step ++;
                    if (x.divide_step >= step_divide_x2)
                    {
                        x.cur_point++;
                        x.divide_step = 0U;
                        x.add_flag = 1;
                    }
                }

                if (x.cur_point >= x.all_point)
                {
                    y.lock = 1;
                    x.cur_point = 0;
                    HAL_GPIO_TogglePin(x_dir_grop, x_dir_pin);
                }
                break;
            case homing_1:
                if(y.lock == 0){
                    HAL_GPIO_TogglePin(y_plus_grop, y_plus_pin);
                }
                if(x.lock == 0){
                    HAL_GPIO_TogglePin(x_plus_grop, x_plus_pin);
                }
                break;
            case homing_2:
                static uint32_t homing_2_times = 0;
                HAL_GPIO_TogglePin(y_plus_grop, y_plus_pin);
                HAL_GPIO_TogglePin(x_plus_grop, x_plus_pin);
                homing_2_times++;
                if(homing_2_times >= STEP_DIVIDE*400){
                    homing_2_times = 0;
                    sys_state = homing_3;
                    return;
                }
                break;
            case homing_3:
                if(y.lock == 0){
                    HAL_GPIO_TogglePin(y_plus_grop, y_plus_pin);
                }
                if(x.lock == 0){
                    HAL_GPIO_TogglePin(x_plus_grop, x_plus_pin);
                }
                break;
            case homing_4:
                static uint32_t homing_4_times = 0;
                HAL_GPIO_TogglePin(y_plus_grop, y_plus_pin);
                HAL_GPIO_TogglePin(x_plus_grop, x_plus_pin);
                homing_4_times++;
                if(homing_4_times >= STEP_DIVIDE*400){
                    homing_4_times = 0;
                    sys_state = idle;
                    return;
                }
                break;
            default:
                break;

        }

    }
  /* USER CODE END TIM2_IRQn 0 */
  /* USER CODE BEGIN TIM2_IRQn 1 */

  /* USER CODE END TIM2_IRQn 1 */
}


/**
  * @brief This function handles UART5 global interrupt.
  */
void UART5_IRQHandler(void)
{
  /* USER CODE BEGIN UART5_IRQn 0 */

  /* USER CODE END UART5_IRQn 0 */
  HAL_UART_IRQHandler(&huart5);
  /* USER CODE BEGIN UART5_IRQn 1 */

  /* USER CODE END UART5_IRQn 1 */
}


/**
  * @brief This function handles SDIO global interrupt.
  * @note  HAL_SD 的读写靠这个中断收尾（DCRCFAIL / DTIMEOUT / DATAEND 等），
  *        HAL_SD_MspInit() 里已经把 SDIO_IRQn 打开并设为优先级 0。
  *        ★ 注意：这是【HAL_SD】这条路用的；
  *          寄存器版 tf_card.c 不用中断（它自己轮询 SDIO->STA），两者互不干扰，
  *          但不要同时调用 MX_SDIO_SD_Init() 和 TF_Init()。
  */
void SDIO_IRQHandler(void)
{
  /* USER CODE BEGIN SDIO_IRQn 0 */

  /* USER CODE END SDIO_IRQn 0 */
  HAL_SD_IRQHandler(&hsd);
  /* USER CODE BEGIN SDIO_IRQn 1 */

  /* USER CODE END SDIO_IRQn 1 */
}

/**
  * @brief This function handles DMA2 stream3 global interrupt.
  * @note  DMA2_Stream3 = SDIO 读（卡 → 内存）。
  *        HAL_SD 走 DMA 时由它调 HAL_DMA_IRQHandler 收尾。
  */
void DMA2_Stream3_IRQHandler(void)
{
  /* USER CODE BEGIN DMA2_Stream3_IRQn 0 */

  /* USER CODE END DMA2_Stream3_IRQn 0 */
  HAL_DMA_IRQHandler(&hdma_sdio_rx);
  /* USER CODE BEGIN DMA2_Stream3_IRQn 1 */

  /* USER CODE END DMA2_Stream3_IRQn 1 */
}

/**
  * @brief This function handles DMA2 stream6 global interrupt.
  * @note  DMA2_Stream6 = SDIO 写（内存 → 卡）。
  */
void DMA2_Stream6_IRQHandler(void)
{
  /* USER CODE BEGIN DMA2_Stream6_IRQn 0 */

  /* USER CODE END DMA2_Stream6_IRQn 0 */
  HAL_DMA_IRQHandler(&hdma_sdio_tx);
  /* USER CODE BEGIN DMA2_Stream6_IRQn 1 */

  /* USER CODE END DMA2_Stream6_IRQn 1 */
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
