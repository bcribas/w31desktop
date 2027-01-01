#!/bin/bash
# Gera packaging/out/w31-*.rpm. Precisa de: dnf install rpm-build e as BuildRequires de w31.spec
set -e; cd "$(dirname "$0")/.."; v=$(sed -n 's/^Version: *//p' packaging/w31.spec); mkdir -p packaging/out; top=$(realpath "$(mktemp -d -p packaging/out rpm.XXXX)"); mkdir -p "$top/SOURCES"
tar czf "$top/SOURCES/w31-$v.tar.gz" --transform "s#^#w31-$v/#" meson.build src protocol data session man tests/unit LICENSE README.md README.pt-BR.md
rpmbuild -bb --quiet --define "_topdir $top" packaging/w31.spec
rm -f packaging/out/w31-[0-9]*.rpm; cp "$top"/RPMS/*/w31-[0-9]*.rpm packaging/out/; rm -rf "$top"; ls packaging/out/w31-[0-9]*.rpm
