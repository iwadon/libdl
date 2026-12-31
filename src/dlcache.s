* dlcache.s - make freshly written code visible to the instruction cache
*
* void dl__flush_cache(void)
*
* A ROM without _SYS_STAT stops the program with an error when it is called,
* even to ask for the MPU type. So the MPU type is read from the IOCS work
* area at $cbc first, and _SYS_STAT is called only for 68020 or later.

	.xdef	_dl__flush_cache

	.text

_dl__flush_cache:
	move.l	d2,-(sp)
	move.l	#$cbc,a1
	move.l	#$82,d0		* _B_BPEEK
	trap	#15
	cmp.b	#2,d0
	bcs	done
	moveq	#3,d1		* push and invalidate
	move.l	#$ac,d0		* _SYS_STAT
	trap	#15
done:
	move.l	(sp)+,d2
	rts

	.end
