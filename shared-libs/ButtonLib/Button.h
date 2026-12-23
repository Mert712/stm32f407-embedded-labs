typedef enum ENButtonMode
{
	btnModeSingle,
	btnModeDouble,
	btnModeLong,
	btnModeLongFirst,
	btnModeLongClicked,
	btnModeLongReleased,
	btnModeReleased,
	btnModePressed1,
	btnModePressed2,
	btnModeCount=btnModePressed2+2
}ButtonModeEN;
extern char *btnModeStr[btnModeCount];
typedef enum ENButtonState
{
	btnReleased,
	btnPressed
}ButtonStateEN;

typedef struct STButton
{
	ButtonStateEN btnState;		    // Current button state
	uint16_t btnTicks;			 	// Number of ticks since last state change
	uint16_t btnLongTicks;			// Number of ticks since last state change
	uint8_t btnDouble;		 		// Ticks between the first and the second click
	uint8_t btnLong; 		 		// Number of ticks to have a long click
	uint8_t btnLongPeriod;   		// Long press triggers a new click with this tick period
	ButtonModeEN btnMode;			// The button mode
}ButtonST;
// Initialize button object
void InitButton(ButtonST* btn, uint8_t btnDouble, uint8_t btnLong, uint8_t btnLongPeriod);
// This function is called periodically
void HitButton(ButtonST* btn, ButtonStateEN newState);
