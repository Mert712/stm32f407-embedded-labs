/*
 * uartRingBufDMA.h
 *
 *  Created on: Aug 12, 2021
 *      Author: controllerstech.com
 */

#ifndef INC_UARTRINGBUFDMA_H_
#define INC_UARTRINGBUFDMA_H_

/* Define the Size Here */
#define RxBuf_SIZE 50
#define MainBuf_SIZE 50

#ifndef __STM32F4xx_HAL_UART_H
#define UART_HandleTypeDef void
void HAL_UARTEx_ReceiveToIdle_DMA(void*, void* , int);
#endif

typedef struct UartRingBufferDmaS UartRingBufferDma;
typedef void (*UartRxEventCallback)(UartRingBufferDma *obj, uint16_t size);
// typedef void (*UartRxEventCallback)(void);
struct UartRingBufferDmaS {
	UART_HandleTypeDef *huart;   // USART handle
	DMA_HandleTypeDef *dma;   	// RX DMA handle
	uint8_t RxBuf[RxBuf_SIZE];// This is allocated for use in DMA communication
	uint8_t MainBuf[MainBuf_SIZE]; 		// The ring buffer
	uint16_t oldPos;				// The starting position in the ring buffer
	uint16_t newPos;
	uint16_t Head;
	uint16_t Tail;
	uint16_t buffSize;
	uint16_t isIdle;
	/* Timeout is in milliseconds */
	int32_t TIMEOUT;		// Put TIMEOUT-- in
	UartRxEventCallback rxCallback; // Called in HAL_UARTEx_RxEventCallback
};

/* Initialize the Ring buffer
 * It will also initialize the UART RECEIVE DMA
 * */
void Ringbuf_Init(UartRingBufferDma *ringBuff,
		UartRxEventCallback rxEventCallback, UART_HandleTypeDef *huart,
		DMA_HandleTypeDef *dma);

/* Reset the ring buffer
 * Resets the Head and Tail, also the buffers
 * */
void Ringbuf_Reset(UartRingBufferDma *ringBuff);

uint8_t checkString(UartRingBufferDma *ringBuff, char *str,
		char *buffertolookinto);

/* waits for a particular string in the Rx Buffer
 * By Default it is set to wait for "OK", you can change the string in the HAL_UARTEx_RxEventCallback function
 * This function will wait in the blocking mode, so to avoid the halt, we will also include the timeout
 * The timeout is in milliseconds
 * returns 1 on success
 * returns 0 on failure
 * */
uint8_t isConfirmed(UartRingBufferDma *ringBuff, int32_t Timeout);

/* Waits for a particular string to arrive in the incoming buffer
 * returns 1, if the string is detected
 */
int waitFor(UartRingBufferDma *ringBuff, char *string, uint32_t Timeout);

/* copies the data from the incoming buffer into the provided buffer
 * Must be used if you are sure that the data is being received
 * it will copy irrespective of, if the end string is there or not
 * if the end string gets copied, it returns 1 or else 0
 *
 */
int copyUpto(UartRingBufferDma *ringBuff, char *string, char *buffertocopyinto, uint32_t Timeout);

/* Copies the entered number of characters, after the entered string (from the incoming buffer), into the buffer
 * returns 1 on success
 * returns 0 on failure
 */
int getAfter(UartRingBufferDma *ringBuff, char *string, uint8_t numberofchars,
		char *buffertocopyinto, uint32_t Timeout);

#endif /* INC_UARTRINGBUFDMA_H_ */
