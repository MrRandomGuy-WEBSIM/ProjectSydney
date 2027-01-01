#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
IMAGE="$ROOT/build/Windows96-hdd.img"
MOUNT_DIR=$(mktemp -d)
LOOP=""

cleanup() {
    if mountpoint -q "$MOUNT_DIR"; then
        umount "$MOUNT_DIR"
    fi
    if [ -n "$LOOP" ]; then
        losetup -d "$LOOP"
    fi
    rmdir "$MOUNT_DIR"
}
trap cleanup EXIT INT TERM

if [ "$(id -u)" -ne 0 ]; then
    echo "Run this script with sudo: sudo $0" >&2
    exit 1
fi

for command in sfdisk losetup mkfs.fat mount umount grub-install; do
    command -v "$command" >/dev/null 2>&1 || {
        echo "Missing required command: $command" >&2
        exit 1
    }
done

[ -f "$ROOT/build/kernel.elf" ] || {
    echo "Build the kernel first with make build/kernel.elf." >&2
    exit 1
}

mkdir -p "$ROOT/build"
rm -f "$IMAGE"
truncate -s 128M "$IMAGE"

sfdisk "$IMAGE" <<'PARTITION'
label: dos
unit: sectors

start=2048, type=06, bootable
PARTITION

LOOP=$(losetup --find --show --partscan "$IMAGE")
PARTITION="${LOOP}p1"
attempt=0
while [ ! -b "$PARTITION" ] && [ "$attempt" -lt 20 ]; do
    sleep 0.1
    attempt=$((attempt + 1))
done
[ -b "$PARTITION" ] || {
    echo "The loop device partition was not created." >&2
    exit 1
}

mkfs.fat -F 16 "$PARTITION"
mount "$PARTITION" "$MOUNT_DIR"
mkdir -p "$MOUNT_DIR/boot/grub"
cp "$ROOT/build/kernel.elf" "$MOUNT_DIR/boot/kernel.elf"
cat > "$MOUNT_DIR/boot/grub/grub.cfg" <<'GRUB'
set timeout=3
set default=0
set gfxmode=1024x768x32
set gfxpayload=keep

menuentry "Windows 96 - Project Sydney" {
    set root=(hd0,msdos1)
    multiboot /boot/kernel.elf
    boot
}
GRUB

grub-install --target=i386-pc --boot-directory="$MOUNT_DIR/boot" \
    --modules="part_msdos fat multiboot" --recheck --force "$LOOP"

sync
umount "$MOUNT_DIR"
losetup -d "$LOOP"
LOOP=""
echo "Created bootable Windows 96 hard-disk image: $IMAGE"
