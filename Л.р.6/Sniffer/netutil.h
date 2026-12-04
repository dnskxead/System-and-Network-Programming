/*
 * Файл:        netutil.h
 * Призначення: відомості про мережеві інтерфейси (gethostname/gethostbyname, GetAdaptersInfo) та
 *              відновлення MAC-адрес для live-режиму (адаптер, ARP-кеш, multicast).
 * Автор:       Грицай Д.В.
 */
#ifndef SNIFFER_NETUTIL_H
#define SNIFFER_NETUTIL_H

#include "utils.h"

typedef struct {
  char          szName[260];       /* ім'я адаптера                       */
  char          szDesc[132];       /* опис                                */
  unsigned char abMac[6];          /* MAC-адреса                          */
  unsigned int  uIp;               /* IPv4-адреса (мережевий порядок)     */
  unsigned int  uMask;             /* маска підмережі                     */
  unsigned int  uGateway;          /* шлюз за замовчуванням               */
} ADAPTER;

int  ListLocalIps(unsigned int *lpuIps, int nMax);               /* gethostname + gethostbyname           */
int  ListAdapters(ADAPTER *lpAdapters, int nMax);                /* GetAdaptersInfo                       */
void FormatIp(unsigned int uIpNet, char *szBuf, int cbBuf);      /* "192.168.0.10"                        */
void FormatMac(const unsigned char *lpbMac, char *szBuf, int cbBuf);   /* "AA:BB:CC:DD:EE:FF"            */
/* MAC для IP: 1 - відновлено (szHow пояснює джерело), 0 - невідомо */
int  ResolveMac(unsigned int uIpNet, unsigned char *lpbMac, char *szHow, int cbHow);

#endif /* SNIFFER_NETUTIL_H */
/* Кінець файлу netutil.h */
