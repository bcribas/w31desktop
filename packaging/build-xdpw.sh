#!/bin/bash
# Instalar: sudo dnf install --no-gpgchecks packaging/out/xdg-desktop-portal-wlr-*.rpm
# Recompila o xdg-desktop-portal-wlr do Fedora com xdpw-retry-timer.patch. O pacote sai em packaging/out/.
# Precisa de: dnf install rpm-build 'dnf-command(builddep)'
set -e; cd "$(dirname "$0")"; here=$PWD; mkdir -p out; top=$(mktemp -d -p out xdpw.XXXX); top=$(realpath "$top")
(cd "$top" && dnf -q download --source xdg-desktop-portal-wlr && rpm -i --define "_topdir $top" ./*.src.rpm)
cp xdpw-retry-timer.patch "$top/SOURCES/"
spec="$top/SPECS/xdg-desktop-portal-wlr.spec"
sed -i '0,/^Source0*:.*/s//&\nPatch9000: xdpw-retry-timer.patch/' "$spec"
grep -q '^%autosetup' "$spec" && sed -i 's/^%autosetup.*/%autosetup -N\n%patch -P 9000 -p1/' "$spec" || sed -i '/^%setup/a %patch -P 9000 -p1' "$spec"
sudo dnf -q -y builddep "$spec" >/dev/null
rpmbuild -bb --quiet --define "_topdir $top" --define 'dist .fc45.w31' "$spec"
cp "$top"/RPMS/*/xdg-desktop-portal-wlr-[0-9]*.rpm out/; rm -rf "$top"; ls out/xdg-desktop-portal-wlr*
