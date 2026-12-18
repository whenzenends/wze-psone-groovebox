# WZE loader: copy the program into place and jump to it.
# Position independent: the loader copies these instructions to 0x801F0000 first,
# because the program is copied over the loader itself.
#   a0 = destination, a1 = source, a2 = byte count (multiple of 4), a3 = entry point
.set noreorder
.set noat
.section .text.wze_stub, "ax", @progbits
.global wze_stub
.global wze_stub_end
wze_stub:
1:	lw    $t0, 0($a1)
	addiu $a1, $a1, 4
	sw    $t0, 0($a0)
	addiu $a2, $a2, -4
	bgtz  $a2, 1b
	addiu $a0, $a0, 4
	lui   $sp, 0x801f
	ori   $sp, $sp, 0xfff0
	jr    $a3
	nop
wze_stub_end:
