#!/bin/sh
set -eu
mkdir -p upstream
cd upstream
fetch() {
 if [ ! -f "$1" ]; then curl --retry 3 -fL "$2" -o "$1"; fi
 echo "$3  $1" | sha256sum -c -
}
fetch linux.tgz https://codeload.github.com/crmaykish/mackerel-linux/tar.gz/4fa7985a3 47ed4f04261fddfd324cfba12e6bf411e45bbbfeb45f4321283aaf2c5f67ea6e
fetch busybox-1.7.0.tar.bz2 https://busybox.net/downloads/busybox-1.7.0.tar.bz2 b8b991dda8d386ef0210b421670efa6f72da2a5c382c544e6791efa0cbaeac76
fetch uClibc-0.9.29.tar.bz2 https://uclibc.org/downloads/old-releases/uClibc-0.9.29.tar.bz2 ca70501ae859cd86b387bb196908838275b4b06e6f4d692f9aa51b8a633334a7
fetch busybox-0.22.config.gz https://psplinux.info/wp-content/uploads/2011/09/busybox-0.22.config.gz 3656e3b8986702017e1afd6793e6695f6ddf1696e26366dd4f02286c36b52b02
fetch buildroot_patches-0.22.zip https://psplinux.info/wp-content/uploads/2011/09/buildroot_patches-0.22.zip 32091d1e00a580cbb03612f036bb89eaca85460ca6949eb0b7b502a27ead6c7b
