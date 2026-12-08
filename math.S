.set noreorder

.section .text, "ax", @progbits

.global floorf
.type floorf, @function

floorf:
	floor.w.s $f12, $f12
	jr $ra
	cvt.s.w $f0, $f12

.global ceilf
.type ceilf, @function

ceilf:
	ceil.w.s $f12, $f12
	jr $ra
	cvt.s.w $f0, $f12

.global absf
.type absf, @function

absf:
	jr $ra
	abs.s $f0, $f12

.global roundf
.type roundf, @function
roundf:
	round.w.s $f12, $f12
	jr $ra
	cvt.s.w $f0, $f12

.global sqrtf
.type sqrtf, @function
sqrtf:
	j $ra
	sqrt.s  $f0, $f12
