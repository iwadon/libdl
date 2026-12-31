* bss reserved between initialized data must not disturb text or data
	.xdef	_first,_second,_buffer,_code
	.text
_code:
	move.l	_second,d0
	.data
_first:	.dc.l	$11111111
	.bss
_buffer: .ds.b	64
	.data
_second: .dc.l	$22222222
	.text
	add.l	_first,d0
	rts
	.end
