CC      := mips64-elf-gcc
LD      := mips64-elf-ld
OBJCOPY := mips64-elf-objcopy
ARMIPS  := armips

CFLAGS  := -march=vr4300 -mtune=vr4300 -mabi=o64 -EB
CFLAGS  += -ffreestanding -fno-builtin -fno-pic -mno-abicalls -G0
CFLAGS  += -g -Wall -Wextra
LDFLAGS := -T n64.ld

BUILD	:= build
ROM	:= $(BUILD)/homebrew.z64
C_OBJS	:= $(BUILD)/test.o $(BUILD)/linalg.o $(BUILD)/interrupt.o
S_OBJS	:= $(BUILD)/n64_header.S.o $(BUILD)/boot.S.o $(BUILD)/math.S.o $(BUILD)/interrupt.S.o
OBJS	:= $(C_OBJS) $(S_OBJS)
RSP	:= $(BUILD)/rsp_test.bin $(BUILD)/rsp_test_data.bin

.PHONY: all clean
all: $(ROM)

$(BUILD):
	mkdir -p $@

$(BUILD)/rsp_test.bin: rsp_test.asm | $(BUILD)
	$(ARMIPS) $<

$(BUILD)/rsp_test_data.bin: $(BUILD)/rsp_test.bin

$(BUILD)/n64_header.S.o: $(RSP)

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
