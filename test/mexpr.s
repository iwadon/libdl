* expressions that only the linker can evaluate
	.xref	k5,k3,km7,k300
	.xdef	exprs,exprb,exprw,there,byteop
	.text
byteop:
	moveq	#0,d0
	move.b	#k5,d0
	rts
	.data
	.even
exprs:
	.dc.l	k5+k3
	.dc.l	k5-k3
	.dc.l	k5*km7
	.dc.l	km7/k3
	.dc.l	km7.mod.k3
	.dc.l	-(k5)
	.dc.l	.not.(k5)
	.dc.l	k5.and.k3
	.dc.l	k5.or.k3
	.dc.l	k5.xor.k3
	.dc.l	k5.shl.k3
	.dc.l	k300.shr.k3
	.dc.l	km7.asr.k3
	.dc.l	k5.eq.k3
	.dc.l	k5.ne.k3
	.dc.l	km7.lt.k3
	.dc.l	km7.slt.k3
	.dc.l	k5.sge.km7
	.dc.l	.high.(k300)
	.dc.l	.low.(k300)
	.dc.l	k300+7
	.dc.l	there+k5
exprw:	.dc.w	k300,km7
exprb:	.dc.b	k5,km7
	.even
there:	.dc.l	0
	.end
