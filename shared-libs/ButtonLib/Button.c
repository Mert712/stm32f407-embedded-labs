#include <stdint.h>
#include "Button.h"
char *btnModeStr[btnModeCount] = {"SG","DB","LP","LF","LC","LR","__","P1","P2"};
void InitButton(ButtonST* btn, uint8_t btnDouble, uint8_t btnLong, uint8_t btnLongPeriod)
{
	btn->btnDouble = btnDouble;
	btn->btnLong = btnLong;
	btn->btnLongPeriod = btnLongPeriod;
	btn->btnMode = btnModeReleased;
	btn->btnState = btnReleased;
	btn->btnTicks = 0;
	btn->btnLongTicks = 0;
}

void HitButton(ButtonST* btn, ButtonStateEN newState)
{
	if(newState != btn->btnState)
	{
		if(newState == btnPressed)
		{	// Rising edge
			// Button just pressed
			if(btn->btnMode == btnModePressed1)
				btn->btnMode = btnModePressed2;
			else
				btn->btnMode = btnModePressed1;
		}
		else
		{	// Falling edge, wait a little bit for double click to get a single click
			switch (btn->btnMode)
			{
				case btnModePressed2:
					btn->btnMode = btnModeDouble;
					break;
				case btnModeLong:
				case btnModeLongFirst:
				case btnModeLongClicked:
					btn->btnMode = btnModeLongReleased;
					btn->btnLongTicks = 0;
					break;
				default:
					break;
			}
		}
		// Reset counter and state
		btn->btnTicks = 0;
		btn->btnState = newState;
	}else
	{
		btn->btnTicks++;
		// Keep button pressed or released
		switch (btn->btnMode)
		{
		case btnModePressed1:
			if(newState == btnReleased)
			{
				if(btn->btnTicks >= btn->btnDouble)
					btn->btnMode = btnModeSingle;
			}
			else
			{
				if(btn->btnTicks >= btn->btnLong)
					btn->btnMode = btnModeLongFirst;
			}
			break;
		case btnModeLongClicked:
			btn->btnLongTicks = 1;
			if(btn->btnLongPeriod > btn->btnLongTicks)
				btn->btnMode = btnModeLong;
			break;
		case btnModeLongFirst:
			btn->btnMode = btnModeLong;
		case btnModeLong:
			btn->btnLongTicks++;
			if(btn->btnLongTicks >= btn->btnLongPeriod)
				btn->btnMode = btnModeLongClicked;
			break;
		case btnModeSingle:
		case btnModeLongReleased:
		case btnModeDouble:
			btn->btnMode = btnModeReleased;
			break;
		default:
			break;
		}
	}
}
