CC      := mips64-elf-gcc
LD      := mips64-elf-ld
OBJCOPY := mips64-elf-objcopy
ARMIPS  := armips

CFLAGS  := -march=vr4300 -mtune=vr4300 -mabi=o64 -EB
CFLAGS  += -ffreestanding -fno-builtin -fno-pic -mno-abicalls -G0
CFLAGS  += -g -Wall -Wextra
LDFLAGS := -T n64.ld

BUILD  := build
ROM    := $(BUILD)/homebrew.z64

C_SRCS := interrupt.c camera.c linalg.c math.c rdp.c swapchain.c test.c
S_SRCS := boot.S interrupt.S math.S n64_header.S rsp.S
RSP_SRCS := rsp_test.asm

C_OBJS := $(patsubst %.c,$(BUILD)/%.o,$(C_SRCS))
S_OBJS := $(patsubst %.S,$(BUILD)/%.S.o,$(S_SRCS))
OBJS   := $(C_OBJS) $(S_OBJS)

RSP_CODE := $(patsubst %.asm,$(BUILD)/%_code.bin,$(RSP_SRCS))
RSP_DATA := $(patsubst %.asm,$(BUILD)/%_data.bin,$(RSP_SRCS))

.PHONY: all clean
all: $(ROM)

$(BUILD):
	mkdir -p $@

$(BUILD)/%_code.bin: %.asm | $(BUILD)
	$(ARMIPS) -sym2 $(BUILD)/$*.sym2 $<

$(BUILD)/%_data.bin: $(BUILD)/%_code.bin

$(BUILD)/rsp.S.o: $(RSP_CODE) $(RSP_DATA)

$(BUILD)/%.S.o: %.S | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/homebrew.elf: $(OBJS) n64.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

$(ROM): $(BUILD)/homebrew.elf romfix.py
	$(OBJCOPY) -O binary $< $@
	python3 romfix.py $@

clean:
	rm -rf $(BUILD)
