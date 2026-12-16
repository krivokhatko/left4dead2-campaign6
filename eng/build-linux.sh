#!/bin/bash
# Native i386 build. Use the distribution toolchain, not a prebuilt mod.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/linux
# SRCDS ships a libstdc++ older than sized delete (CXXABI_1.3.9).
cxx=(g++ -m32 -std=c++17 -O2 -fno-exceptions -fno-rtti -fno-sized-deallocation -Wall -Wextra -Werror)
libs=(-ldl)
# Also support a private extraction of Ubuntu multilib development packages
# on hosts with i386 runtime support but only a 64-bit compiler installed.
tc="$PWD/build/linux/toolchain/usr"
if [[ -e "$tc/lib32/libc_nonshared.a" ]]; then
    inc="$tc/include/x86_64-linux-gnu"
    gcc="$tc/lib/gcc/x86_64-linux-gnu/13/32"
    cxx+=(-isystem "$inc/c++/13/32" -isystem "$inc" -isystem /usr/include/x86_64-linux-gnu
          -B"$gcc/" -B"$tc/lib32/" -L/lib/i386-linux-gnu -nodefaultlibs)
    libs=(-Wl,-l:libc.so.6 -Wl,-l:libgcc_s.so.1 -Wl,-l:libstdc++.so.6 "$tc/lib32/libc_nonshared.a")
fi
"${cxx[@]}" tests/PluginTests.cpp -o build/linux/tests "${libs[@]}"
build/linux/tests
"${cxx[@]}" -DCAMPAIGN6_DEDICATED -fvisibility=hidden -fPIC -shared src/plugin/plugin.cpp \
    -Wl,-z,relro,-z,now,-z,defs -o build/campaign6_server.so "${libs[@]}"
