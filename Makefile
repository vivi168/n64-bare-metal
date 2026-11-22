CC      := mips64-elf-gcc
LD      := mips64-elf-ld
OBJCOPY := mips64-elf-objcopy

CFLAGS  := -march=vr4300 -mtune=vr4300 -mabi=o64 -EB
CFLAGS  += -ffreestanding -fno-builtin -fno-pic -mno-abicalls -G8
CFLAGS  += -g -Wall -Wextra
LDFLAGS := -T n64.ld

BUILD   := build
ROM     := $(BUILD)/homebrew.z64
OBJS    := $(BUILD)/n64_header.o $(BUILD)/boot.o $(BUILD)/test.o $(BUILD)/interrupt.o $(BUILD)/math.o

.PHONY: all clean
all: $(ROM)

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: %.S | $(BUILD)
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
