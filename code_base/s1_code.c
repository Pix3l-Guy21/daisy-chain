/* Slave-tile-1
 * second pic controller
*/

#include <xc.h>
#include <stdint.h>

#define My_Id 0x01
#define SLAVE_2 0x02
#define _XTAL_FREQ 8000000
#define LEDS1A LATCbits.LATC0
#define LEDS1B LATCbits.LATC1
#define LEDS1C LATCbits.LATC2
#define LEDS1D LATCbits.LATC3
#define START_BYTE 0xAA

#pragma config FOSC = INTIO67
#pragma config WDTEN = OFF

uint8_t last_btn_state = 0;

typedef enum {
   RX_WAIT_START,
   RX_WAIT_ID,
   RX_WAIT_CMD,
   RX_WAIT_VAL
} rx_state_t;

volatile rx_state_t rx1_state = RX_WAIT_START;
volatile uint8_t rx1_id, rx1_cmd, rx1_val;
volatile uint8_t rx1_packet_ready = 0;

volatile rx_state_t rx2_state = RX_WAIT_START;
volatile uint8_t rx2_id, rx2_cmd, rx2_val;
volatile uint8_t rx2_packet_ready = 0;

//ADC unit
uint16_t ADC_Read(uint8_t channel) {
    ADCON0 = (channel << 2) | 0x01;
    ADCON2 = 0x8E;
    __delay_us(10);
    ADCON0bits.GO = 1;
    while (ADCON0bits.GO);
    return ((ADRESH << 8) + ADRESL);
}

void UART_Init() {

   //For the first UART connection between the Slave 0 and Slave 1
   TRISCbits.TRISC6 = 0;
   TRISCbits.TRISC7 = 1;
   SPBRG1 = 51;
   RCSTA1bits.CREN = 1;
   RCSTA1bits.SPEN = 1;
   TXSTA1bits.BRGH = 1;
   TXSTA1bits.TXEN = 1;
   
   //For the second UART connection between the Slave 1 and Slave 2
   TRISDbits.TRISD6 = 0;
   TRISDbits.TRISD7 = 1;
   SPBRG2 = 51;
   RCSTA2bits.CREN = 1;
   RCSTA2bits.SPEN = 1;
   TXSTA2bits.BRGH = 1;
   TXSTA2bits.TXEN = 1;
   
}
void UART1_Write(uint8_t data) {
    while (!TXSTA1bits.TRMT); 
    TXREG1 = data;
}

void UART2_Write(uint8_t data) {
    while (!TXSTA2bits.TRMT); 
    TXREG2 = data;
}

void Send_Packet_UART1(uint8_t id, uint8_t cmd, uint8_t val) {
    UART1_Write(START_BYTE);
    UART1_Write(id);
    UART1_Write(cmd);
    UART1_Write(val);
}

void Send_Packet_UART2(uint8_t id, uint8_t cmd, uint8_t val) {
    UART2_Write(START_BYTE);
    UART2_Write(id);
    UART2_Write(cmd);
    UART2_Write(val);
}

void UART1_Rx_Handler(uint8_t byte){
    switch(rx1_state) {
        case RX_WAIT_START:
            if (byte == START_BYTE) rx1_state = RX_WAIT_ID;
            break;

        case RX_WAIT_ID:
            rx1_id = byte;
            rx1_state = RX_WAIT_CMD;
            break;

        case RX_WAIT_CMD:
            rx1_cmd = byte;
            rx1_state = RX_WAIT_VAL;
            break;

        case RX_WAIT_VAL:
            rx1_val = byte;
            rx1_state = RX_WAIT_START;
            rx1_packet_ready = 1;
            break;
    }
}

void UART2_Rx_Handler(uint8_t byte){
    switch(rx2_state) {
        case RX_WAIT_START:
            if (byte == START_BYTE) rx2_state = RX_WAIT_ID;
            break;

        case RX_WAIT_ID:
            rx2_id = byte;
            rx2_state = RX_WAIT_CMD;
            break;

        case RX_WAIT_CMD:
            rx2_cmd = byte;
            rx2_state = RX_WAIT_VAL;
            break;

        case RX_WAIT_VAL:
            rx2_val = byte;
            rx2_state = RX_WAIT_START;
            rx2_packet_ready = 1;
            break;
    }
}

void __interrupt() My_ISR(void) {

   //Interrupt from Slave 0
   if (PIR1bits.RC1IF) {
      if (RCSTA1bits.OERR) {
            RCSTA1bits.CREN = 0;
            RCSTA1bits.CREN = 1;
            rx1_state = RX_WAIT_START;
        }

        UART1_Rx_Handler(RCREG1);
   }
   
   //Interrupt from the Slave 2
    if (PIR3bits.RC2IF) {
        if (RCSTA2bits.OERR) {
            RCSTA2bits.CREN = 0;
            RCSTA2bits.CREN = 1;
            rx2_state = RX_WAIT_START;
        }

        UART2_Rx_Handler(RCREG2);
    }
}

void main(void){
   OSCCON = 0x60;
   TRISA = 0xFF;
   
   ANSELA = 0x00;
   ANSELAbits.ANSA1 = 1;
   ANSELAbits.ANSA0 = 1;
   
   //For the TX/RX
   ANSELC = 0x00;
   ANSELD = 0x00;
   TRISCbits.TRISC0 = 0;
   TRISCbits.TRISC1 = 0;
   TRISCbits.TRISC2 = 0;
   TRISCbits.TRISC3 = 0;
   TRISAbits.TRISA0 = 1;
   UART_Init();
   
   //To enable interrupts
   PIE1bits.RC1IE = 1;
   PIE3bits.RC2IE = 1;
   INTCONbits.PEIE = 1;
   INTCONbits.GIE = 1;

   while (1) {
	//For slave 1 or to slave 2
	if (rx1_packet_ready) {
	     rx1_packet_ready = 0;
	     if (rx1_id == My_Id) {
		 if (rx1_cmd == 'A') LEDS1A = rx1_val;
		 if (rx1_cmd == 'B') LEDS1B = rx1_val;
		 if (rx1_cmd == 'C') LEDS1C = rx1_val;
		 if (rx1_cmd == 'D') LEDS1D = rx1_val;
	     }
	} else {
	    Send_Packet_UART2(rx1_id, rx1_cmd, rx1_val);
	}
	
	//For slave 2 or to slave 0
	if (rx2_packet_ready) {
        rx2_packet_ready = 0;
        if (rx2_id == My_Id) {
            if (rx2_cmd == 'C') LEDS1C = rx2_val;
        } else {
            Send_Packet_UART1(rx2_id, rx2_cmd, rx2_val); 
        }
    }
	
	uint16_t current_btn_state = ADC_Read(0);
    if (current_btn_state != last_btn_state) {
        last_btn_state = current_btn_state;
        Send_Packet_UART2(SLAVE_2, 'C', current_btn_state);
    }
    uint16_t potS1 = ADC_Read(1);
    if (potS1 > 125) {
        LEDS1D = 1;
	} else {
	    LEDS1D = 0;
	}
	Send_Packet_UART2(SLAVE_2, 'C', (uint8_t)(potS1 >> 2));
   }
 }