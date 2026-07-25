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
 * @brief Calculate CRC-16 (CCITT, poly 0x1021, init 0xFFFF)
 * @param pData Pointer to data buffer
 * @param len Length of data
 * @return 16-bit CRC value
 */
static uint16_t Calculate_CRC16(const uint8_t *pData, uint16_t len)
{
	uint16_t crc = 0xFFFF;
	uint16_t i;
	uint8_t j;

	for (i = 0; i < len; i++)
	{
		crc ^= ((uint16_t)pData[i] << 8);
		for (j = 0; j < 8; j++)
		{
			if (crc & 0x8000)
			{
				crc = (crc << 1) ^ 0x1021;
			}
			else
			{
				crc = (crc << 1);
			}
		}
	}
	return crc;
}

/*****************************************************************************
* Function		: main
* Description	: Receive data from PC via UART0, package into frame
*               (AA 01 7E LEN DATA CRC_H CRC_L 7F), and send out via UART1.
* Input			: None
* Output		: None
* Return		: None
* Note			: URXD0:P0.11, UTXD0:P0.10 | URXD1:P1.8, UTXD1:P1.9
*****************************************************************************/
int	main(void)
{
	uint8_t rx_buf[64];
	uint8_t frame[75];
	uint8_t rx_len = 0;
	uint8_t i = 0;
	uint16_t crc = 0;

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
	//Configure UART1 pin mapping: URXD1:P1.8, UTXD1:P1.9
	SN_PFPA->UART1 = 0 | (0 << 2);
	
	//Initialize UART0 and UART1 (Baudrate 115200, 8N1, RX Interrupt Enabled)
	UART0_Init();
	UART1_Init();
	
	//Initialize Watchdog Timer (~250ms)
	WDT_Init();

	//Send startup notice over UART0 so PC terminal confirms connection
	UART0_SendString("\r\n[UART0 Ready] Type data to send (Data will be framed and sent to UART1)...\r\n");

	while (1)
	{
		//1. Feed Watchdog Timer
		__WDT_FEED_VALUE;

		//2. Receive data from PC via UART0, echo to PC terminal, and send framed packet out via UART1
		if (UART0_IsDataAvailable())
		{
			rx_len = 0;
			// Collect available bytes from UART0 RX ring buffer (up to 64 bytes)
			while (UART0_IsDataAvailable() && (rx_len < 64))
			{
				UART0_GetByte(&rx_buf[rx_len]);
				
				/******************************************************************/
				/* >>> PHẦN ECHO KÝ TỰ VỀ TERMINAL PC (UART0) <<<                  */
				/* Phản hồi ký tự vừa nhập lại UART0 để Terminal PC hiển thị chữ  */
				/* (Nếu comment/xóa đoạn này, màn hình Terminal PC sẽ bị trống)   */
				/******************************************************************/
				UART0_SendByte(rx_buf[rx_len]);
				if (rx_buf[rx_len] == '\r')
				{
					UART0_SendByte('\n'); // Tự động xuống dòng khi bấm Enter (\r)
				}
				/******************************************************************/

				rx_len++;
			}

			if (rx_len > 0)
			{
				// Construct frame: AA 01 7E LEN DATA CRC_H CRC_L 7F
				frame[0] = 0xAA;
				frame[1] = 0x01;
				frame[2] = 0x7E;
				frame[3] = rx_len;

				for (i = 0; i < rx_len; i++)
				{
					frame[4 + i] = rx_buf[i];
				}

				// Calculate CRC16 over frame bytes [AA 01 7E LEN DATA] (total len: 4 + rx_len)
				crc = Calculate_CRC16(frame, 4 + rx_len);

				frame[4 + rx_len] = (uint8_t)((crc >> 8) & 0xFF);	// CRC_H
				frame[5 + rx_len] = (uint8_t)(crc & 0xFF);				// CRC_L
				frame[6 + rx_len] = 0x7F;                          // Trailer (7F)

				// Send frame via UART1 (Total bytes = 7 + rx_len)
				for (i = 0; i < (7 + rx_len); i++)
				{
					UART1_SendByte(frame[i]);
				}
			}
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
	SN_GPIO2->CFG = 0x00A82AA;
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

