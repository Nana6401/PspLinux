set -eu
psp-gcc -c init.S -o init.o
psp-ld -Ttext 0 -e _start init.o -o init.elf
psp-objcopy -j .text -O binary init.elf init.raw
for cmd in saveon saveoff poweroff; do
 flag=$(echo "$cmd" | tr a-z A-Z)
 psp-gcc -D"$flag" -c command.S -o "$cmd.o"
 psp-ld -Ttext 0 -e _start "$cmd.o" -o "$cmd.elf"
 psp-objcopy -j .text -O binary "$cmd.elf" "$cmd.raw"
done
python3 rootfs.py
