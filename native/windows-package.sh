#!/usr/bin/env bash
# Run in native/ after make check under MSYS2 UCRT64.
set -euo pipefail
[[ "$MSYSTEM" == UCRT64 ]]
out=Starfall-Windows-x64
mkdir "$out"
mkdir "$out/licenses"
cp starfall.exe Pilot.otf sky.{vert,frag}.spv ui.{vert,frag}.spv "$out/"
strip --strip-debug "$out/starfall.exe"
cp windows-readme.txt "$out/README.txt"
sed -n '/^Noto Sans CJK JP Bold/,$p' ../NOTICE.txt > "$out/licenses/Noto.txt"
test -s "$out/licenses/Noto.txt"

# Resolve transitive UCRT64 imports, leaving Windows system DLLs to the OS.
queue=("$out/starfall.exe")
shopt -s nocaseglob
for ((i=0; i<${#queue[@]}; i++)); do
    file=${queue[i]}
    objdump -f "$file" | grep 'file format pei-x86-64'
    while read -r name; do
        name=${name%$'\r'}
        src="/ucrt64/bin/$name"
        if [[ -f "$src" && ! -f "$out/$name" ]]; then
            cp "$src" "$out/"
            queue+=("$out/$name")
            package=$(pacman -Qoq "$src")
            pacman -Q "$package" >> "$out/licenses/packages.txt"
        fi
    done < <(objdump -p "$file" | awk '/DLL Name:/ {print $3}')
done
sort -u -o "$out/licenses/packages.txt" "$out/licenses/packages.txt"
cp -R /ucrt64/share/licenses/. "$out/licenses/"
test -f "$out/SDL2.dll"
test -f "$out/libfreetype-6.dll"
