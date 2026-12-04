#!/bin/bash
# Тестовий стенд RegTool під Wine (власний реєстр Wine): готує тестові дані (автозавантаження, TaskCache),
# виконує пп.4-9 завдання та зберігає результати в report/logs. Автор: Грицай Д.В.
export LC_ALL=uk_UA.utf8 WINEDEBUG=-all WINEPREFIX=${WINEPREFIX:-/tmp/claude-1000/wpfx4}
HERE="$(cd "$(dirname "$0")" && pwd)"; LAB="$(dirname "$HERE")"
EXE="$LAB/bin/RegTool.exe"; OUT="$LAB/report/logs"; REG="$LAB/reg"
mkdir -p "$OUT"; cd /tmp
winepath_w() { echo "Z:${1//\//\\}"; }
R() { wine "$EXE" "$@"; }

# 0. тестові дані: записи автозавантаження та синтетичний TaskCache (у Wine немає Task Scheduler)
wine reg import "$(winepath_w "$HERE/startup_fixture.reg")" > "$OUT/fixture_import.txt" 2>&1
wine reg import "$(winepath_w "$HERE/taskcache_fixture.reg")" >> "$OUT/fixture_import.txt" 2>&1
wine reg delete 'HKCU\Software\Microsoft\Windows\CurrentVersion\Run' /v MyAutoStartApp /f >/dev/null 2>&1
R --demo-clean >/dev/null 2>&1

R --startup-demo        > "$OUT/startup_demo.txt" 2>&1
R --tasks               > "$OUT/tasks.txt" 2>&1
R --demo                > "$OUT/demo.txt" 2>&1
R --export 'HKCU\Software\LabRegistry' "$(winepath_w "$REG")\\demo_export.reg"      > "$OUT/export_own.txt" 2>&1
R --export-cmd 'HKCU\Software\LabRegistry' "$(winepath_w "$REG")\\demo_export_regexe.reg" > "$OUT/export_cmd.txt" 2>&1
R --export 'HKCU\Software\Microsoft\Windows\CurrentVersion\Run' "$(winepath_w "$REG")\\run_export.reg" > "$OUT/export_run.txt" 2>&1
R --import "$(winepath_w "$REG")\\regedit_demo_import.reg" > "$OUT/import_demo.txt" 2>&1
R --query 'HKCU\Software\LabRegistry' > "$OUT/query_lab.txt" 2>&1
if cmp -s "$REG/demo_export.reg" "$REG/demo_export_regexe.reg"; then echo 'cmp: файли demo_export.reg (власна генерація) та demo_export_regexe.reg (reg.exe) ІДЕНТИЧНІ' > "$OUT/export_compare.txt"; else echo 'cmp: файли відрізняються' > "$OUT/export_compare.txt"; fi

# п.9: асоціація .ttt
R --import "$(winepath_w "$REG")\\assoc_ttt.reg"    > "$OUT/assoc_import.txt" 2>&1
{ R --query 'HKCR\.ttt'; R --query 'HKCR\tttfile\shell\open\command'; } > "$OUT/assoc_query.txt" 2>&1
R --search MyAutoStart HKCU > "$OUT/search.txt" 2>&1
R --search tttfile HKCR\\.ttt > "$OUT/search2.txt" 2>&1
echo done
