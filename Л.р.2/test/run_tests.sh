#!/bin/bash
# Тестовий стенд для lab.cmd під Wine (Linux): готує каталоги, запускає сценарії A (усе гаразд)
# і B (немає вчорашнього архіву, недоступні IP, великий log). Заглушки з test/shims
# підставляються на початок PATH, бо у Wine немає PowerShell, forfiles і справжнього shutdown.
# Автор: Грицай Д.В.
export WINEDEBUG=-all WINEPREFIX=${WINEPREFIX:-/tmp/claude-1000/wpfx}
HERE="$(cd "$(dirname "$0")" && pwd)"
LAB="$(dirname "$HERE")"
SB=/tmp/claude-1000/lab2sb
OUT="${OUT:-$LAB/report/logs}"
mkdir -p "$OUT"
YEST=$(date -d yesterday +%Y%m%d)

prepare() {   # $1 = A|B
  rm -rf "$SB"; mkdir -p "$SB/baza" "$SB/archive" "$SB/shims"
  # Wine читає батч-файл як OEM CP866, і пише в ньому ж; тому тестова копія перекодовується в CP866
  # (літера "і", якої немає в CP866, тимчасово позначається символом ў і відновлюється в журналах);
  # рядок chcp 65001 прибирається (на справжньому Windows використовується UTF-8 + chcp 65001)
  # (режим ENC=shot - для знімків екрана: "і" заміняється візуально ідентичною латинською "i")
  grep -v '^chcp 65001' "$LAB/lab.cmd" | { case "${ENC:-cp866}" in cp866) sed 's/і/ў/g; s/І/Ў/g; s/ґ/г/g';; shot) sed 's/і/i/g; s/І/I/g; s/ґ/г/g';; *) cat;; esac; } | iconv -f utf8 -t cp866 > "$SB/lab.cmd"; cp "$HERE"/shims/*.exe "$SB/shims/"
  printf 'text 1\n' > "$SB/baza/doc1.txt"; printf 'report\n' > "$SB/baza/report.docx"
  printf 'notes\n' > "$SB/baza/notes.txt"; printf 'x\n' > "$SB/baza/x.tmp"
  printf 'x\n' > "$SB/baza/A.TMP";  printf 't\n' > "$SB/baza/temp1.dat"; printf 't\n' > "$SB/baza/Temp_old.txt"
  printf 'z\n' > "$SB/archive/old1.zip"; printf 'z\n' > "$SB/archive/old2.zip"; printf 'z\n' > "$SB/archive/recent.zip"
  touch -d "45 days ago" "$SB/archive/old1.zip"; touch -d "60 days ago" "$SB/archive/old2.zip"
  touch -d "5 days ago" "$SB/archive/recent.zip"
  if [ "$1" = A ]; then
    printf 'z\n' > "$SB/archive/${YEST}-120000.zip"
    printf '# adresy\n127.0.0.1\n127.0.0.1\n' > "$SB/ipon.txt"
  else
    printf '# adresy\n127.0.0.1\n192.0.2.1\n192.0.2.77\n' > "$SB/ipon.txt"
  fi
  cat > "$SB/run.cmd" <<EOF
@echo off
set "PATH=Z:\\tmp\\claude-1000\\lab2sb\\shims;%PATH%"
set "szSmtpServer=smtp.test.local"
cd /d Z:\\tmp\\claude-1000\\lab2sb
call lab.cmd %*
EOF
  sed -i 's/$/\r/' "$SB/run.cmd"
}

run() {       # $1 = A|B ; $2.. = аргументи lab.cmd
  local tag=$1; shift
  prepare "$tag"
  ( cd "$SB/shims" && wine victim.exe >/dev/null 2>&1 & ) ; sleep 3
  ( cd "$SB" && wine cmd /c run.cmd "$@" > "$OUT/lab2_${tag}_console.txt" 2>&1 )
  iconv -f cp1251 -t utf8 -c "$SB"/*.log | sed 's/ў/і/g; s/Ў/І/g' > "$OUT/lab2_${tag}.log" 2>/dev/null
  iconv -f cp1251 -t utf8 -c "$OUT/lab2_${tag}_console.txt" | sed 's/ў/і/g; s/Ў/І/g' > "$OUT/c.tmp" && mv "$OUT/c.tmp" "$OUT/lab2_${tag}_console.txt"
  ls "$SB" "$SB/archive" > "$OUT/lab2_${tag}_files.txt"
  iconv -f cp1251 -t utf8 -c "$SB/mail_outbox.txt" 2>/dev/null | sed 's/ў/і/g; s/Ў/І/g' > "$OUT/lab2_${tag}_mail.txt"
  cp "$SB/shutdown_calls.txt" "$OUT/lab2_${tag}_shutdown.txt" 2>/dev/null
  cp "$SB"/systeminfo-*.txt "$OUT/lab2_${tag}_systeminfo.txt" 2>/dev/null
}

case "$1" in
  prep) prepare "$2" ;;
  A) run A lab.log 'Z:\tmp\claude-1000\lab2sb\baza' victim.exe 'Z:\tmp\claude-1000\lab2sb\archive' 127.0.0.1 500 ;;
  B) run B lab.log 'Z:\tmp\claude-1000\lab2sb\baza' absent.exe 'Z:\tmp\claude-1000\lab2sb\archive' 192.0.2.1 1 ;;
  *) echo "usage: run_tests.sh A|B" ;;
esac
