#!/bin/sh

# Adapted from pcsx-redux, changed the option a bit with what I found in libdragon

set -ex

JOBS=${JOBS:-$(nproc 2> /dev/null || echo 1)}

for url in https://ftpmirror.gnu.org/gnu/binutils/binutils-2.47.tar.gz https://mirrors.kernel.org/gnu/binutils/binutils-2.47.tar.gz ; do
	wget --max-redirect=2 --timeout=60 --continue --trust-server-names $url && break
done
tar xvfz binutils-2.47.tar.gz
cd binutils-2.47
./configure --target=mips64-elf --with-cpu=mips64vr4300 --disable-multilib --disable-nls --disable-werror --prefix=$PREFIX
make -j$JOBS
make install-strip


for url in https://ftpmirror.gnu.org/gnu/gcc/gcc-16.2.0/gcc-16.2.0.tar.gz https://mirrors.kernel.org/gnu/gcc/gcc-16.2.0/gcc-16.2.0.tar.gz ; do
	wget --max-redirect=2 --timeout=60 --continue --trust-server-names $url && break
done
tar xvfz gcc-16.2.0.tar.gz
cd gcc-16.2.0
./contrib/download_prerequisites
mkdir build
cd build
../configure --target=mips64-elf \
	--with-arch=vr4300 --with-tune=vr4300 \
	--disable-multilib --without-headers --with-newlib \
	--without-isl --disable-nls --disable-threads --disable-shared \
	--disable-libssp --disable-libgomp --disable-werror \
	--with-as=$PREFIX/bin/mips64-elf-as \
	--with-ld=$PREFIX/bin/mips64-elf-ld \
	--enable-languages=c
make -j$JOBS all-gcc
make install-strip-gcc
