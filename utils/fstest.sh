#!/usr/bin/env bash
set -euo pipefail

# Resolve the directory containing this script, regardless of cwd.
script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

# Fully qualified paths to utility binaries used by this test script.
bfs="${script_dir}/bfs"
mkdisk="${script_dir}/mkdisk"

# Make a small file and a large file for testing
seq 10 > small
seq 2048 > large


# Run a test, arguments are test, test name
function runTest {
    echo ""
    echo "Running $2 test"
    echo "=========================================="

    if $1; then
        echo "$2 test.....PASSED"
        return 0
    else
        echo "$2 test.....FAILED"
        return -1
    fi
}

# Return success if $1 is a substring of $2 (including exact match).
function contains {
    local needle="$1"
    local haystack="$2"

    [[ "$haystack" == *"$needle"* ]]
}

# Return success if the output of $1 contains string $2
function expect {
    echo "$1"
    local out=$(eval "$1")

    if contains "$2" "$out"; then
        return 0
    else
        echo "Expected: $2"
        echo "Got: $out"
        return -1
    fi
}


# test the format by creating and formatting disk images of various
# sizes
function format {
    expect "$mkdisk disk.img 1024; $bfs disk.img format 2>&1" \
           "Disk blocks: 1024 used: 5 free: 1019" &&\
    expect "$mkdisk disk.img 2048; $bfs disk.img format 2>&1" \
           "Disk blocks: 2048 used: 9 free: 2039" &&\
    expect "$mkdisk disk.img 4096; $bfs disk.img format 2>&1" \
           "Disk blocks: 4096 used: 17 free: 4079"
}

# test that a freshly formatted disk has an empty directory
function emptyDir {
    echo "Creating disk image"
    $mkdisk disk.img 2048
    $bfs disk.img format

    local received=$($bfs disk.img ls)

    [ -z "$received" ] && \
    expect "$bfs disk.img info 2>&1" "Disk blocks: 2048 used: 9 free: 2039"
}

# test the ability to copy in a small file
function smallWrite {
    echo "Creating disk image"
    $mkdisk disk.img 2048
    $bfs disk.img format
    expect "$bfs disk.img cp small . 2>&1" "Disk blocks: 2048 used: 10 free: 2038"
}

# test the ability read a small file
function smallRead {
    local original=$(cat small)
    local onDisk=$($bfs disk.img cat small)
    [ "$original" == "$onDisk" ]
}

# test the ability to write a large file
function largeWrite {
    echo "Creating disk image"
    $mkdisk disk.img 2048
    $bfs disk.img format
    expect "$bfs disk.img cp large . 2>&1" "Disk blocks: 2048 used: 18 free: 2030"
}

# test the ability to read a large file
function largeRead {
    local original=$(cat large)
    local onDisk=$($bfs disk.img cat large)
    [ "$original" == "$onDisk" ]
}

# test the ability to list a large directory
function dirTest {

    echo "Creating disk image"
    $mkdisk disk.img 2048
    $bfs disk.img format

    echo "Adding files"
    local expected=$(seq 200)
    for x in $expected
    do
        echo $x
        $bfs disk.img cp large $x 2> /dev/null
    done

    local received=$($bfs disk.img ls)

    expect "$bfs disk.img info 2>&1" "Disk blocks: 2048 used: 1815 free: 233" &&\
        [ "$expected" == "$received" ]
}

runTest format "format"
runTest emptyDir "empty directory"
runTest smallWrite "small write"
runTest smallRead "small read"
runTest largeWrite "large write"
runTest largeRead "large read"
runTest dirTest "directory"