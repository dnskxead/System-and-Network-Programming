/*
 * Файл:        main.c
 * Призначення: консольний мережевий сніфер (лабораторна робота №6): розбір аргументів та запуск
 *              live-перехоплення (raw-сокет, режим promiscuous) або аналізу .pcap-файлу.
 * Автор:       Грицай Д.В.
 */
#include "capture.h"
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>

static void Usage(void) {
  Out("Sniffer - мережевий сніфер на WinAPI та Winsock2\n\n"
      "  Sniffer [--iface IP | --index N] [--count N] [--seconds N] [--proto tcp|udp|icmp|arp] [--hex N] [--log файл] [--save файл.pcap] [--quiet]\n"
      "          live-перехоплення raw-сокетом (потрібні права адміністратора)\n"
      "          діагностика: --raw-proto N (протокол сокета, за замовчуванням 0 = IPPROTO_IP), --no-rcvall (без SIO_RCVALL)\n"
      "  Sniffer --list                     показати інтерфейси та IP-адреси\n"
      "  Sniffer --pcap файл.pcap [--count N] [--proto ...] [--hex N] [--log файл] [--quiet]\n"
      "          офлайн-аналіз файлу libpcap з Ethernet-кадрами (з Wireshark/tcpdump)\n");
}

int main(void) {
  int    nArgc = 0;
  char **lpszArgv;
  WCHAR **lpwszArgv = CommandLineToArgvW(GetCommandLineW(), &nArgc);
  VIEWOPTS view;
  LIVEOPTS live;
  const char *szPcap = NULL;
  int  nList = 0, i;
  unsigned long long ullCount = 0;

  if (!lpwszArgv) return 1;
  lpszArgv = (char **)calloc((size_t)nArgc + 1, sizeof(char *));        /* аргументи в UTF-8 (кирилиця в шляхах) */
  for (i = 0; i < nArgc; i++) {
    int cb = WideCharToMultiByte(CP_UTF8, 0, lpwszArgv[i], -1, NULL, 0, NULL, NULL);
    lpszArgv[i] = (char *)malloc((size_t)cb);
    WideCharToMultiByte(CP_UTF8, 0, lpwszArgv[i], -1, lpszArgv[i], cb, NULL, NULL);
  }
  memset(&view, 0, sizeof(view));
  memset(&live, 0, sizeof(live));
  live.nIfaceIndex = -1;
  view.nResolveMac = 1;
  SetConsoleCtrlHandler(CtrlHandler, TRUE);
  for (i = 1; i < nArgc; i++) {
    if (!strcmp(lpszArgv[i], "--help") || !strcmp(lpszArgv[i], "-h")) { Usage(); return 0; }
    else if (!strcmp(lpszArgv[i], "--list")) nList = 1;
    else if (!strcmp(lpszArgv[i], "--iface") && i + 1 < nArgc) live.szIfaceIp = lpszArgv[++i];
    else if (!strcmp(lpszArgv[i], "--index") && i + 1 < nArgc) live.nIfaceIndex = atoi(lpszArgv[++i]);
    else if (!strcmp(lpszArgv[i], "--count") && i + 1 < nArgc) ullCount = (unsigned long long)_atoi64(lpszArgv[++i]);
    else if (!strcmp(lpszArgv[i], "--seconds") && i + 1 < nArgc) live.nSeconds = atoi(lpszArgv[++i]);
    else if (!strcmp(lpszArgv[i], "--hex") && i + 1 < nArgc) view.nHexBytes = atoi(lpszArgv[++i]);
    else if (!strcmp(lpszArgv[i], "--save") && i + 1 < nArgc) live.szSavePcap = lpszArgv[++i];
    else if (!strcmp(lpszArgv[i], "--pcap") && i + 1 < nArgc) szPcap = lpszArgv[++i];
    else if (!strcmp(lpszArgv[i], "--raw-proto") && i + 1 < nArgc) live.nRawProto = atoi(lpszArgv[++i]);
    else if (!strcmp(lpszArgv[i], "--no-rcvall")) live.nNoRcvAll = 1;
    else if (!strcmp(lpszArgv[i], "--quiet")) view.nQuiet = 1;
    else if (!strcmp(lpszArgv[i], "--log") && i + 1 < nArgc) {
      g_fLog = OpenUtf8(lpszArgv[++i], "wb");
      if (!g_fLog) Out("Увага: log-файл не створено\n");
    }
    else if (!strcmp(lpszArgv[i], "--proto") && i + 1 < nArgc) {
      const char *szP = lpszArgv[++i];
      view.nFilterProto = !strcmp(szP, "tcp") ? 6 : !strcmp(szP, "udp") ? 17 : !strcmp(szP, "icmp") ? 1 : !strcmp(szP, "arp") ? -1 : 0;
    }
    else { Out("Невідомий параметр: %s\n\n", lpszArgv[i]); Usage(); return 1; }
  }
  live.ullCount = ullCount;
  if (nList) return ListInterfaces();
  if (szPcap) return RunPcapFile(szPcap, ullCount, &view);
  return RunLiveCapture(&live, &view);
}

/* Кінець файлу main.c */
