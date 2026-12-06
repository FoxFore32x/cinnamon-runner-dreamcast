#!/bin/sh

set -e

sh-elf-objcopy -R .stack -O binary butterscotch.elf 1ST_READ.BIN

echo "Successfully generated 1ST_READ.BIN"
