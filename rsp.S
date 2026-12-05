.section .rodata

.balign 16
.global rsp_test_code_start
rsp_test_code_start:

.incbin "build/rsp_test_code.bin"
.balign 16

.global rsp_test_code_end
rsp_test_code_end:

.global rsp_test_data_start
rsp_test_data_start:

.incbin "build/rsp_test_data.bin"
.balign 16

.global rsp_test_data_end
rsp_test_data_end:
