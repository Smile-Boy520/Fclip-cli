#!/usr/bin/env bash
set -e

cd "$(dirname "$0")"

CXX=""
if command -v clang++ >/dev/null 2>&1; then
    CXX=clang++
elif command -v g++ >/dev/null 2>&1; then
    CXX=g++
else
    echo "error: need clang++ or g++ (C++17)" >&2
    exit 1
fi

"$CXX" -std=c++17 -O2 -o fclip fclip.cpp

mkdir -p "$HOME/.local/bin"
mv fclip "$HOME/.local/bin/fclip"

LINE='export PATH="$HOME/.local/bin:$PATH"'

if grep -qF "$LINE" "$HOME/.bashrc" 2>/dev/null; then
    :
else
    echo "$LINE" >> "$HOME/.bashrc"
fi

echo "installed: $HOME/.local/bin/fclip"
echo "run: source ~/.bashrc"
