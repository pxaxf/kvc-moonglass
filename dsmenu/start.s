	.syntax unified
	.arm
	.text
	.global start
start:	str lr, [sp, #-4]!
	adr r1, start
	ldr r0, distance
	sub r0, r1, r0                 @ the table
	ldr r2, program
	add r2, r2, r1
	mov lr, pc
	bx r2
	ldr lr, [sp], #4
	bx lr
distance: .word 0x53ED1234             @ set by the app: from the table to here
program: .word menu7 - start
