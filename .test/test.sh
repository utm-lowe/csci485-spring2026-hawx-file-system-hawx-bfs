#!/bin/bash
expected=7

make fstest > .test/hawx.out 2>&1
passed=$(grep PASSED .test/hawx.out | wc -l)

cat .test/hawx.out

echo
echo
echo "Passed $passed out of $expected tests."

if [ $passed -ne $expected ]; then exit 1; fi
