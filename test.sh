#!/usr/bin/env bash
# Builds and runs test_converter.c, which holds all the tests (see the comments at its top).
# Needs gcc. The website tests are skipped unless the site is running (python3 server.py).
cd "$(dirname "$0")"
gcc -Wall -o test_converter test_converter.c || exit 1
./test_converter
status=$?
rm -f test_converter
exit $status
