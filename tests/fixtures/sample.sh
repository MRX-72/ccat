#!/usr/bin/env bash
# Shell sample
set -euo pipefail

NAME="${1:-world}"
COUNT=3

greet() {
    local who="$1"
    echo "Hello, ${who}!"
}

for i in $(seq 1 "$COUNT"); do
    greet "$NAME"
done

if [[ -f /etc/hosts ]]; then
    echo 'single quoted $NAME'
fi
