# PspLinux - Nugget Linux D9

Run Linux 7.3.5 and a BusyBox shell directly on the PSP's Allegrex CPU. The D9 build uses a no-MMU MIPS kernel, a 32 MiB RAM window and a button-driven keyboard. It boots from the PSP Game menu through ARK. The interface is a text console.

**[Download the D9 app ZIP](https://github.com/Nana6401/PspLinux/raw/main/dist/PspLinux-D9.zip)** - [Source and build instructions](BUILD.md) - [Credits and licenses](CREDITS.md)

> **Experimental hardware release.** Nana6401 reached the shell on a PSP Street running ARK-5 and confirmed button input on D7. D9 adds model selection to the later storage and power work. Its model checks ran in simulation. Physical D9 boot, card writes and shutdown still need testing. Back up your card and use a spare. A hang or corrupted filesystem is possible.

## Install

1. Use ARK with kuBridge available. Extract the **app ZIP** on your computer.
2. Copy the entire `PSP/GAME/NuggetD9` folder to the same location on the PSP. Keep `EBOOT.PBP` and `street.bin` from the same build together.
3. Launch **Nugget Linux D9** from Game. It starts automatically after verification. Press Circle within two seconds to cancel.
4. At the prompt, try `echo hello`, `uname -a` or `ls /`. For a first boot, leave out the optional save file.

| PSP | Revision | Install location |
| --- | --- | --- |
| 1000 | 01g | Memory Stick PRO Duo |
| 2000 | 02g | Memory Stick PRO Duo |
| 3000 | 03g, 04g, 07g, 09g | Memory Stick PRO Duo |
| Go N1000 | 05g | M2 for optional saves, or internal storage for RAM-only Linux |
| Street E1000 | 11g | Memory Stick PRO Duo |

Use `ms0:/PSP/GAME/NuggetD9/` on a card or `ef0:/PSP/GAME/NuggetD9/` on the Go's internal storage. Open the Go slider for input. Unknown hardware IDs stop at the launcher.

## Type with the PSP controls

| Control | Action |
| --- | --- |
| D-pad left / right | Move one character |
| D-pad up / down | Jump ten characters |
| Cross | Type the selected character |
| Triangle / Square | Space / Backspace |
| START | Enter |
| Circle | Interrupt the foreground command |

The keyboard shows `K0W0` when button reads and watchdog keepalives both receive valid replies. If you see `KH`, release HOLD.

## Save a file

Linux runs in RAM. Only files written under a **successfully mounted** `/save` persist. With the console off, copy `Optional/STREET.SAV` to `ms0:/STREET.SAV`. **Never replace an existing save file.** All models use this name. The driver confines writes to an 8 MiB FAT16 volume inside that file.

Run `saveon` and wait for **Mounted /save** before typing

```sh
echo hello > /save/test.txt
cat /save/test.txt
cd /
poweroff
```

On the next boot, run `saveon` and `cat /save/test.txt` without rewriting the file. Use `saveoff` to unmount while keeping Linux running. To retrieve files on Windows, copy STREET.SAV to a PC and run `./Export-Saves.ps1 -SaveFile ./STREET.SAV` from the directory containing both files. Open Street-files.img in 7-Zip.

A supported card has a FAT16 or FAT32 volume, 512-byte sectors, two matching FAT chains and a contiguous save file. Fragmented or damaged containers can fail validation. Do not format a card to troubleshoot this. Stop writing if there are I/O errors. Never remove the card while running.

## Shut down

Run `cd /` then `poweroff`. This syncs and unmounts the save volume when present. If it reports a busy mount, close files and retry from outside /save. The command `exit` ends the shell and leaves PID 1 waiting.

## Report a problem

[Open an issue](https://github.com/Nana6401/PspLinux/issues) with your PSP model, firmware, release, launch location, last screen and keyboard status. Include the whole bottom strip if it shows a diagnostic code. Please leave personal files and credentials out of reports.

PspLinux is independent homebrew. Sony, PlayStation and the upstream projects do not publish or endorse this release.
