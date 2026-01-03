/* Slave-tile-2
 * third pic controller
*/

#include <xc.h>

#define _XTAL_FREQ 8000000
#define My_Id 0x02
#define SLAVE_1 0x01
#define LEDS2A LATCbits.LATC1
#define LEDS2B LATCbits.LATC0
#define LEDS2C LATCbits.LATC2
#define LEDS2D LATCbits.LATC3
#define START_BYTE 0xAA

#pragma config FOSC = INTIO67
#pragma config WDTEN = OFF

typedef enum {
    RX_WAIT_START,
    RX_WAIT_ID,
    RX_WAIT_CMD,
    RX_WAIT_VAL
} rx_state_t;

volatile rx_state_t rx_state = RX_WAIT_START;
volatile uint8_t rx_id, rx_cmd, rx_val;
volatile uint8_t packet_ready = 0;
uint8_t last_btn = 0;
uint8_t last_sw_state = 0;

void UART_Init() {
   TRISCbits.TRISC6 = 0;
   TRISCbits.TRISC7 = 1;
   SPBRG1 = 51;
   RCSTA1bits.CREN = 1;
   RCSTA1bits.SPEN = 1;
   TXSTA1bits.BRGH = 1;
   TXSTA1bits.TXEN = 1;
}

void UART_Rx_Handler(uint8_t byte)
{
    switch(rx_state) {
        case RX_WAIT_START:
            if (byte == START_BYTE)
                rx_state = RX_WAIT_ID;
            break;

        case RX_WAIT_ID:
            rx_id = byte;
            rx_state = RX_WAIT_CMD;
            break;

        case RX_WAIT_CMD:
            rx_cmd = byte;
            rx_state = RX_WAIT_VAL;
            break;

        case RX_WAIT_VAL:
            rx_val = byte;
            rx_state = RX_WAIT_START;
            packet_ready = 1;
            break;
    }
}

void __interrupt() Slave2_ISR(void)
{
    if (PIR1bits.RC1IF) {
        if (RCSTA1bits.OERR) {
            RCSTA1bits.CREN = 0;
            RCSTA1bits.CREN = 1;
            rx_state = RX_WAIT_START;
        }

        UART_Rx_Handler(RCREG1);
    }
}

void UART_Write(uint8_t data) {
    while (!TXSTA1bits.TRMT); 
    TXREG1 = data;
}

void Send_Packet(uint8_t id, uint8_t cmd, uint8_t val) {
    UART_Write(START_BYTE);
    UART_Write(id);
    UART_Write(cmd);
    UART_Write(val);
}

void PWM_Init(void) {
    
    TRISCbits.TRISC1 = 0; 
    TRISCbits.TRISC2 = 0;

    PR2 = 255; 

    CCP1CON = 0x0C; 
    CCP2CON = 0x0C; 

    T2CONbits.T2CKPS = 0b10;
    T2CONbits.TMR2ON = 1;
}

void Set_PWM_RC2(uint8_t level) {
   if (level > PR2) level = PR2;
    CCPR1L = level; 
}

void Set_PWM_RC1(uint8_t level) {
    if (level > PR2) level = PR2;
    CCPR2L = level; 
}

void main(void) {
   OSCCON = 0x60;
   
   TRISD = 0xFF;
   ANSELD = 0x00;
   ANSELDbits.ANSD2 = 1;
   
   ANSELC = 0x00;
   TRISCbits.TRISC0 = 0;
   TRISCbits.TRISC1 = 0;
   TRISCbits.TRISC2 = 0;
   TRISCbits.TRISC3 = 0;
   PIE1bits.RC1IE = 1;
   INTCONbits.PEIE = 1;
   INTCONbits.GIE = 1;
   
   PWM_Init();
   UART_Init();
   
    while (1){
        uint8_t current_sw_state = PORTDbits.RD0;
        if (current_sw_state != last_sw_state) {
        __delay_ms(20);
        if (PORTDbits.RD0 == current_sw_state) { 
            last_sw_state = current_sw_state;
            Send_Packet(SLAVE_1, 'C', current_sw_state);
        }
        }
        if (packet_ready) {
            packet_ready = 0;

            if (rx_id == My_Id) {
                if (rx_cmd == 'A') Set_PWM_RC1(rx_val);
                if (rx_cmd == 'B') LEDS2B = rx_val;
                if (rx_cmd == 'C') Set_PWM_RC2(rx_val);
            }
        }

        uint8_t btn = PORTDbits.RD1;

        if (btn != last_btn) {
            last_btn = btn;
            Send_Packet(0x00, 'F', btn);   
        }
    }
}