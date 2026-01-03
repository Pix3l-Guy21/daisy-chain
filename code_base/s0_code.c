/* Master PIC or Slave-tile-0
 * Master or first pic controller
*/

#include <xc.h>
#include <stdint.h>

#define _XTAL_FREQ 8000000
#define My_Id 0x00
#define SLAVE_1 0x01
#define SLAVE_2 0x02
#define LEDM1 LATBbits.LATB0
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

void UART_Init() {
   ANSELCbits.ANSC7 = 0;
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
    switch(rx_state)
    {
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

void __interrupt() Slave0_ISR(void)
{
    if (PIR1bits.RC1IF)
    {
        if (RCSTA1bits.OERR)
        {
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

uint16_t ADC_Read(uint8_t channel) {
    ADCON0 = (channel << 2) | 0x01;
    ADCON2 = 0x8E;
    __delay_us(10);
    ADCON0bits.GO = 1;
    while (ADCON0bits.GO);
    return ((ADRESH << 8) + ADRESL);
}

void main(void) {
    OSCCON = 0x60;

    TRISA = 0xFF;
    ANSELA = 0x00;
    ANSELAbits.ANSA2 = 1;

    TRISBbits.TRISB0 = 0;

    ANSELC = 0x00;

    PIE1bits.RC1IE = 1;
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;
    UART_Init();

    uint8_t last_sw_state = 0;
    uint8_t last_btn_state = 0;
    uint8_t last_send_val = 0; 
    uint8_t threshold = 2;
    
    while (1){
        if (packet_ready) {
            packet_ready = 0;
            if (rx_id == My_Id) {
                if (rx_cmd == 'F') LEDM1 = rx_val;
            }
        }
        // Switch M1
        uint8_t current_sw_state = PORTAbits.RA0;
        if (current_sw_state != last_sw_state) {
            last_sw_state = current_sw_state;
            Send_Packet(SLAVE_1, 'A', current_sw_state);
        }
        // pot M1
        uint16_t raw_val = ADC_Read(2);
        uint8_t send_val = (uint8_t)(raw_val >> 2);

        int16_t diff = (int16_t)send_val - (int16_t)last_send_val;
        if (diff < 0) diff = -diff;
        // pot M1 to SLAVE 2
        if (diff >= threshold) {
            Send_Packet(SLAVE_2, 'A', send_val);
            last_send_val = send_val;
        }
        // pot M1 to SLAVE 1
        static uint8_t last_threshold_state = 0xFF;
        uint8_t current_threshold_state = (raw_val > 125) ? 1 : 0;
        
        if (current_threshold_state != last_threshold_state) {
            Send_Packet(SLAVE_1, 'B', current_threshold_state);
            last_threshold_state = current_threshold_state;
        }
        // Push button M1
        uint8_t current_btn_state = PORTAbits.RA1;
        if (current_btn_state != last_btn_state) {
            __delay_ms(20); 
            if (PORTAbits.RA1 == current_btn_state) {
                last_btn_state = current_btn_state;
                Send_Packet(SLAVE_2, 'B', current_btn_state);
            }
        }
        __delay_ms(20);
    }
 }