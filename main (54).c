#include "stdbool.h"
#include "stdint.h"
#include "inc/hw_types.h"
#include "inc/hw_gpio.h"
#include "driverlib/pin_map.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/gpio.c"
#include "inc/hw_memmap.h"
#include "driverlib/uart.h"
#include "driverlib/uart.c"
#include "inc/hw_uart.h"



int main(void)
{
    SysCtlClockSet(SYSCTL_SYSDIV_5|SYSCTL_USE_PLL|SYSCTL_XTAL_16MHZ|SYSCTL_OSC_MAIN);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);

    GPIOPinConfigure(GPIO_PA0_U0RX);
    GPIOPinConfigure(GPIO_PA1_U0TX);
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0|GPIO_PIN_1);

    UARTConfigSetExpClk(UART0_BASE, SysCtlClockGet(), 9600,
                        UART_CONFIG_WLEN_8|UART_CONFIG_STOP_ONE|UART_CONFIG_PAR_NONE);

    UARTEnable(UART0_BASE);

    int gelenchar, gelenchar2;
    UARTCharPut(UART0_BASE, 'A');
    UARTCharPut(UART0_BASE, 'B');
    UARTCharPut(UART0_BASE, 'C');

	while(1){
	    if(UARTCharsAvail(UART0_BASE))
	    {
	        gelenchar= UARTCharGet(UART0_BASE);

	        UARTCharPut(UART0_BASE, 'a');
	        UARTCharPut(UART0_BASE, 'c');
	        UARTCharPut(UART0_BASE, 'k');

	    }


	}
}
