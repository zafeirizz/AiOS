#!/usr/bin/env bash
set -euxo pipefail

ROOT="$(cd "$(dirname "$0")/../../../.." && pwd)"
UEFI_DIR="$ROOT/arch/x86_64/boot/uefi"
KERNEL="$ROOT/arch/x86_64/build/kernel.elf"
EFI_APP="$UEFI_DIR/build/BOOTX64.EFI"
WORK="${TMPDIR:-/tmp}/aios-uefi-smoke"
ESP="$WORK/esp.img"
SERIAL="$WORK/serial.log"
DEBUG="$WORK/debug.log"
OVMF_CODE="${OVMF_CODE:-/usr/share/OVMF/OVMF_CODE.fd}"
OVMF_VARS_TEMPLATE="${OVMF_VARS:-/usr/share/OVMF/OVMF_VARS.fd}"

for tool in qemu-system-x86_64 mformat mmd mcopy; do
    if ! command -v "$tool" >/dev/null; then
        echo "Missing required command: $tool"
        exit 1
    fi
done
if [[ ! -s "$OVMF_CODE" ]]; then
    for candidate in /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/ovmf/OVMF_CODE.fd; do
        if [[ -s "$candidate" ]]; then OVMF_CODE="$candidate"; break; fi
    done
fi
if [[ ! -s "$OVMF_VARS_TEMPLATE" ]]; then
    for candidate in /usr/share/OVMF/OVMF_VARS_4M.fd /usr/share/ovmf/OVMF_VARS.fd; do
        if [[ -s "$candidate" ]]; then OVMF_VARS_TEMPLATE="$candidate"; break; fi
    done
fi
for file in "$KERNEL" "$EFI_APP" "$OVMF_CODE" "$OVMF_VARS_TEMPLATE"; do
    if [[ ! -s "$file" ]]; then
        echo "Missing required boot-test file: $file"
        find /usr/share -maxdepth 3 -iname 'OVMF*.fd' -print 2>/dev/null || true
        exit 1
    fi
done

rm -rf "$WORK"
mkdir -p "$WORK"
cp "$OVMF_VARS_TEMPLATE" "$WORK/OVMF_VARS.fd"
dd if=/dev/zero of="$ESP" bs=1M count=64 status=none
mformat -i "$ESP" ::
mmd -i "$ESP" ::/EFI
mmd -i "$ESP" ::/EFI/BOOT
mcopy -i "$ESP" "$EFI_APP" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i "$ESP" "$KERNEL" ::/kernel.elf

set +e
timeout 20s qemu-system-x86_64 \
    -machine q35 -m 512M \
    -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
    -drive if=pflash,format=raw,file="$WORK/OVMF_VARS.fd" \
    -drive format=raw,file="$ESP" \
    -serial "file:$SERIAL" \
    -debugcon "file:$DEBUG" -global isa-debugcon.iobase=0x402 \
    -monitor none -display none -no-reboot
qemu_status=$?
set -e

if [[ "$qemu_status" -ne 124 && "$qemu_status" -ne 0 ]]; then
    echo "QEMU exited unexpectedly: $qemu_status"
    exit "$qemu_status"
fi

if ! grep -q "AiOS x86-64 kernel entered." "$SERIAL"; then
    echo "Kernel entry marker not observed. UEFI debug output:"
    cat "$DEBUG" 2>/dev/null || true
    echo "Firmware serial output:"
    cat "$SERIAL" 2>/dev/null || true
    exit 1
fi
if ! grep -q "GDT, TSS and IDT installed." "$SERIAL"; then
    echo "Kernel did not install its descriptor tables. Serial output:"
    cat "$SERIAL"
    exit 1
fi
if ! grep -q "Supervisor write protection: enabled." "$SERIAL"; then
    echo "Kernel did not enable supervisor write protection. Serial output:"
    cat "$SERIAL"
    exit 1
fi
if ! grep -q "NX: enabled." "$SERIAL"; then
    echo "Kernel did not enable the NX page-table feature. Serial output:"
    cat "$SERIAL"
    exit 1
fi
if ! grep -q "Early memory-map analysis complete." "$SERIAL"; then
    echo "Kernel did not complete early memory-map validation. Serial output:"
    cat "$SERIAL"
    exit 1
fi
if ! grep -q "Physical frame allocator ready" "$SERIAL"; then
    echo "Kernel did not initialize the physical frame allocator. Serial output:"
    cat "$SERIAL"
    exit 1
fi
if ! grep -q "First allocated physical page:" "$SERIAL"; then
    echo "Kernel did not allocate its first physical page. Serial output:"
    cat "$SERIAL"
    exit 1
fi

cat "$SERIAL"
echo "AiOS UEFI/OVMF smoke test passed."
