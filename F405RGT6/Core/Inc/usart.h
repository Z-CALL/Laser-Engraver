/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.h
  * @brief   This file contains all the function prototypes for
  *          the usart.c file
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
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __USART_H__
#define __USART_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

extern UART_HandleTypeDef huart5;

extern UART_HandleTypeDef huart1;

extern UART_HandleTypeDef huart3;

extern UART_HandleTypeDef huart6;

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

void MX_UART5_Init(void);
void MX_USART1_UART_Init(void);
void MX_USART3_UART_Init(void);
void MX_USART6_UART_Init(void);

/* USER CODE BEGIN Prototypes */

#define USART3_FRAME_SIZE     4
#define USART3_CMD_BUF_SIZE   1024

HAL_StatusTypeDef USART3_RxStart(void);
void              USART3_StopReceiveDMA(void);
uint16_t          USART3_RxPoll(void);
void              USART3_SendDMA(const uint8_t *buf, uint16_t len);
HAL_StatusTypeDef USART3_QueueTx(const uint8_t *buf, uint16_t len);
void              USART3_Service(void);
uint16_t          USART3_Read(uint8_t *buf, uint16_t len);
uint8_t           USART3_TxBusy(void);
uint8_t           USART3_HasError(void);

extern uint8_t usart3_cmd_buf[USART3_CMD_BUF_SIZE];

/* USER CODE END Prototypes */


/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __USART_H__ */

