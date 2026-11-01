#include "main.h"
#include "usart.h"
#include "oled.h"

void Send_Next(){
	static const uint8_t Next[3] = {0x55, TX_Next, 0xAA};
	USART3_SendDMA(Next, 3);
}

void Send_Again(){
	static const uint8_t Next[3] = {0x55, TX_Again, 0xAA};
	USART3_SendDMA(Next, 3);
}

void Send_Ctrl(){
	static const uint8_t Ctrl[3] = {0x55, TX_Ctrl, 0xAA};
	USART3_SendDMA(Ctrl, 3);
}

void Send_USART_TIMEOUT(){
	static const uint8_t Next[3] = {0x55, BT_INIT_TIMEOUT, 0xAA};
	USART3_SendDMA(Next, 3);
}

void Send_Ready(){
	static const uint8_t Next[3] = {0x55, TX_Ready, 0xAA};
	USART3_SendDMA(Next, 3);
}

uint8_t Send_x_all_point_rqs(){
	static const uint8_t Ctrl[3] = {0x44, X_ALL_POINT, 0xBB};
	RX_number = 0;
	memset(usart3_cmd_buf, 0, USART3_FRAME_SIZE);
	USART3_RxStart();
	USART3_SendDMA(Ctrl, 3);
    req_sent_ms = HAL_GetTick();
    while(RX_number < USART3_FRAME_SIZE){
		RX_number = USART3_RxPoll();
		if ((HAL_GetTick() - req_sent_ms) > REPLY_TIMEOUT_MS * 10)
		{
			USART3_StopReceiveDMA(); 
			char program_error[] = {"USART TIMEOUT!!!"};
			OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
			OLED_Refresh();
			Send_USART_TIMEOUT();
			return BT_INIT_TIMEOUT;
		}
	}
	if(usart3_cmd_buf[0] == 0x44 && usart3_cmd_buf[3] == 0xBB){
		x.all_point = usart3_cmd_buf[1]<<8|usart3_cmd_buf[2];
	}
	return 1;
}

uint8_t Send_y_all_point_rqs(){
	static const uint8_t Ctrl[3] = {0x44, Y_ALL_POINT, 0xBB};
	RX_number = 0;
	memset(usart3_cmd_buf, 0, USART3_FRAME_SIZE);
	USART3_RxStart();
	USART3_SendDMA(Ctrl, 3);
    req_sent_ms = HAL_GetTick();
    while(RX_number < USART3_FRAME_SIZE){
		RX_number = USART3_RxPoll();
		if ((HAL_GetTick() - req_sent_ms) > REPLY_TIMEOUT_MS * 10)
		{
			USART3_StopReceiveDMA(); 
			char program_error[] = {"USART TIMEOUT!!!"};
			OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
			OLED_Refresh();
			Send_USART_TIMEOUT();
			return BT_INIT_TIMEOUT;
		}
	}
	if(usart3_cmd_buf[0] == 0x44 && usart3_cmd_buf[3] == 0xBB){
		y.all_point = usart3_cmd_buf[1]<<8|usart3_cmd_buf[2];
	}
	return 1;
}
uint8_t Send_WorkSpeed_rqs(){
	static const uint8_t Ctrl[3] = {0x44, WorkSpeed, 0xBB};
	RX_number = 0;
	memset(usart3_cmd_buf, 0, USART3_FRAME_SIZE);
	USART3_RxStart();
	USART3_SendDMA(Ctrl, 3);
    req_sent_ms = HAL_GetTick();
    while(RX_number < USART3_FRAME_SIZE){
		RX_number = USART3_RxPoll();
		if ((HAL_GetTick() - req_sent_ms) > REPLY_TIMEOUT_MS * 10)
		{
			USART3_StopReceiveDMA(); 
			char program_error[] = {"USART TIMEOUT!!!"};
			OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
			OLED_Refresh();
			Send_USART_TIMEOUT();
			return BT_INIT_TIMEOUT;
		}
	}
	if(usart3_cmd_buf[0] == 0x44 && usart3_cmd_buf[3] == 0xBB){
		//先不管他
		return 1;
	}
	return 1;
}
uint8_t Send_X_Work_Orgin_rqs(){
	static const uint8_t Ctrl[3] = {0x44, X_Work_Orgin, 0xBB};
	RX_number = 0;
	memset(usart3_cmd_buf, 0, USART3_FRAME_SIZE);
	USART3_RxStart();
	USART3_SendDMA(Ctrl, 3);
    req_sent_ms = HAL_GetTick();
    while(RX_number < USART3_FRAME_SIZE){
		RX_number = USART3_RxPoll();
		if ((HAL_GetTick() - req_sent_ms) > REPLY_TIMEOUT_MS * 10)
		{
			USART3_StopReceiveDMA(); 
			char program_error[] = {"USART TIMEOUT!!!"};
			OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
			OLED_Refresh();
			Send_USART_TIMEOUT();
			return BT_INIT_TIMEOUT;
		}
	}
	if(usart3_cmd_buf[0] == 0x44 && usart3_cmd_buf[3] == 0xBB){
		x_work_orgin = usart3_cmd_buf[1]<<8|usart3_cmd_buf[2];
	}
	return 1;
}
uint8_t Send_Y_Work_Orgin_rqs(){
	static const uint8_t Ctrl[3] = {0x44, Y_Work_Orgin, 0xBB};
	RX_number = 0;
	memset(usart3_cmd_buf, 0, USART3_FRAME_SIZE);
	USART3_RxStart();
	USART3_SendDMA(Ctrl, 3);
    req_sent_ms = HAL_GetTick();
    while(RX_number < USART3_FRAME_SIZE){
		RX_number = USART3_RxPoll();
		if ((HAL_GetTick() - req_sent_ms) > REPLY_TIMEOUT_MS * 10)
		{
			USART3_StopReceiveDMA(); 
			char program_error[] = {"USART TIMEOUT!!!"};
			OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
			OLED_Refresh();
			Send_USART_TIMEOUT();
			return BT_INIT_TIMEOUT;
		}
	}
	if(usart3_cmd_buf[0] == 0x44 && usart3_cmd_buf[3] == 0xBB){
		y_work_orgin = usart3_cmd_buf[1]<<8|usart3_cmd_buf[2];
	}
	return 1;
}

int8_t UR_ReceiveDataFrames(){
  	RX_write_cusor = 0;
	static uint8_t is_flase = 0;
	static uint8_t flase_count = 0;
  
  	for(int i = 0; i < 1024;){
	  
		RX_number = 0;
		USART3_RxStart();
		if(is_flase == 0){
			Send_Next();
		}else{
			Send_Again();
		}
		req_sent_ms = HAL_GetTick();
		
		while(RX_number < USART3_FRAME_SIZE){
			
			RX_number = USART3_RxPoll();
			
			if((HAL_GetTick() - req_sent_ms) > REPLY_TIMEOUT_MS * 5){
				USART3_StopReceiveDMA(); 
				char program_error[] = {"BT_RX TIMEOUT!!!"};
				OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
				OLED_Refresh();
				Send_USART_TIMEOUT();
				return UR_RECEIVE_ERROR;
			}
		}
		
		if(usart3_cmd_buf[0] == 0x55 && usart3_cmd_buf[3] == 0xAA){
			RX_data[(RX_write_cusor % 1024)][0] = usart3_cmd_buf[1];
			RX_data[(RX_write_cusor % 1024)][1] = usart3_cmd_buf[2];
			RX_write_cusor++;
			is_flase = 0;
			flase_count = 0;
			++i;
		}else{
			is_flase = 1;
			flase_count++;
			if(flase_count == 255){
				char program_error[] = "UR error!!!";
				OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
				OLED_Refresh();
				Send_USART_TIMEOUT();
				return UR_RECEIVE_ERROR;
			}
		}
  	}
  
	char program_error[] = {"BT OK!!!"};
	OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
	OLED_Refresh();
	return 1;
}

int8_t WatingStart(){
	
	RX_number = 0;
	USART3_RxStart();

	// 无限等待直到上位机发信号
    // req_sent_ms = HAL_GetTick();
    while(RX_number < 3){
		// RX_number = USART3_RxPoll();
    	// if ((HAL_GetTick() - req_sent_ms) > REPLY_TIMEOUT_MS * 10)
    	// {
		// 	USART3_StopReceiveDMA(); 
		// 	char program_error[] = {"USART TIMEOUT!!!"};
		// 	OLED_ShowString(0, 0, program_error, OLED_FONT_08, 1);
		// 	OLED_Refresh();
		// 	Send_USART_TIMEOUT();
		// 	return BT_INIT_TIMEOUT;
		// }
	}
	if(usart3_cmd_buf[0] == 0x55 && usart3_cmd_buf[1] == RX_waiting && usart3_cmd_buf[2] == 0xAA){
		if(Send_x_all_point_rqs() != 1){
			return BT_INIT_TIMEOUT;
		}
		if(Send_y_all_point_rqs() != 1){
			return BT_INIT_TIMEOUT;
		}
		if(Send_WorkSpeed_rqs() != 1){
			return BT_INIT_TIMEOUT;
		}
		if(Send_X_Work_Orgin_rqs() != 1){
			return BT_INIT_TIMEOUT;
		}
		if(Send_Y_Work_Orgin_rqs() != 1){
			return BT_INIT_TIMEOUT;
		}
		if(UR_ReceiveDataFrames() != 1){
			return UR_RECEIVE_ERROR;
		}
		return 1;
	}
	return BT_INIT_TIMEOUT;
}



