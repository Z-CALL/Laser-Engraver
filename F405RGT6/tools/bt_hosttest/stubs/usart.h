#include "main.h"
HAL_StatusTypeDef USART3_QueueTx(const uint8_t *buf, uint16_t len);
HAL_StatusTypeDef USART3_RxStart(void);
void USART3_StopReceiveDMA(void);
uint16_t USART3_Read(uint8_t *buf, uint16_t len);
void USART3_Service(void);
uint8_t USART3_HasError(void);
uint8_t USART3_TxBusy(void);
