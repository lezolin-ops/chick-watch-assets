#!/bin/sh
# Motion gate: baked firmware clips, then every battle move frame by frame.
# Extra arguments go to battle.js, e.g. --only 螳螂
set -u
DIR=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
PY=/usr/bin/python3
if [ ! -x "$PY" ]; then PY=python3; fi

echo "=== [1/2] Firmware clips ==="
"$PY" "$DIR/clips.py"
CLIPS=$?

echo ""
echo "=== [2/2] Battle prototype ==="
if [ ! -d "$DIR/node_modules/playwright" ]; then
    echo "First run: installing Playwright..."
    (cd "$DIR" && npm install --silent && npx playwright install chromium) || exit 2
fi
node "$DIR/battle.js" "$@"
BATTLE=$?

[ "$CLIPS" -eq 0 ] && [ "$BATTLE" -eq 0 ]
