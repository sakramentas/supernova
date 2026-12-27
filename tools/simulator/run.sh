#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Unpacks a package where the head unit would and starts it in the simulator.
#
#   run.sh [PACKAGE.zip ID NAME [options of simulate.py]]
#
# Without arguments it shows the browser for ten seconds: picture in out/browser.png.
#
# ID is the app's number, such as 0xE3. The simulated drives are in build/sim/NAME, the whole log
# in out/NAME.log; its last lines are printed.
set -eu

if [ $# -eq 0 ]; then
  set -- build/supernova.zip 0xE3 browser --shot 8,out/browser.png --close-at 10
fi

package=$1
id=$2
name=$3
shift 3
drives=build/sim/$name
app=$drives/HDD3/Qt/0x000000${id#0x}/app
log=out/$name.log

rm -rf "$drives"
mkdir -p "$app" "$drives/HDD3/Qt/0x000000${id#0x}/data" "$drives/HDD7/Qt" out
mkdir -p "$drives/SD/Qt/APPICON" "$drives/SD/Qt/OTAICON"
python3 -m zipfile -e "$package" "$app"

status=0
xvfb-run -a -s "-screen 0 1024x1280x24" "${PYTHON:-deps/venv/bin/python}" \
  tools/simulator/simulate.py "$app/web.exe" --id "$id" --root "$drives" "$@" >"$log" 2>&1 || status=$?

cat "$log" "${app%/app}"/data/*.log 2>/dev/null | grep -vE "not implemented|libEGL|sim: a rule" | cut -c1-240 | tail -n "${LINES_SHOWN:-16}"
exit "$status"
