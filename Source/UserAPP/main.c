/******************** (C) COPYRIGHT 2023 SONiX *******************************
* COMPANY:		SONiX
* DATE:				2023/11
* AUTHOR:			SA1
* IC:					SN32F400
*____________________________________________________________________________
*	REVISION	Date				User		Description
*	1.0				2023/11/06	SA1			1. First version released
*																2. Compatible to CMSIS DFP Architecture in Keil MDK v5.X (http://www.keil.com/dd2/pack/)
*																3. Run HexConvert to generate bin file and show checksum after building.
*
*____________________________________________________________________________
* THE PRESENT SOFTWARE WHICH IS FOR GUIDANCE ONLY AIMS AT PROVIDING CUSTOMERS
* WITH CODING INFORMATION REGARDING THEIR PRODUCTS TIME TO MARKET.
* SONiX SHALL NOT BE HELD LIABLE FOR ANY DIRECT, INDIRECT OR CONSEQUENTIAL 
* DAMAGES WITH RESPECT TO ANY CLAIMS ARISING FROM THE CONTENT OF SUCH SOFTWARE
* AND/OR THE USE MADE BY CUSTOMERS OF THE CODING INFORMATION CONTAINED HEREIN 
* IN CONNECTION WITH THEIR PRODUCTS.
*****************************************************************************/

/*_____ I N C L U D E S ____________________________________________________*/
#include <SN32F400.h>
#include <SN32F400_Def.h>
#include "..\Driver\GPIO.h"
#include "..\Driver\WDT.h"
#include "..\Driver\UART.h"
#include "..\Driver\Utility.h"
#include "..\Module\KeyScan.h"
#include "..\Module\Buzzer.h"
#include "..\Driver\CT16B0.h"
#include "..\Driver\CT16B1.h"
/*_____ D E C L A R A T I O N S ____________________________________________*/
void PFPA_Init(void);
void NotPinOut_GPIO_init(void);
void GPIO_Init(void);

/*_____ D E F I N I T I O N S ______________________________________________*/
#ifndef	SN32F407					//Do NOT Remove or Modify!!!
	#error Please install SONiX.SN32F4_DFP.0.0.18.pack or version >= 0.0.18
#endif
#define	PKG						SN32F407				//User SHALL modify the package on demand (SN32F407)

/*_____ M A C R O S ________________________________________________________*/

/*_____ F U N C T I O N S __________________________________________________*/

/**
 * @brief  Map KeyScan code to ASCII character
 */
static char GetKeyChar(uint8_t keyCode)
{
	switch (keyCode)
	{
		case KEY_1:  return '1';
		case KEY_2:  return '2';
		case KEY_3:  return '3';
		case KEY_4:  return '4';
		case KEY_5:  return '5';
		case KEY_6:  return '6';
		case KEY_7:  return '7';
		case KEY_8:  return '8';
		case KEY_9:  return '9';
		case KEY_10: return '0';
		case KEY_11: return '*';
		case KEY_12: return '#';
		case KEY_13: return 'A';
		case KEY_14: return 'B';
		case KEY_15: return 'C';
		case KEY_16: return 'D';
		default:     return '?';
	}
}

/*****************************************************************************
* Function		: main
* Description	: UART0 Transceiver & Keyboard Input Demo using Interrupts
* Input			: None
* Output		: None
* Return		: None
* Note			: Connect P0.10(UTXD0) and P0.11(URXD0) or PC USB-UART TTL module
*****************************************************************************/
int	main(void)
{
	uint8_t rx_byte = 0;
	uint16_t key_action = 0;
	uint8_t key_code = 0;
	char key_char = 0;

	//System Clock initialization
	SystemInit();
	SystemCoreClockUpdate();				//Must call for SN32F400, Please do NOT remove!!!

	PFPA_Init();										//User shall set PFPA if used, do NOT remove!!!

	//Set status of GPIOs which are NOT pin-out to input pull-up
	NotPinOut_GPIO_init();

	//User Code starts HERE
	SN_SYS0->EXRSTCTRL_b.RESETDIS = 0;
	
	GPIO_Init();								//Initial GPIO
	
	//Configure UART0 pin mapping: URXD0:P0.11, UTXD0:P0.10
	SN_PFPA->UART0 = 0 | (0 << 2);
	
	//Initialize UART0 (Baudrate 115200, 8N1, RX Interrupt Enabled)
	UART0_Init();
	
	//Initialize Watchdog Timer (~250ms)
	WDT_Init();

	//Send welcome banner over UART0
	UART0_SendString("\r\n========================================\r\n");
	UART0_SendString("  SN32F407 UART Transceiver & Keypad Demo \r\n");
	UART0_SendString("========================================\r\n");
	UART0_SendString("1. Type from PC Keyboard (UART RX Interrupt Enabled)\r\n");
	UART0_SendString("2. Press EVK Matrix Keypad buttons to transmit key data\r\n\r\n");

	while (1)
	{
		//1. Feed Watchdog Timer
		__WDT_FEED_VALUE;

		//2. Process UART RX Data received via Interrupt (from PC Keyboard)
		if (UART0_IsDataAvailable())
		{
			if (UART0_GetByte(&rx_byte))
			{
				//Echo received byte & display notice
				UART0_SendString("[UART RX Interrupt] Received: '");
				UART0_SendByte(rx_byte);
				UART0_SendString("'\r\n");
			}
		}

		//3. Scan EVK Board Matrix Keypad (Hardware Input)
		key_action = KeyScan();
		if ((key_action & KEY_PUSH_FLAG) == KEY_PUSH_FLAG)
		{
			key_code = (uint8_t)(key_action & 0x00FF);
			key_char = GetKeyChar(key_code);

			UART0_SendString("[EVK Keypad] Key Pushed: '");
			UART0_SendByte((uint8_t)key_char);
			UART0_SendString("'\r\n");
		}
	}
}
/*****************************************************************************
* Function		: NotPinOut_GPIO_init
* Description	: Set the status of the GPIO which are NOT pin-out to input pull-up. 
* Input				: None
* Output			: None
* Return			: None
* Note				: 1. User SHALL define PKG on demand.
*****************************************************************************/
void NotPinOut_GPIO_init(void)
{
#if (PKG == SN32F405)
	//set P0.4, P0.6, P0.7 to input pull-up
	SN_GPIO0->CFG = 0x00A008AA;
	//set P1.4 ~ P1.12 to input pull-up
	SN_GPIO1->CFG = 0x000000AA;
	//set P3.8 ~ P3.11 to input pull-up
	SN_GPIO3->CFG = 0x0002AAAA;
#elif (PKG == SN32F403)
	//set P0.4 ~ P0.7 to input pull-up
	SN_GPIO0->CFG = 0x00A000AA;
	//set P1.4 ~ P1.12 to input pull-up
	SN_GPIO1->CFG = 0x000000AA;
	//set P2.5 ~ P2.6, P2.10 to input pull-up
	SN_GPIO2->CFG = 0x000A82AA;
	//set P3.0, P3.8 ~ P3.13 to input pull-up
	SN_GPIO3->CFG = 0x0000AAA8;
#endif
}

/*****************************************************************************
* Function		: HardFault_Handler
* Description	: ISR of Hard fault interrupt
* Input			: None
* Output		: None
* Return		: None
* Note			: None
*****************************************************************************/
void HardFault_Handler(void)
{
	NVIC_SystemReset();
}
