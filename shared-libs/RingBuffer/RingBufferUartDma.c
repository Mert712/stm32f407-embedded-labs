/*
 * uartRingBufDMA.c
 *
 *  Created on: Aug 12, 2021
 *      Author: controllerstech.com
 */

#include "main.h"
#include "RingBufferUartDma.h"

#include "string.h"
#ifndef __STM32F4xx_HAL_UART_H
void HAL_UARTEx_ReceiveToIdle_DMA(void*, void* , int)
{

}
#endif

// This is default rx event handler.
void ringRxEventCallback(UartRingBufferDma *ringBuff, uint16_t Size) {
	/* If the data in large and it is about to exceed the buffer size, we have to route it to the start of the buffer
	 * This is to maintain the circular buffer
	 * The old data in the main buffer will be overlapped
	 */
	if (ringBuff->Head + Size > MainBuf_SIZE) // If the current position + new data size is greater than the main buffer
	{
		uint16_t szCopy = MainBuf_SIZE - ringBuff->Head; // find out how much space is left in the main buffer
		memcpy((uint8_t*) ringBuff->MainBuf + ringBuff->Head, (uint8_t*) ringBuff->RxBuf, szCopy); // copy data in that remaining space
		memcpy((uint8_t*) ringBuff->MainBuf, (uint8_t*) ringBuff->RxBuf + szCopy,
				(Size - szCopy));  // copy the remaining data
		ringBuff->Head = (Size - szCopy);  // update the position
	}
	/* if the current position + new data size is less than the main buffer
	 * we will simply copy the data into the buffer and update the position
	 */
	else {
		memcpy((uint8_t*) ringBuff->MainBuf + ringBuff->Head, (uint8_t*) ringBuff->RxBuf, Size);
		ringBuff->Head = Size + ringBuff->Head;
	}
	ringBuff->buffSize += Size;
	/* Update the position of the Tail
	 * If the current position + new size is less then the buffer size, do not update Tail
	 * Or else the tail will be equal to the head and the data between old tail and new head is overwritten
	 */
	if(ringBuff->buffSize > MainBuf_SIZE)
	{
		ringBuff->Tail = ringBuff->Head;
		ringBuff->buffSize = MainBuf_SIZE;
	}
	/* start the DMA again */
	HAL_UARTEx_ReceiveToIdle_DMA(ringBuff->huart, (uint8_t*) ringBuff->RxBuf, RxBuf_SIZE);
	__HAL_DMA_DISABLE_IT(ringBuff->dma, DMA_IT_HT);
}

/* Initialize the Ring Buffer */
void Ringbuf_Init(UartRingBufferDma *ringBuff,
		UartRxEventCallback rxEventCallback, UART_HandleTypeDef *huart,
		DMA_HandleTypeDef *dma) {
	ringBuff->huart = huart;
	ringBuff->dma = dma;
	memset(ringBuff->RxBuf, '\0', RxBuf_SIZE);
	memset(ringBuff->MainBuf, '\0', MainBuf_SIZE);

	ringBuff->Head = ringBuff->Tail = 0;
	ringBuff->oldPos = 0;
	ringBuff->newPos = 0;
	ringBuff->buffSize = 0;
	ringBuff->rxCallback =
			rxEventCallback ? rxEventCallback : ringRxEventCallback;
	HAL_UARTEx_ReceiveToIdle_DMA(ringBuff->huart, ringBuff->RxBuf, RxBuf_SIZE);
	__HAL_DMA_DISABLE_IT(ringBuff->dma, DMA_IT_HT);
}

/* Resets the Ring buffer */
void Ringbuf_Reset(UartRingBufferDma *ringBuff) {
	memset(ringBuff->MainBuf, '\0', MainBuf_SIZE);
	memset(ringBuff->RxBuf, '\0', RxBuf_SIZE);
	ringBuff->Tail = 0;
	ringBuff->Head = 0;
	ringBuff->oldPos = 0;
	ringBuff->newPos = 0;
}

/* checks, if the entered string is present in the given buffer ?
 * Returns 1 on Success
 * Returns 0 on Failure
 * */
uint8_t checkString(UartRingBufferDma *ringBuff, char *str,
		char *buffertolookinto) {
	int stringlength = strlen(str);
	int bufferlength = strlen(buffertolookinto);
	int so_far = 0;
	int indx = 0;
	repeat: while (str[so_far] != buffertolookinto[indx]) {
		indx++;
		if (indx > bufferlength)
			return 0;
	}

	if (str[so_far] == buffertolookinto[indx]) {
		while (str[so_far] == buffertolookinto[indx]) {
			so_far++;
			indx++;
		}
	}

	if (so_far != stringlength) {
		so_far = 0;
		if (indx >= bufferlength)
			return 0;
		goto repeat;
	}

	if (so_far == stringlength)
		return 1;
	else
		return 0;
}


/* Waits for a particular string to arrive in the incoming buffer... It also increments the tail
 * returns 1, if the string is detected
 * return 0, in case of the timeout
 */
int waitFor(UartRingBufferDma *ringBuff, char *string, uint32_t Timeout) {
	int so_far = 0;
	int len = strlen(string);

	ringBuff->TIMEOUT = Timeout;

	while (!ringBuff->buffSize && ringBuff->TIMEOUT);  // let's wait for the data to show up

	again:
	/* If the data doesn't show up, then return 0 */
	if (ringBuff->TIMEOUT <= 0)
		return 0;

	/* if the incoming data does not match with the string, we will simply increment the index
	 * And wait for the string to arrive in the incoming data
	 * */
	while (ringBuff->MainBuf[ringBuff->Tail] != string[so_far]) // peek in the rx_buffer to see if we get the string
	{
		if (ringBuff->TIMEOUT <= 0)
			return 0;

		if (!ringBuff->buffSize)
			goto again;
		ringBuff->Tail++;
		ringBuff->buffSize--;
		if (ringBuff->Tail == MainBuf_SIZE)
			ringBuff->Tail = 0;
	}

	/* If the incoming data does match with the string, we will return 1 to indicate this */
	while (ringBuff->MainBuf[ringBuff->Tail] == string[so_far]) // if we got the first letter of the string
	{
		if (ringBuff->TIMEOUT <= 0)
			return 0;
		so_far++;

		if (!ringBuff->buffSize)
			goto again;
		ringBuff->Tail++;
		ringBuff->buffSize--;
		if (ringBuff->Tail == MainBuf_SIZE)
			ringBuff->Tail = 0;
		if (so_far == len)
			return 1;
	}
	HAL_Delay(10);
	if ((so_far != len) && ringBuff->buffSize)
	{
		goto again;
	} else {
		so_far = 0;
		goto again;
	}
	return 0;
}

/* copies the data from the incoming buffer into our buffer
 * Must be used if you are sure that the data is being received
 * it will copy irrespective of, if the end string is there or not
 * if the end string gets copied, it returns 1 or else 0
 *
 */
int copyUpto(UartRingBufferDma *ringBuff, char *string, char *buffertocopyinto,
		uint32_t Timeout) {
	int so_far = 0;
	int len = strlen(string);
	int indx = 0;

	ringBuff->TIMEOUT = Timeout;
	while (!ringBuff->buffSize && ringBuff->TIMEOUT)
		;
	again:

	if (ringBuff->TIMEOUT <= 0)
		return 0;

	/* Keep copying data until the string is found in the incoming data */
	while (ringBuff->MainBuf[ringBuff->Tail] != string[so_far]) {
		buffertocopyinto[indx] = ringBuff->MainBuf[ringBuff->Tail];

		if (!ringBuff->buffSize)
			goto again;
		ringBuff->Tail++;
		ringBuff->buffSize--;
		indx++;
		if (ringBuff->Tail == MainBuf_SIZE)
			ringBuff->Tail = 0;
	}

	/* If the string is found, copy it and return 1
	 * or else goto again: and keep copying
	 */
	while (ringBuff->MainBuf[ringBuff->Tail] == string[so_far]) {
		so_far++;
		buffertocopyinto[indx++] = ringBuff->MainBuf[ringBuff->Tail++];
		ringBuff->buffSize--;
		if (ringBuff->Tail == MainBuf_SIZE)
			ringBuff->Tail = 0;
		if (so_far == len)
		{
			buffertocopyinto[indx-len] = 0;
			return 1;
		}
	}
	HAL_Delay(10);
	if ((so_far != len) && ringBuff->buffSize) {
		goto again;
	} else {
		so_far = 0;
		goto again;
	}
	return 0;
}

/* Copies the entered number of characters, after the entered string (from the incoming buffer), into the buffer
 * returns 1, if the string is copied
 * returns 0, in case of the timeout
 */
int getAfter(UartRingBufferDma *ringBuff, char *string, uint8_t numberofchars,
		char *buffertocopyinto, uint32_t Timeout) {
	if ((waitFor(ringBuff, string, Timeout)) != 1)
		return 0;
//	ringBuff->TIMEOUT = Timeout/3;
//	while (ringBuff->TIMEOUT > 0);
	HAL_Delay(100);
	for (int indx = 0; indx < numberofchars; indx++) {
		if (ringBuff->Tail == MainBuf_SIZE)
			ringBuff->Tail = 0;
		buffertocopyinto[indx] = ringBuff->MainBuf[ringBuff->Tail++]; // save the data into the buffer... increments the tail
		ringBuff->buffSize--;
	}
	return 1;
}


