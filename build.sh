#!/bin/sh
# Run from a Linux host with PSPSDK, PSPSDK CFW headers and psp-gcc.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
out=$(realpath -m "${BUILD_DIR:-$root/build}")
mkdir -p "$out"
cd "$out"
fetch() {
 if [ ! -f "$1" ]; then curl -fL "$2" -o "$1"; fi
 echo "$3  $1" | sha256sum -c -
}
fetch linux.tgz https://codeload.github.com/crmaykish/mackerel-linux/tar.gz/4fa7985a3 47ed4f04261fddfd324cfba12e6bf411e45bbbfeb45f4321283aaf2c5f67ea6e
fetch psp.zip https://psplinux.info/wp-content/uploads/2011/09/uclinux_on_psp-0.22.zip 1ef616a3414a8916d731fab25ecadbe0dc1b77addf649b3c03f098fe48867ede
mkdir kernel
tar xzf linux.tgz --strip-components=1 -C kernel
cd kernel
patch -p1 < "$root/kernel/psp.patch"
cp -R "$root/kernel/overlay/." .
cp "$root/kernel/tested.config" .config
cd ..
cp "$root"/userspace/* "$root"/loader/* "$root"/tests/* .
cp kernel/arch/mips/psp/psp-model.h .
python3 extract.py psp.zip
sh mkinit.sh
cp street.cpio kernel/
export KBUILD_BUILD_USER=psplinux KBUILD_BUILD_HOST=release KBUILD_BUILD_VERSION=9
export KBUILD_BUILD_TIMESTAMP='Thu Dec 17 00:00:00 UTC 2026'
make -C kernel ARCH=mips CROSS_COMPILE=psp- olddefconfig
make -C kernel ARCH=mips CROSS_COMPILE=psp- -j"${JOBS:-4}" vmlinux
cp kernel/vmlinux .
psp-objcopy -O binary -R .reginfo -R .MIPS.abiflags -R .comment -S vmlinux street.bin
python3 pin.py
make -B
psp-objcopy -O binary -j .text enter.o enter.bin
python3 check.py
python3 test-loader.py
python3 test-init.py
python3 test-commands.py
python3 probe.py
cc -Wall -Werror test-model.c -o test-model
./test-model
sed -n '/^\/\* Single owner/,/^static void poll_buttons/{ /^static void poll_buttons/!p; }' kernel/arch/mips/psp/board.c > syscon.inc
cc -Wall -Werror test-sc.c -o test-sc
./test-sc
truncate -s 8M inner.img
mkfs.fat -F 16 -s 2 -n STREETSAVE inner.img
python3 "$root/storage/mkcontainer.py"
KERNEL="$out/kernel" python3 disk-test.py
mkdir -p package/PSP/GAME/NuggetD9 package/Optional
cp street.bin EBOOT.PBP package/PSP/GAME/NuggetD9/
cp STREET.SAV package/Optional/
cp "$root/storage/Export-Saves.ps1" "$root/README.md" "$root/CREDITS.md" package/
cp -R "$root/licenses" package/
