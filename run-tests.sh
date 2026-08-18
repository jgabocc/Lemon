#!/usr/bin/env bash
# Compila y corre las pruebas, y deja el informe en build/<config>/bin/pruebas.txt
set -u
CONFIG="${1:-Debug}"
export PATH="/c/Qt/6.8.3/msvc2022_64/bin:$PATH"
export QT_PLUGIN_PATH="C:/Qt/6.8.3/msvc2022_64/plugins"
EXE="d:/Lemon/build/$CONFIG/bin/lemon-tests.exe"
REPORT="d:/Lemon/build/$CONFIG/bin/pruebas.txt"
rm -f "$REPORT"
"$EXE" -platform offscreen "${@:2}" >/dev/null 2>&1
CODE=$?
cat "$REPORT" 2>/dev/null
echo "CODIGO=$CODE"
exit $CODE
