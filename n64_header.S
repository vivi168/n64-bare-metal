.section .n64_header, "a", @progbits
.global n64_header

n64_header:
	.word 0x80371240             /* PI BSB domain 1 timing */
	.word 0x0000000F             /* clock rate */
	.word _start                 /* IPL3 entry point */
	.word 0x00000000             /* release */
	.word 0x00000000             /* CRC1; patched by romfix.py */
	.word 0x00000000             /* CRC2; patched by romfix.py */
	.space 8
	.ascii "issourire           " /* 20-byte internal name */
	.word 0x00000000              /* cartridge metadata */
	.word 0x00000000
	.word 0x00000000

.section .n64_boot, "a", @progbits
.incbin "BOOTCODE.BIN"

.section .rodata
.balign 16

.global rsp_test_code_start
.global rsp_test_code_end
.global rsp_test_data_start
.global rsp_test_data_end

rsp_test_code_start:
.incbin "build/rsp_test.bin"
.balign 16
rsp_test_code_end:
rsp_test_data_start:
.incbin "build/rsp_test_data.bin"
.balign 16
rsp_test_data_end:
