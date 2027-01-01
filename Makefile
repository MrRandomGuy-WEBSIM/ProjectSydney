CC := gcc
AS := gcc
LD := ld
CFLAGS := -m32 -std=gnu11 -O2 -ffreestanding -fno-pie -fno-stack-protector -fno-builtin -Wall -Wextra -Werror -mno-mmx -mno-sse
ASFLAGS := -m32 -ffreestanding -fno-pie
LDFLAGS := -m elf_i386 -T boot/linker.ld -nostdlib

BUILD := build
ISO_ROOT := $(BUILD)/iso

.PHONY: all clean iso disk

all: iso disk

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/boot.o: boot/boot.S | $(BUILD)
	$(AS) $(ASFLAGS) -c $< -o $@

$(BUILD)/midi.o: src/midi.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.o: src/kernel.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/apps.o: src/apps.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/graphics.o: src/graphics.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/nt4_icons.o: assets/nt4_icons.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/fs.o: src/fs.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/window.o: src/window.c src/window.h | $(BUILD)
	$(CC) $(CFLAGS) -c src/window.c -o $@

$(BUILD)/shell.o: src/shell.c src/shell.h | $(BUILD)
	$(CC) $(CFLAGS) -c src/shell.c -o $@

$(BUILD)/kernel.elf: $(BUILD)/boot.o $(BUILD)/kernel.o $(BUILD)/apps.o $(BUILD)/graphics.o $(BUILD)/nt4_icons.o $(BUILD)/fs.o $(BUILD)/window.o $(BUILD)/shell.o $(BUILD)/midi.o
	$(LD) $(LDFLAGS) -o $@ $^

disk: | $(BUILD)
	@if [ ! -f "$(BUILD)/Windows96-data.img" ]; then \
		truncate -s 32M "$(BUILD)/Windows96-data.img"; \
		mkfs.fat -F 16 "$(BUILD)/Windows96-data.img"; \
	fi

iso: $(BUILD)/kernel.elf
	mkdir -p $(ISO_ROOT)/boot/grub
	cp $(BUILD)/kernel.elf $(ISO_ROOT)/boot/kernel.elf
	cp boot/grub.cfg $(ISO_ROOT)/boot/grub/grub.cfg
	@if [ -f "$(BUILD)/Windows96-install.img" ]; then cp "$(BUILD)/Windows96-install.img" $(ISO_ROOT)/boot/Windows96-install.img; fi
	grub-mkrescue -o $(BUILD)/Windows96.iso $(ISO_ROOT)


clean:
	rm -rf "$(ISO_ROOT)" "$(BUILD)"/*.o "$(BUILD)/kernel.elf" "$(BUILD)/Windows96.iso"
