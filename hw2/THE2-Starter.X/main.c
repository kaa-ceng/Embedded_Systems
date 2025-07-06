// ============================ //
// Do not edit this part!!!!    //
// ============================ //
// 0x300001 - CONFIG1H
#pragma config OSC = HSPLL      // Oscillator Selection bits (HS oscillator,
                                // PLL enabled (Clock Frequency = 4 x FOSC1))
#pragma config FCMEN = OFF      // Fail-Safe Clock Monitor Enable bit
                                // (Fail-Safe Clock Monitor disabled)
#pragma config IESO = OFF       // Internal/External Oscillator Switchover bit
                                // (Oscillator Switchover mode disabled)
// 0x300002 - CONFIG2L
#pragma config PWRT = OFF       // Power-up Timer Enable bit (PWRT disabled)
#pragma config BOREN = OFF      // Brown-out Reset Enable bits (Brown-out
                                // Reset disabled in hardware and software)
// 0x300003 - CONFIG1H
#pragma config WDT = OFF        // Watchdog Timer Enable bit
                                // (WDT disabled (control is placed on the SWDTEN bit))
// 0x300004 - CONFIG3L
// 0x300005 - CONFIG3H
#pragma config LPT1OSC = OFF    // Low-Power Timer1 Oscillator Enable bit
                                // (Timer1 configured for higher power operation)
#pragma config MCLRE = ON       // MCLR Pin Enable bit (MCLR pin enabled;
                                // RE3 input pin disabled)
// 0x300006 - CONFIG4L
#pragma config LVP = OFF        // Single-Supply ICSP Enable bit (Single-Supply
                                // ICSP disabled)
#pragma config XINST = OFF      // Extended Instruction Set Enable bit
                                // (Instruction set extension and Indexed
                                // Addressing mode disabled (Legacy mode))
#pragma config DEBUG = OFF      // Disable In-Circuit Debugger

// Timer Related Definitions
#define KHZ 1000UL
#define MHZ (KHZ * KHZ)
#define _XTAL_FREQ (40UL * MHZ)
// ============================ //
//             End              //
// ============================ //
#include <xc.h>

// ============================ //
//        DEFINITIONS           //
// ============================ //

// You can write struct definitions here...
typedef unsigned char uint8_t;
typedef unsigned int uint16_t;
typedef unsigned long uint32_t;

typedef signed char int8_t;
typedef signed int int16_t;
typedef signed long int32_t;
const uint8_t digit_map[10] = {
    0b00111111, 0b00000110, 0b01011011, 0b01001111,
    0b01100110, 0b01101101, 0b01111101, 0b00000111,
    0b01111111, 0b01101111
};


// ============================ //
//          GLOBALS             //
// ============================ //

// You can write globals definitions here...
volatile uint8_t hippo_bottom = 7;
volatile uint8_t hippo_size = 1;
volatile uint8_t prize_visible = 1;
volatile uint16_t total_score = 0;
volatile uint8_t round_score = 100;

volatile uint16_t blink_timer = 0;
volatile uint16_t gravity_timer = 0;
volatile uint16_t score_timer = 0;

volatile uint8_t soft_reset_active = 0;
volatile uint16_t soft_reset_timer = 0;
volatile uint8_t soft_reset_phase = 0;

// ============================ //
//          FUNCTIONS           //
// ============================ //

// You can write function definitions here...

void show_score(uint16_t score) {
    uint8_t digits[4];
    digits[0] = score % 10; //birler bas
    digits[1] = (score /10) % 10; // onlar bas
    digits[2] = (score /100) % 10; // yuzlre bas
    digits[3] = (score /1000) % 10; 
    uint8_t i = 0;
    while (i < 4) {
        PORTJ = digit_map[digits[i]];
        PORTH = (1 << (3 - i));
        __delay_ms(5);
        PORTH = 0x00;
        i++;
    }
}
void update_game_state();
// delay kullanmdaan timerla soft reset
void soft_reset() {
    PORTD = 0xFF;
    soft_reset_active = 1;
    soft_reset_timer = 0;
    soft_reset_phase = 0;
}


void update_game_state() {
    PORTD = 0x00;
    for (uint8_t i = 0;i < hippo_size; i++) {
        int8_t pos = hippo_bottom - i;
        if (pos >= 0 && pos < 8) {
            PORTD |= (1 << pos);
        }
    }
    if (prize_visible) {
        PORTD |= 0x01;
    }
    if ((hippo_bottom - (hippo_size -1)) == 0) {
        total_score += round_score;
        soft_reset();
    }
}

// ============================ //
//   INTERRUPT SERVICE ROUTINE  //
// ============================ //
__interrupt(high_priority)
void HandleInterrupt() {
    if (INTCONbits.INT0IF) {
        if (hippo_bottom > (hippo_size- 1)) {
            hippo_bottom--;
        }
        INTCONbits.INT0IF = 0;
    }

    if (INTCONbits.TMR0IF) {
    TMR0H = 0b00111100;
    TMR0L = 0b10011011;

    if (soft_reset_active) {
        soft_reset_timer +=5;
        if (soft_reset_timer >= 400) {
            soft_reset_timer = 0;
            soft_reset_phase++;

            if (soft_reset_phase % 2 == 1) {
                PORTD = 0x00;
            } else {
                PORTD = 0xFF;
            }

            if (soft_reset_phase >= 5) {
                soft_reset_active = 0;

                hippo_size++;
                if (hippo_size >= 6) hippo_size = 1;

                hippo_bottom = 7;
                round_score = 100;
                prize_visible = 1;
                blink_timer = 0;
                gravity_timer = 0;
                score_timer = 0;
            }
        }

        INTCONbits.TMR0IF = 0;
        return;
    }

    blink_timer += 5;
    gravity_timer += 5;
    score_timer += 5;

    if (blink_timer >= 500) {
        prize_visible ^= 1;
        blink_timer = 0;
    }

    if (gravity_timer >= 350) {
        if ((hippo_bottom + 1) < 8) {
            hippo_bottom++;
        }
        gravity_timer = 0;
    }

    if (score_timer >= 1000) {
        if (round_score >= 10) round_score -= 10;
        score_timer = 0;
    }

    update_game_state();
    INTCONbits.TMR0IF = 0;
}

}

// ============================ //
//            MAIN              //
// ============================ //
void main() {
    TRISD = 0x00;
    TRISBbits.TRISB0 = 1;
    TRISH = 0x00;
    TRISJ = 0x00;
    PORTD = 0x00;
    PORTH = 0x0F;
    PORTJ = 0x00;

    show_score(0);
    __delay_ms(1000);

    INTCONbits.GIE = 1;
    INTCONbits.PEIE = 1;
    INTCONbits.INT0IE = 1;
    INTCONbits.INT0IF = 0;
    INTCON2bits.INTEDG0 = 0;

    T0CON = 0b10000000;
    T0CONbits.PSA = 1;
    TMR0H = 0b00111100;   // 60 yap
    TMR0L = 0b10011011;

    INTCONbits.TMR0IE = 1;
    INTCONbits.TMR0IF = 0;

    
    while (1) {
        show_score(total_score);
    }
}