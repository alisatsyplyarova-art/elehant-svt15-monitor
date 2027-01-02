#!/bin/sh
# Веб-страницы прошивки без платы: ./run.sh [порт] [empty]. Нужен только g++.
set -e
cd "$(dirname "$0")"
src=${SRC:-../../3.2.36}
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
g++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined -g -Istubs -I"$src" preview.cpp -o "$bin"
echo "http://127.0.0.1:${1:-8080}/"
"$bin" "$@"
