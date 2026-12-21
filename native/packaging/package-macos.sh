#!/usr/bin/env bash
set -euo pipefail
ROOT="$PWD"
STAGE="$ROOT/package-stage"
OUT="$ROOT/package-out"
VERIFY="$ROOT/package-verify"
mkdir -p "$STAGE" "$OUT" "$VERIFY"
ditto native-build/PrompterEngineLab.app "$STAGE/PrompterEngineLab.app"
APP="$STAGE/PrompterEngineLab.app"
EXE="$APP/Contents/MacOS/PrompterEngineLab"
macdeployqt "$APP" -verbose=2 -codesign=-
for d in tls networkinformation sqldrivers multimedia position geoservices; do
  if [[ -d "$APP/Contents/PlugIns/$d" ]]; then rm -rf "$APP/Contents/PlugIns/$d"; fi
done
codesign --force --deep --sign - "$APP"
codesign --verify --deep --strict --verbose=2 "$APP"
test "$(lipo -archs "$EXE")" = arm64
vtool -show-build "$EXE"
while IFS= read -r -d '' f; do
  if file "$f" | grep -q 'Mach-O'; then
    lipo -archs "$f" | grep -qw arm64
    otool -arch arm64 -L "$f" | awk '$0 ~ /^[[:space:]]/ && $1 ~ /^\// && $1 !~ /^\/usr\/lib\// && $1 !~ /^\/System\/Library\// {print; bad=1} END {exit bad}'
    otool -arch arm64 -l "$f" | awk '/cmd LC_RPATH/{r=1;next} r&&/path /{if($2 ~ /^\// && $2 !~ /^\/usr\/lib/ && $2 !~ /^\/System\/Library/){print;bad=1}r=0} END{exit bad}'
  fi
done < <(find "$APP" -type f -print0)
cp native/packaging/{README_TEST.txt,THIRD_PARTY_NOTICES.txt} "$STAGE/"
ditto qt-notices "$STAGE/QT_NOTICES"
python3 native/packaging/package_checks.py manifest "$STAGE" mac-arm64 "$GITHUB_SHA"
python3 native/packaging/package_checks.py verify "$STAGE"
ZIP="$OUT/StudioPrompter-EngineLab-0.5.80-mac-arm64.zip"
ditto -c -k "$STAGE" "$ZIP"
ditto -x -k "$ZIP" "$VERIFY"
python3 native/packaging/package_checks.py verify "$VERIFY"
codesign --verify --deep --strict --verbose=2 "$VERIFY/PrompterEngineLab.app"
(cd "$OUT"; shasum -a 256 "$(basename "$ZIP")" > "$(basename "$ZIP").sha256"; shasum -a 256 -c "$(basename "$ZIP").sha256")
cat "$ZIP.sha256"
cd "$VERIFY"
env -i HOME="$HOME" PATH=/usr/bin:/bin TMPDIR="$TMPDIR" QT_QUICK_BACKEND=software ./PrompterEngineLab.app/Contents/MacOS/PrompterEngineLab --integration "$OUT/integration-report.txt" &
pid=$!
( sleep 240; kill "$pid" 2>/dev/null || true ) &
watchdog=$!
set +e
wait "$pid"
rc=$?
kill "$watchdog" 2>/dev/null
wait "$watchdog" 2>/dev/null
set -e
cat "$OUT/integration-report.txt"
test "$rc" = 0
grep -q "^INTEGRATION_PASS checks=" "$OUT/integration-report.txt"
grep -q "^UI_SETTINGS_INLINE_PASS keys=1 conflict=1 navigation=1 discard=1 presets=1 refresh=1 diagnostics=1$" "$OUT/integration-report.txt"
grep -q "^UI_FORMAT_BUTTONS_PASS checkable=7 icons=5$" "$OUT/integration-report.txt"
grep -q "^UI_COLOR_PICKER_PASS drag=1 favorite_drop=1 invalid_outside=1 " "$OUT/integration-report.txt"
grep -q "^FORMAT_KEYS_PASS custom=1 migration=1 selection=1 whole=1 scope=1 toolbar=1$" "$OUT/integration-report.txt"
grep -q "^SPEED_STEPS_PASS increments=1 persistence=1 old_table=1 output_scope=1 active_zero=1$" "$OUT/integration-report.txt"
echo PACKAGE_INTEGRATION_PASS

for scale in 1.25 1.5; do
  env -i HOME="$HOME" PATH=/usr/bin:/bin TMPDIR="$TMPDIR" QT_QUICK_BACKEND=software QT_SCALE_FACTOR="$scale" ./PrompterEngineLab.app/Contents/MacOS/PrompterEngineLab --ui-dpi-probe "$OUT/dpi-$scale.txt" &
  pid=$!
  ( sleep 60; kill "$pid" 2>/dev/null || true ) &
  watchdog=$!
  set +e
  wait "$pid"
  rc=$?
  kill "$watchdog" 2>/dev/null
  wait "$watchdog" 2>/dev/null
  set -e
  echo "UI_DPI_PROCESS scale=$scale exit=$rc"
  if [[ -f "$OUT/dpi-$scale.txt" ]]; then cat "$OUT/dpi-$scale.txt"; fi
  test "$rc" = 0
  grep -q '^UI_DPI_PASS$' "$OUT/dpi-$scale.txt"
done
echo PACKAGE_DPI_PASS
