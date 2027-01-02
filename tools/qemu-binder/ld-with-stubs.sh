#!/bin/bash
# Linker wrapper for the emulator build: add the dummy symbols to the main
# kernel link only. Needs REAL_LD and STUBS_O in the environment.
case " $* " in
*arch/arm/kernel/vmlinux.lds*) exec "$REAL_LD" "$@" "$STUBS_O" ;;
*) exec "$REAL_LD" "$@" ;;
esac
