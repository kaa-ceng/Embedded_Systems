/*
 * File:   main.c
 * Author: Group 8
 *
 * 
 */
#include "pragmas.h"
#include <xc.h>

// Car structure
typedef struct {
    int plate;
    unsigned long entry_time;
    char is_subscribed;
    char level;
    int spot;
} Car;


char hello[6] = "hello";
unsigned char hello_ind = 0;
char hello_chr = 0;
char rcvd_chr = 0;
volatile unsigned char seg_buffer[4] = {0};   // segment codes for D0-D3
volatile unsigned char seg_digit   = 0;       // which digit is lit right now


/* forward declarations */
void  handle_message_type(int message_code);

void  init_parking_lot(void);
void  init_reserved(void);

int   level_to_index(char level);

void  add_to_car_queue(int plate, char is_subscribed);
void  remove_from_car_queue(void);
void  process_next_car_in_queue(void);

void  enqueueMessage(char *msg, int len);
void  sendMessage(void);

void  process_command(volatile char *buf, unsigned char len);

void  transmitCharAndHello(char chr);
void  transmitData(void);

/* interrupt service routine */
void  __interrupt(high_priority) highPriorityISR(void);

void  init_int(void);
void  init_adc(void);

void  init_7segment(void);
void  init_display_timer(void);

void  refresh_display_full(int value);
void  refresh_display_2digits(int value);
void  display_7segment(void);

int   get_empty_spaces_for_level(char level);

Car  *find_parked_car(int plate);
void  remove_parked_car(int plate);

/*
 * global variables
*/

int timer_counter = 0;
unsigned long total_ticks = 0;     // for time check
char parking_lot_level = 'A';
char show_lot_level = 'A';         // will be used for potentiometer
int empty_spaces = 40;             // 4 levels and 10 spots per level


char message_queue[20][12];  
int queue_size = 0;                // beginning there is no message in the queue
int message_queue_head = 0;        // first message index
int message_queue_tail = 0;        // last message index

// variables for handling message type
int current_plate = 0;      // plate number 
int current_spot = 0;       // spot number 
int parking_fee = 0;        // fee in minutes 
int parking_duration = 0;   // duration in 100 ms units
unsigned long total_money = 0;
char display_mode = 0;      // 0: money, 1: empty spaces



// simulation state
volatile char command_text[16]; // buffer for command text
volatile unsigned char command_index = 0; // index for command text
volatile unsigned char simulation_state = 0; // 0: waiting, 1: running, 2: finished


int parking_lot[4][10];     // parking lot array, 0 = empty, plate number = occupied

/*
 * initialize parking lot
 * all spots are empty at the beginning
*/
void init_parking_lot() {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 10; j++) {
            parking_lot[i][j] = -1; // all spots are empty
        }
    }
}




// Car queue - for cars waiting to park
Car car_queue[16]; // max 16 cars in queue
int car_queue_size = 0; // number of cars in queue
int car_queue_head = 0; 
int car_queue_tail = 0;

// array to track parked cars and their entry times
Car parked_cars[40]; // max 40 parked cars
int parked_cars_count = 0;

// subscribed parking lot
int reserved[4][10]; // 4 levels and 10 spots per level

// reserved parking lot initialization
void init_reserved() {
    for(int i = 0; i < 4; i++) {
        for (int j = 0; j < 10; j++) {
            reserved[i][j] = -1;
        }
    }
}

// level mapping
int level_to_index(char level) {
    switch(level) {
        case 'A': 
            return 0;
            break;
        case 'B': 
            return 1;
            break;
        case 'C': 
            return 2;
            break;
        case 'D': 
            return 3;
            break;
        default: 
            return 3;
    }
}

// find a parked car by plate number
Car* find_parked_car(int plate) {
    for (int i = 0; i < parked_cars_count; i++) {
        if (parked_cars[i].plate == plate) {
            return &parked_cars[i];
        }
    }
    return NULL;
}

// remove a parked car from the array
void remove_parked_car(int plate) {
    for (int i = 0; i < parked_cars_count; i++) {
        if (parked_cars[i].plate == plate) {
            // shift remaining cars
            for (int j = i; j < parked_cars_count - 1; j++) {
                parked_cars[j] = parked_cars[j + 1];
            }
            parked_cars_count--;
            break;
        }
    }
}

// add a car to the waiting queue
void add_to_car_queue(int plate, char is_subscribed) {
    if (car_queue_size < 16) {
        car_queue[car_queue_tail].plate = plate;
        car_queue[car_queue_tail].entry_time = total_ticks;
        car_queue[car_queue_tail].is_subscribed = is_subscribed;
        car_queue[car_queue_tail].level = parking_lot_level;
        car_queue[car_queue_tail].spot = 0;
        
        car_queue_tail = (car_queue_tail + 1) % 16;
        car_queue_size++;
    }
}

// remove a car from the queue
void remove_from_car_queue() {
    if (car_queue_size > 0) {
        car_queue_head = (car_queue_head + 1) % 16;
        car_queue_size--;
    }
}

// process the next car in queue
void process_next_car_in_queue() {
    if (car_queue_size == 0) return;
    
    // get the first car in queue
    Car* waiting_car = &car_queue[car_queue_head];
    
    // check if car has a subscription
    int has_subscription = 0;
    int sub_level = -1;
    int sub_spot = -1;
    
    for (int l = 0; l < 4; l++) {
        for (int s = 0; s < 10; s++) {
            if (reserved[l][s] == waiting_car->plate) {
                has_subscription = 1;
                sub_level = l;
                sub_spot = s;
                break;
            }
        }
        if (has_subscription) break;
    }
    
    // try to park the car
    int parked = 0;
    
    if (has_subscription && parking_lot[sub_level][sub_spot] == -1) {
        // park in subscribed spot
        parking_lot[sub_level][sub_spot] = waiting_car->plate;
        
        // add to parked cars array
        parked_cars[parked_cars_count].plate = waiting_car->plate;
        parked_cars[parked_cars_count].entry_time = total_ticks;
        parked_cars[parked_cars_count].is_subscribed = 1;
        parked_cars[parked_cars_count].level = 'A' + sub_level;
        parked_cars[parked_cars_count].spot = sub_spot + 1;
        parked_cars_count++;
        
        empty_spaces--;
        
        //send parking space message
        current_plate = waiting_car->plate;
        parking_lot_level = 'A' + sub_level;
        current_spot = sub_spot + 1;
        handle_message_type(2);
        
        parked = 1;
    } else if (!has_subscription) {
    /* scan ALL levels */
        for (int lvl = 0; lvl < 4 && !parked; lvl++) {
            for (int spot = 0; spot < 10; spot++) {
                if (parking_lot[lvl][spot] == -1 && reserved[lvl][spot] == -1) {

                    parking_lot[lvl][spot] = waiting_car->plate;

                    parked_cars[parked_cars_count].plate  = waiting_car->plate;
                    parked_cars[parked_cars_count].entry_time   = total_ticks;
                    parked_cars[parked_cars_count].is_subscribed= 0;
                    parked_cars[parked_cars_count].level  = 'A' + lvl;
                    parked_cars[parked_cars_count].spot   = spot + 1;
                    parked_cars_count++;

                    empty_spaces--;

                    current_plate   = waiting_car->plate;
                    parking_lot_level = 'A' + lvl;
                    current_spot    = spot + 1;
                    handle_message_type(2);

                    parked = 1;
                    break;
                }
            }
    }
}
    
    // remove from queue if parked
    if (parked) {
        remove_from_car_queue();
    }
}

/*
 * message queue handling
 * take the message and add to the message_queue
 * update tail and queue count
*/

void enqueueMessage(char *msg, int len) {
    if (queue_size < 10) {
        for (int i = 0; i < len; i++) {
            message_queue[message_queue_tail][i] = msg[i];
        }
        message_queue[message_queue_tail][len] = '\0';  // null terminate
        
        // update circular buffer index
        message_queue_tail = (message_queue_tail + 1) % 20;
        queue_size++;
    }
}


/*
 * handle the message
 * codes are: 1-empty message, 2-parking space message, 3-parking fee message, 4-reserved message
*/
void handle_message_type(int message_code){
    
    switch(message_code){
        
        // empty space message
        case 1:
        {
            char empty_msg[8] = "$EMPCC#";
            
            empty_msg[4] = '0' + (empty_spaces / 10); // tens digit as char
            empty_msg[5] = '0' + (empty_spaces % 10); // units digit as char
            
            enqueueMessage(empty_msg, 7);
            
            break;
        }

        // parking space message
        case 2:
        {
            char parking_space_msg[12] = "$SPCXXXYZZ#";
            
            // plate number XXX 3 digits
            parking_space_msg[4] = '0' + (current_plate / 100);           
            parking_space_msg[5] = '0' + ((current_plate / 10) % 10);     
            parking_space_msg[6] = '0' + (current_plate % 10);          
            
            // level Y
            parking_space_msg[7] = parking_lot_level;                     
            
            // spot number ZZ, 2 digits
            parking_space_msg[8] = '0' + (current_spot / 10);             
            parking_space_msg[9] = '0' + (current_spot % 10);             
            
            enqueueMessage(parking_space_msg, 11); 
            
            break;
        }    

        // parking fee message
        case 3:
        {
            char parking_fee_msg[12] = "$FEEXXXMMM#";
            
            // plate number
            parking_fee_msg[4] = '0' + (current_plate / 100);           
            parking_fee_msg[5] = '0' + ((current_plate / 10) % 10);     
            parking_fee_msg[6] = '0' + (current_plate % 10);            
            
            // fee
            parking_fee_msg[7] = '0' + (parking_fee / 100);             
            parking_fee_msg[8] = '0' + ((parking_fee / 10) % 10);       
            parking_fee_msg[9] = '0' + (parking_fee % 10);              
            
            enqueueMessage(parking_fee_msg, 11);

            if (parking_fee > 0) {
                total_money += parking_fee;
            }
            
            break;
        }

        // reserved message
        case 4:
        {
            char reserved_msg[11] = "$RESXXXMM#";
            
            // plate number
            reserved_msg[4] = '0' + (current_plate / 100);           
            reserved_msg[5] = '0' + ((current_plate / 10) % 10);     
            reserved_msg[6] = '0' + (current_plate % 10);            
            
            // duration 
            reserved_msg[7] = '0' + (parking_duration / 10);         
            reserved_msg[8] = '0' + (parking_duration % 10);         
            
            enqueueMessage(reserved_msg, 10);
            
            break;
        }
    }
}


/*
 * message handling function
 * if there is one or more message in the queue, send the message
 * send empty space message periodically when no other message is pending
 * empty space message sends the current available spaces count
 
*/
void sendMessage() {

    if (simulation_state == 2){
        return;
    }

    if (queue_size > 0) {
        // send the next message in the queue
        while (TXSTA1bits.TRMT == 0); //wait for any ongoing transmission
        TXSTA1bits.TXEN = 1; //enable transmission
        
        for (int i = 0; message_queue[message_queue_head][i] != '\0'; i++) {
            while (!PIR1bits.TX1IF); // wait for TXREG to be empty
            TXREG1 = message_queue[message_queue_head][i];
        }
        while (TXSTA1bits.TRMT == 0); // wait for last byte to finish
        TXSTA1bits.TXEN = 0; // disable transmission
        
        // update circular buffer indices
        message_queue_head = (message_queue_head + 1) % 20;
        queue_size--;

    } else {
        // send empty space message when no other message is pending
        handle_message_type(1);
    }
}


/*
 * process the command
 * if GO command, set simulation state to RUNNING
 * if END command, set simulation state to FINISHED
 * if PARK command, add to queue
 * if EXIT command, remove from parking lot
 * if SUB command, subscribe to parking lot
*/
void process_command(volatile char *buf, unsigned char len) {
    if (len == 4 && buf[0] == '$' && buf[1] == 'G' && buf[2] == 'O' && buf[3] == '#') {
        simulation_state = 1; // RUNNING

    } else if (len == 5 && buf[0] == '$' && buf[1] == 'E' && buf[2] == 'N' && buf[3] == 'D' && buf[4] == '#') {
        simulation_state = 2; // FINISHED
        
    } else if (len == 8 && buf[0] == '$' && buf[1] == 'P' && buf[2] == 'R' && buf[3] == 'K' && buf[7] == '#') {
        // park command: $PRKXXX#
        int plate = (buf[4] - '0') * 100 + (buf[5] - '0') * 10 + (buf[6] - '0');
        for (int i = 0; i < car_queue_size; i++) {
            if (car_queue[i].plate == plate) {
                return;
            }
        }
        // check if car has a subscription
        int is_subscribed = 0;
        int sub_level = -1;
        int sub_spot = -1;
        
        for (int l = 0; l < 4; l++) {
            for (int s = 0; s < 10; s++) {
                if (reserved[l][s] == plate) {
                    is_subscribed = 1;
                    sub_level = l;
                    sub_spot = s;
                    break;
                }
            }
            if (is_subscribed) break;
        }
        
        int parked = 0;
        
        
        if (is_subscribed && parking_lot[sub_level][sub_spot] == -1) {
            // park in subscribed spot
            parking_lot[sub_level][sub_spot] = plate;
            
            // add to parked cars array
            parked_cars[parked_cars_count].plate = plate;
            parked_cars[parked_cars_count].entry_time = total_ticks;
            parked_cars[parked_cars_count].is_subscribed = 1;
            parked_cars[parked_cars_count].level = 'A' + sub_level;
            parked_cars[parked_cars_count].spot = sub_spot + 1;
            parked_cars_count++;
            
            empty_spaces--;
            
            // send parking space message
            current_plate = plate;
            parking_lot_level = 'A' + sub_level;
            current_spot = sub_spot + 1;
            handle_message_type(2);
            
            parked = 1;
        } else if (!is_subscribed) {
            // find any available spot
            for (int lvl = 0; lvl < 4 && !parked; lvl++) {
                for (int spot = 0; spot < 10 && !parked; spot++) {
                    if (parking_lot[lvl][spot] == -1 && reserved[lvl][spot] == -1) {
                        parking_lot[lvl][spot] = plate;

                        // add to parked cars array
                        parked_cars[parked_cars_count].plate = plate;
                        parked_cars[parked_cars_count].entry_time = total_ticks;
                        parked_cars[parked_cars_count].is_subscribed = 0;
                        parked_cars[parked_cars_count].level = 'A' + lvl;
                        parked_cars[parked_cars_count].spot = spot + 1;
                        parked_cars_count++;

                        empty_spaces--;

                        // send parking space message
                        parking_lot_level = 'A' + lvl;
                        current_plate = plate; 
                        current_spot = spot + 1;
                        handle_message_type(2);

                        parked = 1;
                        break;
                    }
                }
            }
        }
        
        // if not parked, add to queue
        if (!parked) {
            add_to_car_queue(plate, is_subscribed);
        }
    } else if (len == 8 && buf[0] == '$' && buf[1] == 'E' && buf[2] == 'X' && buf[3] == 'T' && buf[7] == '#') {
        // exit command: $EXTXXX#
        int plate = (buf[4] - '0') * 100 + (buf[5] - '0') * 10 + (buf[6] - '0');
        
        // find the car in parking lot
        int found = 0;
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 10; j++) {
                if (parking_lot[i][j] == plate) {
                    // found the car
                    found = 1;
                    
                    // calculate fee
                    Car* parked_car = find_parked_car(plate);
                    if (parked_car != NULL) {
                        if (!parked_car->is_subscribed) {
                            unsigned long duration_ms = (total_ticks - parked_car->entry_time) * 100;
                            parking_fee = (duration_ms / 250) + 1;
                            if (parking_fee > 999) parking_fee = 999;
                        } else {
                            parking_fee = 0;
                        }
                        
                        // remove from parked cars array
                        remove_parked_car(plate);
                    } else {
                        parking_fee = 0; 
                    }
                    
                    // remove from parking lot
                    parking_lot[i][j] = -1;
                    empty_spaces++;
                    
                    // send fee message
                    current_plate = plate;
                    handle_message_type(3);
                    
                    // try to park next car in queue
                    process_next_car_in_queue();
                    
                    return;
                }
            }
        }
    } else if (len == 11 && buf[0] == '$' && buf[1] == 'S' && buf[2] == 'U' && buf[3] == 'B' && buf[10] == '#') {
        // subscription command: $SUBXXXYZZ#
        int plate = (buf[4] - '0') * 100 + (buf[5] - '0') * 10 + (buf[6] - '0');
        char level = buf[7];
        int spot = (buf[8] - '0') * 10 + (buf[9] - '0');
        int lvl_idx = level_to_index(level);

        // check if spot is available and not reserved
        if (parking_lot[lvl_idx][spot-1] == -1 && reserved[lvl_idx][spot-1] == -1) {
            reserved[lvl_idx][spot-1] = plate; // mark as reserved for this plate
            // send reserved message with fee 50
            current_plate = plate;
            total_money += 50;
            parking_duration = 50;
            handle_message_type(4);
        } else {
            // spot not available, send reserved message with fee 0
            current_plate = plate;
            parking_duration = 0;
            handle_message_type(4);
        }
    }
}

void transmitCharAndHello(char chr)
{
    hello_chr = chr;
    TXSTA1bits.TXEN = 1; //enable transmission.
}

void transmitData()
{
    if(hello_ind <= 4)
    {
        TXREG1 = hello[hello_ind++];
    }
    else if(hello_ind == 5)
    {
        TXREG1 = hello_chr;
        hello_ind++;
    }
    else
    {
        hello_ind = 0;
        // wait until the TSR1 register is empty
        while (TXSTA1bits.TRMT == 0){}
        TXSTA1bits.TXEN = 0;// disable transmission
        
    }
}


void __interrupt (high_priority) highPriorityISR (void) {
		
    // USART receive interrupt flag is 1
    // a character is received
    // read the RCREGx register to clear the interrupt flag
    // and store the received character
    // the RCREGx register is cleared by reading it
	
    // receiving a character
    if (PIR1bits.RC1IF == 1) {
        if(RCSTA1bits.OERR == 1 || RCSTA1bits.FERR == 1) {
            RCSTA1bits.CREN = 0;
            RCSTA1bits.FERR = 0;
            RCSTA1bits.OERR = 0;
            RCSTA1bits.CREN = 1;
        }
        rcvd_chr = RCREG1; // read the received character
        PIR1bits.RC1IF = 0; // clear the interrupt flag
        
        // buffer command if simulation is not finished
        if (simulation_state != 2){
            
            if( rcvd_chr == '$') {
                command_index = 0; // reset command index
                command_text[command_index++] = rcvd_chr; // store the start character
            } else if (command_index > 0 && command_index < 16) {
                command_text[command_index++] = rcvd_chr; // store the character
                if (rcvd_chr == '#') {
                    // command complete, process it
                    process_command(command_text, command_index);
                    command_index = 0;
                }
            }
        }
    }


    //  the TXREGx register is empty
    if (PIR1bits.TX1IF == 1 ) {
        //PIR1bits.TX1IF = 0; // it cannot be cleared in software.
		transmitData();
	}
    
    /*
     * if timer interrupt flag is 1
     * 100 ms has passed
     * clear interrupt flag and set TMR0H and TMR0L to initial value for another correct 100 ms
     * send message via USART every 100 ms
     * increment time counter to check 500 ms passed or not, if yes, start adc conversion and reset counter
    */
    if (INTCONbits.TMR0IF == 1) {
        INTCONbits.TMR0IF = 0;         // clear interrupt flag
        
        TMR0H = 0b00001011;            // set to 3035
        TMR0L = 0b11011011;
        
        timer_counter++;               // update timer counter
        total_ticks++;
        
        // send message every 100 ms via USART
        sendMessage();
        
        // if 500 ms passed, check ADC value
        if(timer_counter == 5){
            timer_counter = 0;         // reset timer counter
            ADCON0bits.GODONE = 1;     // start ADC conversion
        }
    }
    
    
    /* 
     * ADC conversion
     * get 10 bit ADC conversion result
     * find the current level comparing adc_result
    */ 
    if (PIR1bits.ADIF == 1) {
        PIR1bits.ADIF = 0;                                  // clear ADC interrupt flag
        unsigned int adc_result = (ADRESH << 8) + ADRESL;   // get the result 10 bit ADC value

        // the ADC value to level mapping
        if ( 0 <= adc_result && adc_result < 256) {
            show_lot_level = 'A';
        } else if ( 256 <= adc_result && adc_result < 512) {
            show_lot_level = 'B';
        } else if ( 512 <= adc_result && adc_result < 768) {
            show_lot_level = 'C';
        } else if ( 768 <= adc_result && adc_result <= 1023){
            show_lot_level = 'D';
        }
    }

    if (INTCONbits.RBIF == 1)
    {
        INTCONbits.RBIF = 0;

        static char prev_rb4 = 1;
        char curr_rb4 = PORTBbits.RB4;

        if (prev_rb4 == 1 && curr_rb4 == 0) {
            display_mode ^= 1; // toggle between 0 and 1
        }
          

        prev_rb4 = curr_rb4;
    }
    /* Timer2: 7-segment multiplex  */
    if (PIR1bits.TMR2IF)
    {
        PIR1bits.TMR2IF = 0;        // clear flag

        LATH = 0x00;                // blank all digits first
        LATJ = seg_buffer[seg_digit];

        LATH = (1 << seg_digit);    // enable current digit (D0-D3)
        seg_digit = (seg_digit + 1) & 0x03;   // next digit (0-3)
    }

}

void init_int() {
    
    /* configure I/O ports */
    TRISCbits.RC7 = 1; // TX1 and RX1 pin configuration
    TRISCbits.RC6 = 0;
    
    /*
     * changed TXSTA1 from 0x04 to 0x24 and SPRG1 from 255 to 86 for baud to be 115200
    */
    
	/* configure USART transmitter/receiver */
	TXSTA1 = 0x24;      // (= 00100100) 8-bit transmit, transmitter NOT enabled,
                        // asynchronous, high speed mode
	RCSTA1 = 0x90;      // (= 10010000) 8-bit receiver, receiver enabled,
                        // continuous receive, serial port enabled
    BAUDCON1bits.BRG16 = 0;
    SPBRG1 = 21 ;		// for 40 MHz, to have 115200 baud rate
    
    /* configure the interrupts */
    INTCON = 0;			// clear interrupt register completely
	PIE1bits.TX1IE = 1;	// enable USART transmit interrupt
	PIE1bits.RC1IE = 1;	// enable USART receive interrupt
	PIR1 = 0;			// clear all peripheral flags
	
	INTCONbits.PEIE = 1;// enable peripheral interrupts
	INTCONbits.GIE = 1;	// globally enable interrupts
    
    
    /* 
     * 100 ms timer interrupt
     * 10 MHz frequency. 10^-7 sn = 1 tick
     * we need 100 ms = 10^-1 sn
     * 10^6 ticks
     * with prescaler = 16, 62500 ticks
     * 65535 - 62500 = 3035 is start
     * 3035 = 0b00001011 11011011
    */
    
    T0CON = 0b10000011;         //timer on, prescaler assigned to 1:16
    
    TMR0H = 0b00001011;
    TMR0L = 0b11011011;
    
    INTCONbits.TMR0IE = 1;      //timer interrupt enable
    INTCONbits.TMR0IF = 0;      //timer flag zero

    TRISBbits.TRISB4 = 1;       // RB4 input
    INTCONbits.RBIE = 1;        // RB port change interrupt enable
    INTCONbits.RBIF = 0;        // RB port flag clear
	
    TRISBbits.TRISB4 = 1;        
    INTCON2bits.RBPU = 0;        
    INTCONbits.RBIF = 0;         // clear interrupt-on-change flag
    INTCONbits.RBIE = 1;         // enable PORTB interrupt-on-change

}

void init_adc(){
  // Set ADC Inputs
  TRISH = 0x10; // AN12 input RH4
  // Configure ADC
  ADCON0 = 0x31; // Channel 12; Turn on AD Converter
  ADCON1 = 0x00; // All analog pins
  ADCON2 = 0xAA; // Right Align | 12 Tad | Fosc/32
  ADRESH = 0x00;
  ADRESL = 0x00;

  PIE1bits.ADIE = 1;  // enable ADC interrupt
  PIR1bits.ADIF = 0;  // ADC interrupt flag
}

const unsigned char SEGMENT_CODES[10] = {
    0b00111111, // 0
    0b00000110, // 1
    0b01011011, // 2
    0b01001111, // 3
    0b01100110, // 4
    0b01101101, // 5
    0b01111101, // 6
    0b00000111, // 7
    0b01111111, // 8
    0b01101111  // 9
};

// find empty spaces for specific level
int get_empty_spaces_for_level(char level) {
    int level_idx = level_to_index(level);
    int count = 0;
    
    for (int spot = 0; spot < 10; spot++) {
        if (parking_lot[level_idx][spot] == -1) {
            count++;
        }
    }
    
    return count;
}
void refresh_display_full(int value)
{
    if (value > 9999) value = 9999;

    seg_buffer[0] = SEGMENT_CODES[(value / 1000) % 10];
    seg_buffer[1] = SEGMENT_CODES[(value / 100)  % 10];
    seg_buffer[2] = SEGMENT_CODES[(value / 10)   % 10];
    seg_buffer[3] = SEGMENT_CODES[value % 10];
}

void refresh_display_2digits(int value)
{
    if (value > 99) value = 99;

    seg_buffer[0] = 0;                      // blank D0
    seg_buffer[1] = 0;                      // blank D1
    seg_buffer[2] = SEGMENT_CODES[(value / 10) % 10];
    seg_buffer[3] = SEGMENT_CODES[value % 10];
}

void display_7segment() {
    // if simulation not started, display should be blank
    if (simulation_state == 0) {
        LATH = 0x00;  // All digits off
        LATJ = 0x00;  // All segments off
    }
    
    if (display_mode == 0) {
        // mode 0: display total money (all 4 digits)
        refresh_display_full((int)total_money);
    } else {
        // mode 1: display empty spaces for current level (rightmost 2 digits only)
        int empty_count = get_empty_spaces_for_level(show_lot_level);
        refresh_display_2digits(empty_count);
    }
}


void init_7segment() {
    TRISJ = 0x00; 
    TRISHbits.TRISH0 = 0;
    TRISHbits.TRISH1 = 0;
    TRISHbits.TRISH2 = 0;
    TRISHbits.TRISH3 = 0;
    TRISHbits.TRISH5 = 1;  
    TRISHbits.TRISH6 = 1;  
    TRISHbits.TRISH7 = 1;  

    LATJ = 0x00;
    LATH = 0x00;
}

void init_display_timer(void)
{
    
    T2CON = 0b00000111;
    PR2   = 124;
    TMR2  = 0;

    PIR1bits.TMR2IF = 0;  // clear flag
    PIE1bits.TMR2IE = 1;  // enable Timer2 interrupt
    T2CONbits.TMR2ON = 1; // start Timer2
}

void main(void) {
    init_adc();
    init_int();
  
    init_parking_lot();
    init_reserved();
    parked_cars_count = 0; //  parked cars array
    init_7segment();  //  the 7-segment display
    init_display_timer();
    
    while(1) {
        //  7-segment based on current mode
        display_7segment();
    }
    
    return;
}