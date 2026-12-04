/*
 * Файл:        capture.h
 * Призначення: джерела пакетів: live-перехоплення raw-сокетом (Winsock2, SIO_RCVALL) та читання
 *              файлу libpcap (.pcap) з Ethernet-кадрами для офлайн-аналізу.
 * Автор:       Грицай Д.В.
 */
#ifndef SNIFFER_CAPTURE_H
#define SNIFFER_CAPTURE_H

#include "proto.h"

typedef struct {
  const char *szIfaceIp;        /* IP інтерфейсу (NULL - перший не-loopback)  */
  int         nIfaceIndex;      /* номер адреси зі списку (--index), -1 - не задано */
  unsigned long long ullCount;  /* зупинитись після N пакетів (0 - без обмеження) */
  int         nSeconds;         /* тривалість у секундах (0 - до Ctrl+C)       */
  int         nRawProto;        /* протокол сокета: 0 = IPPROTO_IP (за завданням); інакше напр. 1 = ICMP (діагностика) */
  int         nNoRcvAll;        /* 1 - не викликати ioctlsocket(SIO_RCVALL) (діагностика для середовищ без підтримки) */
  const char *szSavePcap;       /* зберегти захоплені пакети в .pcap (LINKTYPE_RAW) */
} LIVEOPTS;

int  ListInterfaces(void);                                                       /* вивести інтерфейси */
int  RunLiveCapture(const LIVEOPTS *lpLive, const VIEWOPTS *lpView);            /* пп.1-8 завдання    */
int  RunPcapFile(const char *szFile, unsigned long long ullCount, const VIEWOPTS *lpView);

#endif /* SNIFFER_CAPTURE_H */
/* Кінець файлу capture.h */
