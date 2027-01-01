	.assume	adl=1

	.equ	flags, 0xD00080
	.equ	stack, 0xD1A87E
	.equ	user_memory, 0xD1A881
	.equ	program_size, 0xD0118C
	.equ	mov9_to_op1, 0x020320
	.equ	find_symbol, 0x02050C
	.equ	insert_memory, 0x020514
	.equ	run_indicator_off, 0x020848

	di
	ld	iy, flags
	ld	sp, stack
	ei
	call	run_indicator_off
	ld	hl, name
	call	mov9_to_op1
	call	find_symbol
	jr	c, done
	ex	de, hl
	ld	de, 9
	add	hl, de
	ld	e, (hl)
	inc	hl
	add	hl, de
	ld	de, 0
	ld	e, (hl)
	inc	hl
	ld	d, (hl)
	inc	hl
	inc	hl
	inc	hl
	push	hl
	dec	de
	dec	de
	push	de
	ex	de, hl
	ld	(program_size), hl
	ld	de, user_memory
	call	insert_memory
	pop	bc
	pop	hl
	ld	de, user_memory
	ldir
	call	user_memory
	ld	a, 1
	ld	(finished), a
done:
	jr	done
finished:
	.db	0
name:
