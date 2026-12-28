#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../../../.." && pwd)"
UEFI_DIR="$ROOT/arch/x86_64/boot/uefi"
KERNEL="$ROOT/arch/x86_64/build/kernel.elf"
EFI_APP="$UEFI_DIR/build/BOOTX64.EFI"
WORK="\${TMPDIR:-/tmp}/aios-uefi-smoke"
ESP="$WORK/esp.img"
SERIAL="$WORK/serial.log"
OVMF_CODE="\${OVMF_CODE:-/usr/share/OVMF/OVMF_CODE.fd}"
OVMF_VARS_TEMPLATE="\${OVMF_VARS:-/usr/share/OVMF/OVMF_VARS.fd}"

command -v qemu-system-x86_64 >/dev/null
command -v mformat >/dev/null
command -v mmd >/dev/null
command -v mcopy >/dev/null
test -s "$KERNEL"
test -s "$EFI_APP"
test -s "$OVMF_CODE"
test -s "$OVMF_VARS_TEMPLATE"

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
    -serial "file:$SERIAL" -monitor none -display none -no-reboot
qemu_status=$?
set -e

if [[ "$qemu_status" -ne 124 && "$qemu_status" -ne 0 ]]; then
    echo "QEMU exited unexpectedly: $qemu_status"
    exit "$qemu_status"
fi

if ! grep -q "AiOS x86-64 kernel entered." "$SERIAL"; then
    echo "Kernel entry marker not observed. Serial output:"
    cat "$SERIAL" 2>/dev/null || true
    exit 1
fi
if ! grep -q "Early memory-map analysis complete." "$SERIAL"; then
    echo "Kernel did not complete early memory-map validation. Serial output:"
    cat "$SERIAL"
    exit 1
fi

cat "$SERIAL"
echo "AiOS UEFI/OVMF smoke test passed."
