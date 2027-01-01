	.assume	adl=1

	.equ	flags, 0xD00080
	.equ	mov9_to_op1, 0x020320
	.equ	find_symbol, 0x02050C
	.equ	delete_var_arc, 0x021434

; void delete_firmware(void)
; os_DelAppVar leaves archived variables alone. This deletes both kinds.
	.section	.text
	.global	_delete_firmware
_delete_firmware:
	push	ix
	push	iy
	ld	iy, flags
	ld	hl, name
	call	mov9_to_op1
	call	find_symbol
	call	nc, delete_var_arc
	pop	iy
	pop	ix
	ret

	.section	.rodata
name:
	.db	0x15, "ARMFW", 0, 0, 0
