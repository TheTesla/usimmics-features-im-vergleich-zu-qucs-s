#!/bin/sh
# usage: run_tests.sh BUILD_DIR
# BUILD_DIR: Ninja build of Qucs-S with both patches (targets qucs-s, qucs-strans)
set -e
build=$(cd "$1" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
export QT_QPA_PLATFORM=offscreen HOME="$out"

python3 "$here/generate_eye_data.py" "$out/eye.dat" > /dev/null
cp "$here/eye.dpl" "$out"

status=0
run() {
  python3 "$here/build_test.py" "$build" "$1" "$here/$2.cpp" "$out/$2"
  echo "== $2"
  timeout 60 "$out/$2" "$out" 2> "$out/$2.log" || status=1
}
run qucs/qucs-s test_eye
run qucs/qucs-s test_eye_dialog
run qucs-transcalc/qucs-strans test_twistedpair
echo "Images and logs: $out"
exit $status
