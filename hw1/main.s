PROCESSOR 18F8722

#include <xc.inc>

; CONFIGURATION (DO NOT EDIT)
; CONFIG1H
CONFIG OSC = HSPLL      ; Oscillator Selection bits (HS oscillator, PLL enabled (Clock Frequency = 4 x FOSC1))
CONFIG FCMEN = OFF      ; Fail-Safe Clock Monitor Enable bit (Fail-Safe Clock Monitor disabled)
CONFIG IESO = OFF       ; Internal/External Oscillator Switchover bit (Oscillator Switchover mode disabled)
; CONFIG2L
CONFIG PWRT = OFF       ; Power-up Timer Enable bit (PWRT disabled)
CONFIG BOREN = OFF      ; Brown-out Reset Enable bits (Brown-out Reset disabled in hardware and software)
; CONFIG2H
CONFIG WDT = OFF        ; Watchdog Timer Enable bit (WDT disabled (control is placed on the SWDTEN bit))
; CONFIG3H
CONFIG LPT1OSC = OFF    ; Low-Power Timer1 Oscillator Enable bit (Timer1 configured for higher power operation)
CONFIG MCLRE = ON       ; MCLR Pin Enable bit (MCLR pin enabled; RE3 input pin disabled)
; CONFIG4L
CONFIG LVP = OFF        ; Single-Supply ICSP Enable bit (Single-Supply ICSP disabled)
CONFIG XINST = OFF      ; Extended Instruction Set Enable bit (Instruction set extension and Indexed Addressing mode disabled (Legacy mode))
CONFIG DEBUG = OFF      ; Disable In-Circuit Debugger


GLOBAL var1
GLOBAL var2
GLOBAL var3
    
GLOBAL my_var1
GLOBAL my_var2
GLOBAL my_var3
GLOBAL my_var4
GLOBAL my_var5
GLOBAL my_var6
    
GLOBAL my_var_counter
GLOBAL my_is_paused
GLOBAL my_is_beginning
GLOBAL my_is_incremented
    
GLOBAL my_was_RE0_pressed
GLOBAL my_was_RE1_pressed
GLOBAL my_was_RE2_pressed
GLOBAL my_was_RE3_pressed
GLOBAL my_was_RE4_pressed
GLOBAL my_was_RE5_pressed
GLOBAL my_was_RE7_pressed
    
GLOBAL result

; Define space for the variables in RAM
PSECT udata_acs
var1:
    DS 1 ; Allocate 1 byte for var1
var2:
    DS 1
var3:
    DS 1
    
my_var1:    ;student_no_index1
    DS 1 
my_var2:
    DS 1
my_var3:
    DS 1 
my_var4:
    DS 1
my_var5:
    DS 1 
my_var6:
    DS 1

my_was_RE0_pressed:
    DS 1
my_was_RE1_pressed:
    DS 1
my_was_RE2_pressed:
    DS 1
my_was_RE3_pressed:
    DS 1
my_was_RE4_pressed:
    DS 1
my_was_RE5_pressed:
    DS 1
my_was_RE7_pressed:
    DS 1
    
my_var_counter:	    ;counter variable for PORTC
    DS 1
my_is_paused:
    DS 1
my_is_beginning:
    DS 1
my_is_incremented:
    DS 1
    
temp_result:
    DS 1   
result: 
    DS 1


PSECT resetVec,class=CODE,reloc=2
resetVec:
    goto       main

PSECT CODE
main:
    movlw 80
    movwf var1
    
    movlw 19
    movwf var2
    
    movlw 6
    movwf var3
    
    clrf result ; result = 0
    
    movlw 2
    movwf my_var1
    movlw 3
    movwf my_var2
    movlw 1
    movwf my_var3
    movlw 0
    movwf my_var4
    movlw 2
    movwf my_var5
    movlw 1
    movwf my_var6
    
    movlw 0
    movwf my_was_RE0_pressed
    movwf my_was_RE1_pressed
    movwf my_was_RE2_pressed
    movwf my_was_RE3_pressed
    movwf my_was_RE4_pressed
    movwf my_was_RE5_pressed
    movwf my_was_RE7_pressed
    
    movwf my_is_paused
    movwf my_is_incremented
    movwf my_var_counter 
	
    movlw 1
    movwf my_is_beginning
 
    
    
    clrf   TRISB       ; all pins output
    clrf   TRISC       
    clrf   TRISD       
    setf   TRISE       ; all pins input (use PORTE)
    
    setf PORTC	;light up all pins C
    setf PORTD	;light up all pins D
    clrf PORTE	;all inputs zero in E
    
    call my_busy_wait
    
my_start_program:
    call my_check_inputs
    call my_output_PORTC
    call my_blink_RD0
    
    call my_busy_wait_500

    goto my_start_program
    
;no input check, no responsive
my_busy_wait:
    my_outer_loop:
	my_inner_loop:
	    incf var1
	    bnc my_inner_loop
	decfsz var2
	bra my_outer_loop
    decfsz var3
    bra my_busy_wait
    return

    
my_busy_wait_500:
    call my_check_inputs ;check for inputs
    movlw 31	;204
    movwf var1
    
    movlw 32	;138
    movwf var2
    
    movlw 1	;3
    movwf var3
    
    my_outer2_loop_500:
	my_outer_loop_500:
	    my_inner_loop_500:
		call my_check_inputs ;check for inputs
		incf var1
		bnc my_inner_loop_500
	    call my_check_inputs ;check for inputs
	    decfsz var2
	    bra my_outer_loop_500
	call my_check_inputs ;check for inputs
	decfsz var3
	bra my_outer2_loop_500
	return
    
	
my_check_inputs:
    ;if RE0 released (was 0 and now 1)

    my_check_RE0:
	movf my_was_RE0_pressed, W
	xorlw 1
	bz my_RE0_pressed
	
	btfsc PORTE, 0	;test bit 0 of PORTE. skip next instruction if RE0 is 0 (not pressed)
	goto my_RE0_pressed 
	goto my_check_RE1

    my_RE0_pressed:
    
	movlw 1
	movwf my_was_RE0_pressed
	
	btfss PORTE, 0	;test bit 0 of PORTE. skip next instruction if RE0 is 1 (pressed)
	goto my_RE0_released
	goto my_check_RE1
	
    my_RE0_released:
    
    	movlw 0
	movwf my_was_RE0_pressed
	
	movlw 1			    ;if increment happens, update PORTC even if paused
	movwf my_is_incremented
	
	;if my_var1 == 9
	movf my_var1, W
	xorlw 9
	bnz my_increment_1	; not equal to 9
	
	movlw 0
	movwf my_var1
	return
	
	my_increment_1:
	    incf my_var1
	    return
	
	    
    my_check_RE1:
    
    	movf my_was_RE1_pressed, W
	xorlw 1
	bz my_RE1_pressed
	
	btfsc PORTE, 1	;test bit 1 of PORTE. skip next instruction if RE1 is 0 (not pressed)
	goto my_RE1_pressed 
	goto my_check_RE2

    my_RE1_pressed:
    
	movlw 1
	movwf my_was_RE1_pressed
	
	btfss PORTE, 1	;test bit 1 of PORTE. skip next instruction if RE1 is 1 (pressed)
	goto my_RE1_released
	goto my_check_RE2
	
    my_RE1_released:
    
        movlw 0
	movwf my_was_RE1_pressed
	
	movlw 1			    ;if increment happens, update PORTC even if paused
	movwf my_is_incremented
	
	;if my_var2 == 9
	movf my_var2, W
	xorlw 9
	bnz my_increment_2	; not equal to 9
	
	movlw 0
	movwf my_var2
	return
	
	my_increment_2:
	    incf my_var2
	    return

	    
    my_check_RE2:
    
    	movf my_was_RE2_pressed, W
	xorlw 1
	bz my_RE2_pressed
	
	btfsc PORTE, 2	;test bit 2 of PORTE. skip next instruction if RE2 is 0 (not pressed)
	goto my_RE2_pressed 
	goto my_check_RE3

    my_RE2_pressed:
    
    	movlw 1
	movwf my_was_RE2_pressed
	
	btfss PORTE, 2	;test bit 2 of PORTE. skip next instruction if RE2 is 1 (pressed)
	goto my_RE2_released
	goto my_check_RE3
	
    my_RE2_released:
    
        movlw 0
	movwf my_was_RE2_pressed
	
	movlw 1			    ;if increment happens, update PORTC even if paused
	movwf my_is_incremented
	
	;if my_var3 == 9
	movf my_var3, W
	xorlw 9
	bnz my_increment_3	; not equal to 9
	
	movlw 0
	movwf my_var3
	return
	
	my_increment_3:
	    incf my_var3
	    return
	    
	    
    my_check_RE3:
    
        movf my_was_RE3_pressed, W
	xorlw 1
	bz my_RE3_pressed
	
	btfsc PORTE, 3	;test bit 3 of PORTE. skip next instruction if RE3 is 0 (not pressed)
	goto my_RE3_pressed 
	goto my_check_RE4

    my_RE3_pressed:
    
    	movlw 1
	movwf my_was_RE3_pressed
	
	btfss PORTE, 3	;test bit 3 of PORTE. skip next instruction if RE3 is 1 (pressed)
	goto my_RE3_released
	goto my_check_RE4
	
    my_RE3_released:
    
	movlw 0
	movwf my_was_RE3_pressed
	
	movlw 1			    ;if increment happens, update PORTC even if paused
	movwf my_is_incremented
	
	;if my_var4 == 9
	movf my_var4, W
	xorlw 9
	bnz my_increment_4	; not equal to 9
	
	movlw 0
	movwf my_var4
	return
	
	my_increment_4:
	    incf my_var4
	    return

	    
    my_check_RE4:
    
        movf my_was_RE4_pressed, W
	xorlw 1
	bz my_RE4_pressed
	
	btfsc PORTE, 4	;test bit 4 of PORTE. skip next instruction if RE4 is 0 (not pressed)
	goto my_RE4_pressed 
	goto my_check_RE5

    my_RE4_pressed:
    
    	movlw 1
	movwf my_was_RE4_pressed
	
	btfss PORTE, 4	;test bit 4 of PORTE. skip next instruction if RE4 is 1 (pressed)
	goto my_RE4_released
	goto my_check_RE5
	
    my_RE4_released:
    
	movlw 0
	movwf my_was_RE4_pressed
	
	movlw 1			    ;if increment happens, update PORTC even if paused
	movwf my_is_incremented
	
    
	;if my_var5 == 9
	movf my_var5, W
	xorlw 9
	bnz my_increment_5	; not equal to 9
	
	movlw 0
	movwf my_var5
	return
	
	my_increment_5:
	    incf my_var5
	    return
	   
	    
    my_check_RE5:
    
        movf my_was_RE5_pressed, W
	xorlw 1
	bz my_RE5_pressed
	
	btfsc PORTE, 5	;test bit 5 of PORTE. skip next instruction if RE5 is 0 (not pressed)
	goto my_RE5_pressed 
	goto my_check_RE7

    my_RE5_pressed:
    
    	movlw 1
	movwf my_was_RE5_pressed
	
	btfss PORTE, 5	;test bit 5 of PORTE. skip next instruction if RE5 is 1 (pressed)
	goto my_RE5_released
	goto my_check_RE7
	
    my_RE5_released:
    
	movlw 0
	movwf my_was_RE5_pressed
	
	movlw 1			    ;if increment happens, update PORTC even if paused
	movwf my_is_incremented
	
	;if my_var6 == 9
	movf my_var6, W
	xorlw 9
	bnz my_increment_6	; not equal to 9
	
	movlw 0
	movwf my_var6
	return
	
	my_increment_6:
	    incf my_var6
	    return
	    
    my_check_RE7:
    
        movf my_was_RE7_pressed, W
	xorlw 1
	bz my_RE7_pressed
	
	btfsc PORTE, 7	;test bit 7 of PORTE. skip next instruction if RE7 is 0 (not pressed)
	goto my_RE7_pressed 
	return

    my_RE7_pressed:
    
    	movlw 1
	movwf my_was_RE7_pressed
	
	btfss PORTE, 7	;test bit 7 of PORTE. skip next instruction if RE7 is 1 (pressed)
	goto my_RE7_released
	return
	
    ; pause PORTC display. Dont change what it displays
    my_RE7_released:
    
	movlw 0
	movwf my_was_RE7_pressed
	
	movlw 1
	xorwf my_is_paused, F	    ;my_is_paused update
	return
	
    
    
;student no is 231021
my_output_PORTC:
    
    movf my_is_paused, W
    xorlw 1
    bz my_check_increment   ;if paused, check increment
    
    call my_incf_counter ; if not paused, increment counter
    goto check_counter_1
    
    my_check_increment:
	movf my_is_incremented, W	;if incremented, update
	xorlw 1
	bz check_counter_1
	return	;if paused but not incremented, do nothing
    
    
    check_counter_1:
	movf my_var_counter, W	;if my_var_counter == 1
	xorlw 1
	bnz check_counter_2

	movff my_var1, PORTC	;update number
	
	movlw 0
	movwf my_is_incremented
	return
    
    ;else if my_var_counter == 2
    check_counter_2:
	movf my_var_counter, W
	xorlw 2
	bnz check_counter_3
	
	movff my_var2, PORTC
	
	movlw 0
	movwf my_is_incremented
	return
    
    ;else if my_var_counter == 3
    check_counter_3:
	movf my_var_counter, W
	xorlw 3
	bnz check_counter_4
	
	movff my_var3, PORTC
	
	
	movlw 0
	movwf my_is_incremented
	return

    ;else if my_var_counter == 4
    check_counter_4:
	movf my_var_counter, W
	xorlw 4
	bnz check_counter_5
	
	movff my_var4, PORTC
	
	movlw 0
	movwf my_is_incremented
	return
	
    ;else if my_var_counter == 5 
    check_counter_5:
	movf my_var_counter, W
	xorlw 5
	bnz check_counter_6
	
	movff my_var5, PORTC
	
	movlw 0
	movwf my_is_incremented
	return
    
    ;my_var_counter == 6 
    check_counter_6:
	movff my_var6, PORTC
	call my_incf_counter
	return
    
	
	
my_incf_counter:
    movf my_var_counter, W
    xorlw 6
    bz my_set_one   ;if counter is 6, set counter to 0
    incf my_var_counter
    return
    
    my_set_one:
	movlw 0
	movwf my_var_counter
	return
	
	
my_blink_RD0:
    movf my_is_beginning, W
    xorlw 1
    bnz my_blink
    
    clrf PORTD
    clrf my_is_beginning
    return
    
    my_blink:
	movlw 1
	xorwf PORTD, F	;PORTD = PORTD XOR 00000001B 
	return
    
    
end resetVec