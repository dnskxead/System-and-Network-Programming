#!/bin/bash
# Тестовий стенд DiskInfo під Wine (Linux): повний звіт, тест швидкості, SMART та відстеження змін
# у каталозі (дві реалізації) із відтворенням подій: створення, зміна, перейменування, видалення.
# Автор: Грицай Д.В.
export LC_ALL=uk_UA.utf8 WINEDEBUG=-all WINEPREFIX=${WINEPREFIX:-/tmp/claude-1000/wpfx}
HERE="$(cd "$(dirname "$0")" && pwd)"; LAB="$(dirname "$HERE")"
EXE="$LAB/bin/DiskInfo.exe"; OUT="$LAB/report/logs"; W=/tmp/claude-1000/lab3w
mkdir -p "$OUT"; rm -rf "$W"; mkdir -p "$W/watched"; cd "$W"

wine "$EXE" > "$OUT/report.txt" 2>&1
wine "$EXE" --bench "Z:\\tmp\\claude-1000\\lab3w" --size 64 > "$OUT/bench.txt" 2>&1
wine "$EXE" --smart > "$OUT/smart.txt" 2>&1

events() {   # дії у спостережуваному каталозі (виконуються з Linux, щоб викликати сповіщення Wine)
  sleep 4
  echo "hello" > watched/report.txt;            sleep 1.5
  echo "more data" >> watched/report.txt;       sleep 1.5
  mkdir watched/photos;                         sleep 1.5
  mv watched/report.txt watched/report_v2.txt;  sleep 1.5
  head -c 200000 /dev/urandom > watched/big.bin; sleep 1.5
  chmod 444 watched/big.bin;                    sleep 1.5
  touch watched/report_v2.txt;                  sleep 1.5
  rm watched/report_v2.txt;                     sleep 1.5
  rmdir watched/photos;                         sleep 1.5
  rm watched/big.bin
}

WD='Z:\tmp\claude-1000\lab3w\watched'
events & wine "$EXE" --watch "$WD" --seconds 22 --log 'Z:\tmp\claude-1000\lab3w\watch_notify.log' > "$OUT/watch_notify_console.txt" 2>&1; wait
cp "$W/watch_notify.log" "$OUT/watch_notify.log"
rm -rf "$W/watched"; mkdir "$W/watched"
events & wine "$EXE" --watch "$WD" --seconds 22 --rdcw --log 'Z:\tmp\claude-1000\lab3w\watch_rdcw.log' > "$OUT/watch_rdcw_console.txt" 2>&1; wait
cp "$W/watch_rdcw.log" "$OUT/watch_rdcw.log"
wine "$EXE" --watch 'Z:\nonexistent' --seconds 1 > "$OUT/watch_error.txt" 2>&1
echo done
