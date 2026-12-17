# Building D9

Use a Linux filesystem, with PSPSDK and the PSP CFW SDK installed. The release used psp-gcc 15.2.0 and binutils 2.44. The compiler must find kubridge.h and libpspkubridge. Install host GCC, Git, Make, curl, patch, tar, flex, bison, m4, bc, OpenSSL and ELF development headers, Python 3 with Unicorn 2, dosfstools and mtools.

Run `sh build.sh` in a fresh checkout. To build again set BUILD_DIR to a fresh directory. JOBS defaults to 4. The script validates input hashes, patches the upstream tree, builds the initramfs and kernel, pins its hash in the launcher and runs the tests. Output goes to build/package. Build metadata and FAT volume IDs can differ. The D9 release banner includes a local staging Git suffix. The upstream revision is 4fa7985a3.

## Source layout

- kernel/psp.patch changes existing files in [mackerel-linux](https://github.com/crmaykish/mackerel-linux/tree/4fa7985a3). kernel/overlay supplies new files including the board drivers and font. kernel/tested.config records the build configuration.
- loader contains the ARK user-mode launcher, image checks and assembly handoff. The loader and kernel share kernel/overlay/arch/mips/psp/psp-model.h.
- userspace contains the native init, save and power commands, plus the bFLT conversion and initramfs generator. storage contains the save image generator and Windows export tool.
- tests records the offline results. CPU tests omit hardware-specific CP0/cache operations and use synthetic registers. Shell tests mock system calls. Disk tests use disposable images.

## Upstream inputs

The source bundle for D9 contains the upstream kernel archive, BusyBox and uClibc sources, legacy configuration and toolchain patches. Put linux.tgz and the [archived PSP 0.22 package](https://psplinux.info/wp-content/uploads/2011/09/uclinux_on_psp-0.22.zip) named psp.zip in BUILD_DIR to avoid network downloads.

The standard build uses the archived BusyBox executable. To study or rebuild its legacy toolchain, see Jackson Mo's README inside [Buildroot patches](https://psplinux.info/wp-content/uploads/2011/09/buildroot_patches-0.22.zip), [BusyBox config](https://psplinux.info/wp-content/uploads/2011/09/busybox-0.22.config.gz), [BusyBox 1.7.0](https://busybox.net/downloads/busybox-1.7.0.tar.bz2) and [uClibc 0.9.29](https://uclibc.org/downloads/old-releases/uClibc-0.9.29.tar.bz2). The converter requires the exact input digest and instruction layout. Do not apply it to a different binary without checking those offsets.
