#!/bin/sh
# usage: run_tests.sh BUILD_DIR
# BUILD_DIR: Ninja build of Qucs-S with all patches, targets: qucs-s,
# qucs-strans, qucs-scompdesign, qucs-sfilter, qucs-scrosssection,
# qucs-sinstruments and qucsator_rf
set -e
build=$(cd "$1" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
export QT_QPA_PLATFORM=offscreen

compile() { # target test
  python3 "$here/build_test.py" "$build" "$1" "$here/$2.cpp" "$out/$2.exe" \
    > "$out/$2.build" 2>&1 || cat "$out/$2.build"
}
run() { # test
  mkdir -p "$out/$1"
  (cd "$out/$1" && HOME="$out/$1" timeout 100 "$out/$1.exe" "${2:-$out/$1}" \
    > "$out/$1.txt" 2> "$out/$1.log" && touch "$out/$1.ok") || true
}

compile qucs/qucs-s test_eye &
compile qucs/qucs-s test_eye_dialog &
compile qucs/qucs-s paste_schematics &
compile qucs-transcalc/qucs-strans test_twistedpair &
wait
compile qucs-transcalc/qucs-strans test_more_lines &
compile qucs-compdesign/qucs-scompdesign test_components &
compile qucs-filter/qucs-sfilter test_filters &
compile qucs-crosssection/qucs-scrosssection test_crosssection &
wait
compile qucs-instruments/qucs-sinstruments test_instruments &
wait

for t in test_eye test_eye_dialog; do
  mkdir -p "$out/$t"
  python3 "$here/generate_eye_data.py" "$out/$t/eye.dat" > /dev/null
  cp "$here/eye.dpl" "$out/$t"
done
run test_eye &
run test_eye_dialog &
run test_twistedpair &
run test_more_lines &
run test_components &
run test_filters &
wait
run test_crosssection &
run test_instruments &
run paste_schematics "$out/test_filters"
if python3 "$here/check_filters.py" "$out/test_filters" "$build/qucs/qucs-s" \
    "$build/qucsator_rf/src/qucsator_rf" -v > "$out/check_filters.txt" 2>&1; then
  touch "$out/check_filters.ok"
fi
wait
if python3 "$here/check_crosssection.py" "$out/test_crosssection" \
    "$build/qucsator_rf/src/qucsator_rf" > "$out/check_crosssection.txt" 2>&1
then
  touch "$out/check_crosssection.ok"
fi

status=0
for t in test_eye test_eye_dialog test_twistedpair test_more_lines \
    test_components test_filters paste_schematics check_filters \
    test_crosssection check_crosssection test_instruments; do
  echo "== $t: $(tail -n 1 "$out/$t.txt" 2> /dev/null)"
  grep FAIL "$out/$t.txt" || true
  [ -f "$out/$t.ok" ] || status=1
done
echo "Results and images: $out"
exit $status
