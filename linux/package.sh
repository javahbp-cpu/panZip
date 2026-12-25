#!/usr/bin/env bash
# 从同一对预编译文件生成便携包和系统包，不执行安装。
set -euo pipefail
version=1.5.1
arch=${1:?usage: package.sh arch binary menu.so output_dir}
bin=$(realpath "$2")
menu=$(realpath "$3")
mkdir -p "$4"
out=$(realpath "$4")/panZip-$version-linux-$arch
cd "$(dirname "$0")"
case "$arch" in
    amd64) cpu=x86_64; machine='X86-64' ;;
    arm64) cpu=aarch64; machine='AArch64' ;;
    loong64) cpu=loongarch64; machine='LoongArch' ;;
    *) exit 2 ;;
esac
export LC_ALL=C
for elf in "$bin" "$menu"; do
    readelf -h "$elf" | grep 'Machine:' | grep -F "$machine"
done
deps='libqt5widgets5 (>= 5.11), libqt5gui5, libqt5core5a, libarchive13, libzip4 (>= 1.5), libc6 (>= 2.28), libstdc++6 (>= 8)'
if [[ $arch == loong64 ]]; then
    deps='libqt5widgets5t64, libqt5gui5t64, libqt5core5t64, libarchive13t64, libzip5, libc6 (>= 2.36), libstdc++6 (>= 13.2)'
fi
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir "$tmp/panZip"
install -m755 "$bin" "$tmp/panZip/panzip"
install -m644 README.md ../LICENSE "$tmp/panZip/"
tar --owner=0 --group=0 -C "$tmp" -czf "$out.tar.gz" panZip
stage(){
    make -s install BIN="$bin" MENU="$menu" DESTDIR="$tmp/$1" PLUGIN_DIR="$2"
}
stage deb "/usr/lib/$cpu-linux-gnu/peony-extensions"
mkdir "$tmp/deb/DEBIAN"
cat >"$tmp/deb/DEBIAN/control" <<EOF
Package: panzip
Version: $version
Architecture: $arch
Maintainer: panZip <javahbp-cpu@users.noreply.github.com>
Section: utils
Priority: optional
Depends: $deps
Homepage: https://github.com/javahbp-cpu/panZip
Description: panZip desktop archive manager
 Native Qt archive manager with parallel ZIP extraction.
EOF
dpkg-deb --root-owner-group -Zxz --build "$tmp/deb" "$out.deb"

stage rpm /usr/lib64/peony-extensions
# 跨架构构建时从 ELF 读取依赖，避免对目标二进制调用宿主机的 ldd。
requires=$(readelf -d "$bin" "$menu" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/Requires: \1()(64bit)/p' | sort -u)
# 新 ABI 龙芯包还要求较新的 C 和 C++ 运行库。
if [[ $arch == loong64 ]]; then
    requires+=$'\nRequires: libc.so.6(GLIBC_2.36)(64bit)\nRequires: libstdc++.so.6(GLIBCXX_3.4.32)(64bit)'
fi
cat >"$tmp/panzip.spec" <<EOF
%global __os_install_post %{nil}
%global debug_package %{nil}
Name: panzip
Version: $version
Release: 1
Summary: panZip desktop archive manager
License: GPL-3.0-only
URL: https://github.com/javahbp-cpu/panZip
AutoReqProv: no
$requires
%description
Native Qt archive manager with parallel ZIP extraction.
%install
mkdir -p "%{buildroot}"
cp -a "$tmp/rpm/usr" "%{buildroot}/"
%files
%defattr(-,root,root,-)
/usr/bin/panzip
%license /usr/share/doc/panzip/copyright
/usr/lib64/peony-extensions/libpanzip-menu.so
/usr/share/applications/panzip.desktop
/usr/share/applications/context-menus/panzip.conf
/usr/share/icons/hicolor/256x256/apps/panzip.png
EOF
rpmbuild -bb --quiet --target "$cpu" --define "_topdir $tmp" "$tmp/panzip.spec"
cp "$tmp/RPMS/$cpu/panzip-$version-1.$cpu.rpm" "$out.rpm"
