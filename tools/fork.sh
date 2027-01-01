#!/usr/bin/env bash

FORK='toshofan:kekneus373/ALPS_8.1_V2.71_kernel-3.18.79_zte_P637F10.git'

UPSTREAM='https://github.com/mosya234/ALPS_8.1_V2.71_kernel-3.18_zte_P637F10.git'

if git remote get-url origin >/dev/null 2>&1; then
    git remote set-url origin "$FORK"
else
    git remote add origin "$FORK"
fi

git remote set-url --push origin "$FORK"

if git remote get-url upstream >/dev/null 2>&1; then
    git remote set-url upstream "$UPSTREAM"
else
    git remote add upstream "$UPSTREAM"
fi
