#!/bin/bash
# Fetches wifi-sdr and devourer, puts our changes in and assembles the program for the adapter's chip, all below build/ (not in the repository).
# Needs: git, python3, and binutils-mipsel-linux-gnu with xxd. Without these two (Fedora has no such binutils) podman or docker does that part in an
# Ubuntu container. Then: ./build.sh (Android) or ./build-linux.sh
set -e -o pipefail; cd "$(dirname "$0")"; H=$PWD; B=$H/build/wifi-sdr
[ -d "$B/.git" ] || git clone -q https://github.com/gilankpam/wifi-sdr "$B"
# A fixed version: changes.patch fits only this one.
cd "$B"; git checkout -q -f 3cb238eb8c0607e85bbb63614ffc7886f795b182; git submodule update -q --init external/devourer; git -C external/devourer checkout -q -f .
git apply "$H/radio/changes.patch"
mkdir -p web fw; cp "$H"/radio/{txlab.cpp,txlab.h,recorder.h} web/; cp -r "$H/radio/txlab" web/
python3 - "$H/../../app/src/main/assets/tables.bin" web/txlab/tables_bin.h <<'EOF'
import sys
b = open(sys.argv[1], 'rb').read()
open(sys.argv[2], 'w').write('unsigned char tables_bin[] = {' + ','.join(map(str, b)) + '};\nunsigned int tables_bin_len = %d;\n' % len(b))
EOF
# The addresses are the places in the chip's memory where each program is put; they have to match the ones in wifi-sdr's sources.
cat > fw/asm.sh <<'EOF'
set -e
asm() { mipsel-linux-gnu-as -EL -march=mips32r2 -mips16 -mmips16e2 -I src/fw "src/fw/$1.S" -o "fw/$1.o"; mipsel-linux-gnu-ld -EL -Ttext="$2" -e _start -o "fw/$1.elf" "fw/$1.o"; mipsel-linux-gnu-objcopy -O binary -j .text "fw/$1.elf" "fw/$1.bin"; (cd fw && xxd -i "$1.bin" "$1.h"); }
asm stream8822b 0x80000230; asm stream8822b_res 0x800249c0; asm stream8822c 0x8003003c
EOF
if command -v mipsel-linux-gnu-as >/dev/null && command -v xxd >/dev/null; then bash fw/asm.sh
else
  C=$(command -v podman || command -v docker) || { echo "Install binutils-mipsel-linux-gnu and xxd, or podman or docker."; exit 1; }
  "$C" build -q -t avatar-t4u-asm - <<'EOF' >/dev/null
FROM docker.io/library/ubuntu:22.04
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends binutils-mipsel-linux-gnu xxd >/dev/null
EOF
  # Through pipes, not a mounted folder: no trouble with SELinux labels or file owners.
  tar -c src/fw fw/asm.sh | "$C" run --rm -i avatar-t4u-asm sh -c 'mkdir /w && cd /w && tar -x && bash fw/asm.sh >&2 && tar -c fw' | tar -x
fi
for f in stream8822b stream8822b_res stream8822c; do [ -s "fw/$f.h" ] || { echo "not assembled: $f"; exit 1; }; done
echo "ready: $B"
