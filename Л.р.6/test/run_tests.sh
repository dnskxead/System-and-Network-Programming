#!/bin/bash
# Тестовий стенд сніфера під Wine (Linux): офлайн-аналіз pcap, порівняння з tcpdump, live-перехоплення
# raw-сокетом ICMP (Wine не підтримує SOCK_RAW/IPPROTO_IP та SIO_RCVALL, тому для live-перевірки
# використано діагностичні ключі --raw-proto 1 --no-rcvall; потрібен root для raw-сокетів Linux).
# Автор: Грицай Д.В.
HERE="$(cd "$(dirname "$0")" && pwd)"; LAB="$(dirname "$HERE")"
OUT="$LAB/report/logs"; mkdir -p "$OUT"
ln -sfn "$LAB" /tmp/claude-1000/lab6
export LC_ALL=uk_UA.utf8 WINEDEBUG=-all WINEPREFIX=${WINEPREFIX:-/tmp/claude-1000/wpfx4}
EXE='Z:\tmp\claude-1000\lab6\bin\Sniffer.exe'; PC='Z:\tmp\claude-1000\lab6\pcap'
cd /tmp
wine "$EXE" --help > "$OUT/help.txt" 2>&1
wine "$EXE" --pcap "$PC\\crafted.pcap" --hex 16 > "$OUT/pcap_crafted.txt" 2>&1
wine "$EXE" --pcap "$PC\\real_capture.pcap" --hex 24 > "$OUT/pcap_real.txt" 2>&1
wine "$EXE" --pcap "$PC\\real_capture.pcap" --proto tcp --quiet > "$OUT/pcap_real_quiet.txt" 2>&1
wine "$EXE" --pcap "$PC\\real_capture.pcap" --proto udp > "$OUT/pcap_real_udp.txt" 2>&1
wine "$EXE" --pcap "$PC\\crafted.pcap" --proto arp > "$OUT/pcap_crafted_arp.txt" 2>&1
wine "$EXE" --pcap "$PC\\nonexistent.pcap" > "$OUT/error_nofile.txt" 2>&1
wine "$EXE" --iface 192.168.68.59 --seconds 1 > "$OUT/error_live_noraw.txt" 2>&1     # IPPROTO_IP у Wine не підтримується - обробка помилки

# порівняння зі сторонньою програмою (tcpdump): кількості пакетів за протоколами та прапорами
{
  echo "=== tcpdump -nn -r real_capture.pcap (еталон) ==="
  T=$(tcpdump -nn -r "$LAB/pcap/real_capture.pcap" 2>/dev/null)
  Q=$(tcpdump -nn -q -r "$LAB/pcap/real_capture.pcap" 2>/dev/null)
  echo "Усього пакетів : $(echo "$T" | wc -l)"
  echo "ICMP           : $(echo "$Q" | grep -c ICMP)"
  echo "UDP            : $(echo "$Q" | grep -c 'UDP,')"
  echo "TCP            : $(echo "$Q" | grep -c ' tcp ')"
  echo "TCP з SYN      : $(echo "$T" | grep -c 'Flags \[S')"
  echo "TCP з FIN      : $(echo "$T" | grep -c 'Flags \[F')"
  echo "TCP з RST      : $(echo "$T" | grep -c 'Flags \[R')"
  echo
  echo "=== Sniffer (статистика) ==="
  grep -E "Пакетів|IPv4: TCP|TCP-прапорці" "$OUT/pcap_real_quiet.txt"
} > "$OUT/compare_tcpdump.txt"
tcpdump -nn -e -v -r "$LAB/pcap/crafted.pcap" > "$OUT/tcpdump_crafted.txt" 2>&1

# live-перехоплення raw-сокетом ICMP (з root-префіксом Wine) під час ping
B="$LAB/bin/Sniffer.exe"
sudo -n mkdir -p /root/wpfx_root
sudo -n env HOME=/root WINEPREFIX=/root/wpfx_root LC_ALL=uk_UA.utf8 WINEDEBUG=-all timeout 60 wine "$B" --list > "$OUT/list_interfaces.txt" 2>&1
GW=$(ip route | awk '/default/ {print $3; exit}'); IP=$(ip -4 route get 8.8.8.8 | awk '{for(i=1;i<NF;i++) if($i=="src") print $(i+1)}')
( sudo -n env HOME=/root WINEPREFIX=/root/wpfx_root LC_ALL=uk_UA.utf8 WINEDEBUG=-all timeout 60 wine "$B" --iface "$IP" --raw-proto 1 --no-rcvall --seconds 12 --count 8 --hex 16 --save 'Z:\tmp\claude-1000\lab6\pcap\live_icmp.pcap' > "$OUT/live_icmp.txt" 2>&1 & )
sleep 7; ping -c 4 -W 2 8.8.8.8 >/dev/null 2>&1; ping -c 2 -W 2 "$GW" >/dev/null 2>&1; sleep 9
sudo -n chown "$USER:$USER" "$LAB/pcap/live_icmp.pcap" 2>/dev/null
echo done
