# Лабораторна робота №6 — мережевий сніфер (WinAPI, Winsock2, C)

Збірка (MinGW-w64): `cd Sniffer && make` → `bin/Sniffer.exe`.

| Команда | Що виконує |
|---------|-----------|
| `Sniffer [--iface IP] [--count N] [--seconds N] [--proto tcp|udp|icmp|arp] [--hex N] [--log файл] [--save файл.pcap]` | live-перехоплення: WSAStartup → socket(AF_INET, SOCK_RAW, IPPROTO_IP) → bind → ioctlsocket(SIO_RCVALL) → recv (потрібні права адміністратора) |
| `Sniffer --list` | інтерфейси та IP-адреси |
| `Sniffer --pcap файл.pcap` | офлайн-аналіз файлу libpcap (повні Ethernet-кадри) |
| `--raw-proto N`, `--no-rcvall` | діагностика середовищ без підтримки IPPROTO_IP / SIO_RCVALL (Wine) |

Розбираються Ethernet, ARP, IPv4 (IHL, TTL, довжини, контрольна сума), ICMP, TCP (9 прапорців), UDP.
Звіт: `ГрицайДенис_СМП_ЛР_6.pdf` / `.docx`; приклади захоплень — `pcap/`; журнали — `report/logs/`.
Перевірено під Wine 10: live-цикл — на raw-сокеті ICMP, розбір — на реальному захопленні tcpdump (збіг із tcpdump) та 24 штучних пакетах.
