/*
 * Файл:        capture.c
 * Призначення: live-перехоплення: WSAStartup -> gethostname/gethostbyname -> socket(AF_INET, SOCK_RAW,
 *              IPPROTO_IP) -> bind -> ioctlsocket(SIO_RCVALL) -> цикл recv -> closesocket -> WSACleanup;
 *              а також читання файлів .pcap (Ethernet, Linux cooked, raw IP, BSD loopback).
 * Автор:       Грицай Д.В.
 */
#include "capture.h"
#include "netutil.h"
#include <ws2tcpip.h>
#include <time.h>

#ifndef SIO_RCVALL
#define SIO_RCVALL _WSAIOW(IOC_VENDOR, 1)      /* код керування для режиму "прийом усіх пакетів" (mstcpip.h) */
#endif
#define RCVALL_OFF 0
#define RCVALL_ON  1

static void ExplainWsaError(int nErr) {
  Out("Код помилки Winsock: %d\n", nErr);
  switch (nErr) {
    case WSAEACCES:         Out("  WSAEACCES: немає прав - для raw-сокетів потрібен запуск від імені адміністратора.\n"); break;
    case WSAEPROTONOSUPPORT:
    case WSAESOCKTNOSUPPORT:Out("  Тип сокета/протокол не підтримується в цьому середовищі.\n"); break;
    case WSAEOPNOTSUPP:     Out("  WSAEOPNOTSUPP: режим SIO_RCVALL не підтримується цим адаптером/драйвером.\n"); break;
    case WSAEINVAL:         Out("  WSAEINVAL: некоректний параметр (сокет не прив'язано до інтерфейсу?).\n"); break;
    case WSAEADDRNOTAVAIL:  Out("  WSAEADDRNOTAVAIL: IP-адреса не належить жодному інтерфейсу.\n"); break;
    case WSAENETDOWN:       Out("  WSAENETDOWN: мережа недоступна.\n"); break;
    default: break;
  }
}

int ListInterfaces(void) {
  WSADATA wsa;
  unsigned int auIps[16];
  ADAPTER aAdapters[16];
  int nIps, nAd, i;
  char szIp[20], szMac[20], szMask[20], szGw[20];
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) { Out("WSAStartup: помилка\n"); return 1; }
  Out("WSAStartup: Winsock %d.%d (найвища підтримувана %d.%d), опис: %s\n", LOBYTE(wsa.wVersion), HIBYTE(wsa.wVersion), LOBYTE(wsa.wHighVersion), HIBYTE(wsa.wHighVersion), wsa.szDescription);
  nIps = ListLocalIps(auIps, 16);
  Out("\nIPv4-адреси комп'ютера (gethostname + gethostbyname): %d\n", nIps);
  for (i = 0; i < nIps; i++) { FormatIp(auIps[i], szIp, sizeof(szIp)); Out("  [%d] %s\n", i, szIp); }
  nAd = ListAdapters(aAdapters, 16);
  Out("\nМережеві адаптери (GetAdaptersInfo): %d\n", nAd);
  for (i = 0; i < nAd; i++) {
    FormatIp(aAdapters[i].uIp, szIp, sizeof(szIp)); FormatIp(aAdapters[i].uMask, szMask, sizeof(szMask));
    FormatIp(aAdapters[i].uGateway, szGw, sizeof(szGw)); FormatMac(aAdapters[i].abMac, szMac, sizeof(szMac));
    Out("  %s  MAC=%s  маска=%s  шлюз=%s  (%s)\n", szIp, szMac, szMask, aAdapters[i].uGateway ? szGw : "-", aAdapters[i].szDesc);
  }
  WSACleanup();
  return 0;
}

/* ---------- запис .pcap (LINKTYPE_RAW = 101: пакет починається з IP-заголовка) ---------- */
static FILE *OpenPcapWrite(const char *szFile) {
  unsigned char abHdr[24] = { 0xD4, 0xC3, 0xB2, 0xA1, 2, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF, 0, 0, 101, 0, 0, 0 };
  FILE *f = OpenUtf8(szFile, "wb");
  if (f) fwrite(abHdr, 1, sizeof(abHdr), f);
  return f;
}

static void WritePcapRecord(FILE *f, const unsigned char *lpb, int cb) {
  unsigned int auRec[4];
  FILETIME ft;
  ULARGE_INTEGER u;
  unsigned long long ullUnix;
  GetSystemTimeAsFileTime(&ft);
  u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
  ullUnix = (u.QuadPart - 116444736000000000ULL) / 10;          /* мкс від 1970 */
  auRec[0] = (unsigned int)(ullUnix / 1000000ULL); auRec[1] = (unsigned int)(ullUnix % 1000000ULL);
  auRec[2] = (unsigned int)cb; auRec[3] = (unsigned int)cb;
  fwrite(auRec, 4, 4, f);
  fwrite(lpb, 1, (size_t)cb, f);
}

/* ---------- live-режим ---------- */
int RunLiveCapture(const LIVEOPTS *lpLive, const VIEWOPTS *lpView) {
  WSADATA wsa;
  SOCKET  sock;
  struct sockaddr_in addr;
  unsigned int auIps[16];
  unsigned int uIface = 0;
  int   nIps, i, nRes, nErr;
  DWORD dwFlag, dwTimeout = 500, dwDummy = 0;
  static unsigned char abBuf[65536];
  unsigned long long ullSeq = 0, ullShown = 0;
  STATS stats;
  DWORD dwStart;
  FILE *fPcap = NULL;
  char szIp[20], szStamp[32];

  memset(&stats, 0, sizeof(stats));
  Out("=== Мережевий сніфер (raw-сокет, SIO_RCVALL) ===\n");
  /* Крок 1: WSAStartup */
  nRes = WSAStartup(MAKEWORD(2, 2), &wsa);
  if (nRes != 0) { Out("WSAStartup помилка %d\n", nRes); return 1; }
  Out("WSAStartup: Winsock %d.%d\n", LOBYTE(wsa.wVersion), HIBYTE(wsa.wVersion));

  /* Крок 2: локальна IP-адреса */
  nIps = ListLocalIps(auIps, 16);
  if (lpLive->szIfaceIp) {
    uIface = inet_addr(lpLive->szIfaceIp);
    if (uIface == INADDR_NONE) { Out("Некоректна IP-адреса інтерфейсу: %s\n", lpLive->szIfaceIp); WSACleanup(); return 1; }
  } else if (lpLive->nIfaceIndex >= 0 && lpLive->nIfaceIndex < nIps) {
    uIface = auIps[lpLive->nIfaceIndex];
  } else {
    for (i = 0; i < nIps; i++) if ((auIps[i] & 0xFF) != 127) { uIface = auIps[i]; break; }
    if (!uIface && nIps > 0) uIface = auIps[0];
  }
  if (!uIface) { Out("Не вдалося визначити IP-адресу інтерфейсу (gethostbyname)\n"); WSACleanup(); return 1; }
  FormatIp(uIface, szIp, sizeof(szIp));
  Out("Знайдено адрес: %d; вибрано інтерфейс %s\n", nIps, szIp);

  /* Крок 3: сирий сокет */
  sock = socket(AF_INET, SOCK_RAW, lpLive->nRawProto);
  if (sock == INVALID_SOCKET) {
    nErr = WSAGetLastError();
    Out("socket(AF_INET, SOCK_RAW, %d): помилка\n", lpLive->nRawProto);
    ExplainWsaError(nErr);
    WSACleanup();
    return 1;
  }
  Out("socket(AF_INET, SOCK_RAW, %d%s): сирий сокет створено\n", lpLive->nRawProto, lpLive->nRawProto == 0 ? " = IPPROTO_IP" : "");

  /* Крок 4: bind до локального інтерфейсу */
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = uIface;
  addr.sin_port = 0;
  if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
    nErr = WSAGetLastError();
    Out("bind(%s): помилка\n", szIp);
    ExplainWsaError(nErr);
    closesocket(sock); WSACleanup();
    return 1;
  }
  Out("bind: сокет прив'язано до %s\n", szIp);

  /* Крок 5: promiscuous mode - ioctlsocket(SIO_RCVALL) */
  dwFlag = RCVALL_ON;
  if (lpLive->nNoRcvAll) {
    Out("ioctlsocket(SIO_RCVALL) пропущено (--no-rcvall): приймаються лише пакети, адресовані сокету\n");
  } else if (ioctlsocket(sock, SIO_RCVALL, &dwFlag) == SOCKET_ERROR) {
    nErr = WSAGetLastError();
    Out("ioctlsocket(SIO_RCVALL): помилка\n");
    ExplainWsaError(nErr);
    closesocket(sock); WSACleanup();
    return 1;
  }
  if (!lpLive->nNoRcvAll) Out("ioctlsocket(SIO_RCVALL, RCVALL_ON): режим прийому всіх пакетів увімкнено\n");
  setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&dwTimeout, sizeof(dwTimeout));   /* таймаут recv - щоб реагувати на Ctrl+C */
  if (lpLive->szSavePcap) {
    fPcap = OpenPcapWrite(lpLive->szSavePcap);
    if (!fPcap) Out("Увага: не вдалося створити %s\n", lpLive->szSavePcap);
    else Out("Пакети зберігаються у %s (LINKTYPE_RAW)\n", lpLive->szSavePcap);
  }
  Out("Примітка: raw-сокет Windows повертає пакет, що починається з IP-заголовка, без Ethernet-кадру;\n"
      "         рядок [ETHER*] - MAC-адреси відновлені (адаптер, ARP-кеш, MAC шлюзу, multicast).\n");
  Out("Перехоплення розпочато (Ctrl+C - зупинити)...\n\n");

  /* Крок 6-7: цикл прийому та виведення */
  dwStart = GetTickCount();
  while (!g_lStop) {
    int cb;
    if (lpLive->nSeconds > 0 && (GetTickCount() - dwStart) >= (DWORD)lpLive->nSeconds * 1000) break;
    cb = recv(sock, (char *)abBuf, sizeof(abBuf), 0);
    if (cb == SOCKET_ERROR) {
      nErr = WSAGetLastError();
      if (nErr == WSAETIMEDOUT || nErr == WSAEWOULDBLOCK) continue;
      if (nErr == WSAEMSGSIZE) continue;
      Out("recv: помилка %d\n", nErr);
      break;
    }
    if (cb <= 0) continue;
    ullSeq++;
    StampNow(szStamp, sizeof(szStamp));
    if (fPcap) WritePcapRecord(fPcap, abBuf, cb);
    ullShown += (unsigned long long)ProcessPacket(abBuf, cb, 0, ullSeq, szStamp, lpView, &stats);
    if (lpLive->ullCount && (lpView->nFilterProto ? ullShown : ullSeq) >= lpLive->ullCount) break;
  }

  /* Крок 8: завершення */
  dwFlag = RCVALL_OFF;
  if (!lpLive->nNoRcvAll) ioctlsocket(sock, SIO_RCVALL, &dwFlag);   /* вимкнути режим прийому всіх пакетів */
  closesocket(sock);
  WSACleanup();
  if (fPcap) fclose(fPcap);
  PrintStats(&stats, (GetTickCount() - dwStart) / 1000.0);
  (void)dwDummy;
  return 0;
}

/* ---------- читання .pcap ---------- */
static unsigned int Rd32(const unsigned char *lpb, int nSwap) {
  return nSwap ? ((unsigned int)lpb[0] << 24) | ((unsigned int)lpb[1] << 16) | ((unsigned int)lpb[2] << 8) | lpb[3]
               : ((unsigned int)lpb[3] << 24) | ((unsigned int)lpb[2] << 16) | ((unsigned int)lpb[1] << 8) | lpb[0];
}

int RunPcapFile(const char *szFile, unsigned long long ullCount, const VIEWOPTS *lpView) {
  FILE *f = OpenUtf8(szFile, "rb");
  unsigned char abHdr[24], abRec[16];
  static unsigned char abBuf[262144];
  unsigned int uMagic, uLink;
  int  nSwap, nNano;
  unsigned long long ullSeq = 0, ullShown = 0;
  STATS stats;
  double dFirst = -1, dLast = 0;
  if (!f) { Out("Не вдалося відкрити файл \"%s\"\n", szFile); return 1; }
  if (fread(abHdr, 1, 24, f) != 24) { Out("Файл \"%s\" надто короткий\n", szFile); fclose(f); return 1; }
  uMagic = ((unsigned int)abHdr[0]) | ((unsigned int)abHdr[1] << 8) | ((unsigned int)abHdr[2] << 16) | ((unsigned int)abHdr[3] << 24);
  nNano = 0;
  if (uMagic == 0xA1B2C3D4u)      nSwap = 0;
  else if (uMagic == 0xD4C3B2A1u) nSwap = 1;
  else if (uMagic == 0xA1B23C4Du) { nSwap = 0; nNano = 1; }
  else if (uMagic == 0x4D3CB2A1u) { nSwap = 1; nNano = 1; }
  else { Out("Файл \"%s\" не є libpcap-файлом (magic 0x%08X)\n", szFile, uMagic); fclose(f); return 1; }
  uLink = Rd32(abHdr + 20, nSwap);
  Out("=== Аналіз файлу %s ===\nТип каналу (linktype): %u (%s)\n\n", szFile, uLink,
      uLink == 1 ? "Ethernet" : uLink == 101 ? "raw IP" : uLink == 113 ? "Linux cooked" : uLink == 0 ? "BSD loopback" : "інший");
  memset(&stats, 0, sizeof(stats));
  while (!g_lStop && fread(abRec, 1, 16, f) == 16) {
    unsigned int uSec = Rd32(abRec, nSwap), uFrac = Rd32(abRec + 4, nSwap), uIncl = Rd32(abRec + 8, nSwap);
    time_t tt = (time_t)uSec;
    struct tm *lpTm = localtime(&tt);
    char szStamp[40];
    int  nHasEth = (uLink == 1), nSkip = 0;
    double dTime = (double)uSec + (double)uFrac / (nNano ? 1e9 : 1e6);
    if (uIncl > sizeof(abBuf) || fread(abBuf, 1, uIncl, f) != uIncl) break;
    if (dFirst < 0) dFirst = dTime;
    dLast = dTime;
    snprintf(szStamp, sizeof(szStamp), "%02d:%02d:%02d.%03u", lpTm ? lpTm->tm_hour : 0, lpTm ? lpTm->tm_min : 0, lpTm ? lpTm->tm_sec : 0,
             (unsigned)(nNano ? uFrac / 1000000u : uFrac / 1000u));
    if (uLink == 113 && uIncl > 16) {                           /* Linux cooked: 16 байт, тип у байтах 14-15 */
      unsigned short wProto = (unsigned short)((abBuf[14] << 8) | abBuf[15]);
      if (wProto == ETH_IPV4) { nSkip = 16; nHasEth = 0; }
      else { static unsigned char abTmp[262144]; memset(abTmp, 0, 12); abTmp[12] = abBuf[14]; abTmp[13] = abBuf[15]; memcpy(abTmp + 14, abBuf + 16, uIncl - 16); memcpy(abBuf, abTmp, uIncl - 2); uIncl -= 2; nHasEth = 1; }
    } else if (uLink == 0 && uIncl > 4) { nSkip = 4; nHasEth = 0; }
    ullSeq++;
    ullShown += (unsigned long long)ProcessPacket(abBuf + nSkip, (int)uIncl - nSkip, nHasEth, ullSeq, szStamp, lpView, &stats);
    if (ullCount && (lpView->nFilterProto ? ullShown : ullSeq) >= ullCount) break;
  }
  fclose(f);
  PrintStats(&stats, dFirst < 0 ? 0 : dLast - dFirst);
  return 0;
}

/* Кінець файлу capture.c */
