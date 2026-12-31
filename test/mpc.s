* PC relative references to another section and another object
	.xdef	start
	.xref	helper
	.text
start:
	lea	number(pc),a0
	move.l	(a0),d0
	bsr	helper
	rts
	.data
	.dc.l	0
number:	.dc.l	40
	.end
