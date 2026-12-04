/*
 * Файл:        netutil.c
 * Призначення: реалізація роботи з інтерфейсами та відновлення MAC-адрес.
 * Автор:       Грицай Д.В.
 */
#include "netutil.h"
#include <ws2tcpip.h>
#include <iphlpapi.h>

void FormatIp(unsigned int uIpNet, char *szBuf, int cbBuf) {
  const unsigned char *lpb = (const unsigned char *)&uIpNet;
  snprintf(szBuf, (size_t)cbBuf, "%u.%u.%u.%u", lpb[0], lpb[1], lpb[2], lpb[3]);
}

void FormatMac(const unsigned char *lpbMac, char *szBuf, int cbBuf) {
  snprintf(szBuf, (size_t)cbBuf, "%02X:%02X:%02X:%02X:%02X:%02X", lpbMac[0], lpbMac[1], lpbMac[2], lpbMac[3], lpbMac[4], lpbMac[5]);
}

/* Кроки 2 завдання: gethostname + gethostbyname -> список IPv4-адрес комп'ютера */
int ListLocalIps(unsigned int *lpuIps, int nMax) {
  char szHost[256];
  struct hostent *lpHost;
  int  iAddr, nCount = 0;
  if (gethostname(szHost, sizeof(szHost)) == SOCKET_ERROR) return 0;
  lpHost = gethostbyname(szHost);
  if (!lpHost || lpHost->h_addrtype != AF_INET) return 0;
  for (iAddr = 0; lpHost->h_addr_list[iAddr] && nCount < nMax; iAddr++) {
    memcpy(&lpuIps[nCount++], lpHost->h_addr_list[iAddr], 4);
  }
  return nCount;
}

int ListAdapters(ADAPTER *lpAdapters, int nMax) {
  ULONG ulSize = 0;
  IP_ADAPTER_INFO *lpInfo, *lpCur;
  int nCount = 0;
  if (GetAdaptersInfo(NULL, &ulSize) != ERROR_BUFFER_OVERFLOW) return 0;
  lpInfo = (IP_ADAPTER_INFO *)malloc(ulSize);
  if (!lpInfo) return 0;
  if (GetAdaptersInfo(lpInfo, &ulSize) == NO_ERROR) {
    for (lpCur = lpInfo; lpCur && nCount < nMax; lpCur = lpCur->Next) {
      IP_ADDR_STRING *lpAddr;
      for (lpAddr = &lpCur->IpAddressList; lpAddr && nCount < nMax; lpAddr = lpAddr->Next) {
        ADAPTER *lpA = &lpAdapters[nCount];
        unsigned int uIp = inet_addr(lpAddr->IpAddress.String);
        if (uIp == 0 || uIp == INADDR_NONE) continue;
        memset(lpA, 0, sizeof(*lpA));
        snprintf(lpA->szName, sizeof(lpA->szName), "%s", lpCur->AdapterName);
        snprintf(lpA->szDesc, sizeof(lpA->szDesc), "%s", lpCur->Description);
        memcpy(lpA->abMac, lpCur->Address, 6);
        lpA->uIp = uIp;
        lpA->uMask = inet_addr(lpAddr->IpMask.String);
        lpA->uGateway = inet_addr(lpCur->GatewayList.IpAddress.String);
        if (lpA->uGateway == INADDR_NONE) lpA->uGateway = 0;
        nCount++;
      }
    }
  }
  free(lpInfo);
  return nCount;
}

/* Пошук MAC за IP в ARP-кеші (GetIpNetTable) */
static int LookupArp(unsigned int uIpNet, unsigned char *lpbMac) {
  ULONG ulSize = 0;
  MIB_IPNETTABLE *lpTable;
  DWORD i;
  int nFound = 0;
  if (GetIpNetTable(NULL, &ulSize, FALSE) != ERROR_INSUFFICIENT_BUFFER) return 0;
  lpTable = (MIB_IPNETTABLE *)malloc(ulSize);
  if (!lpTable) return 0;
  if (GetIpNetTable(lpTable, &ulSize, FALSE) == NO_ERROR) {
    for (i = 0; i < lpTable->dwNumEntries; i++) {
      if (lpTable->table[i].dwAddr == uIpNet && lpTable->table[i].dwPhysAddrLen == 6 &&
          (lpTable->table[i].dwType == 3 || lpTable->table[i].dwType == 4)) {
        memcpy(lpbMac, lpTable->table[i].bPhysAddr, 6);
        nFound = 1;
        break;
      }
    }
  }
  free(lpTable);
  return nFound;
}

int ResolveMac(unsigned int uIpNet, unsigned char *lpbMac, char *szHow, int cbHow) {
  ADAPTER aAdapters[16];
  int     nAdapters = ListAdapters(aAdapters, 16), i;
  const unsigned char *lpbIp = (const unsigned char *)&uIpNet;
  if (uIpNet == 0xFFFFFFFFu) {
    memset(lpbMac, 0xFF, 6);
    snprintf(szHow, (size_t)cbHow, "широкомовна адреса");
    return 1;
  }
  if (lpbIp[0] >= 224 && lpbIp[0] <= 239) {                   /* multicast: 01:00:5E + молодші 23 біти IP */
    lpbMac[0] = 0x01; lpbMac[1] = 0x00; lpbMac[2] = 0x5E;
    lpbMac[3] = lpbIp[1] & 0x7F; lpbMac[4] = lpbIp[2]; lpbMac[5] = lpbIp[3];
    snprintf(szHow, (size_t)cbHow, "multicast 01:00:5E");
    return 1;
  }
  for (i = 0; i < nAdapters; i++) {                           /* адреса цього комп'ютера */
    if (aAdapters[i].uIp == uIpNet) {
      memcpy(lpbMac, aAdapters[i].abMac, 6);
      snprintf(szHow, (size_t)cbHow, "адаптер");
      return 1;
    }
  }
  for (i = 0; i < nAdapters; i++) {                           /* вузол локальної підмережі -> ARP-кеш */
    if (aAdapters[i].uMask && (uIpNet & aAdapters[i].uMask) == (aAdapters[i].uIp & aAdapters[i].uMask)) {
      if (LookupArp(uIpNet, lpbMac)) { snprintf(szHow, (size_t)cbHow, "ARP-кеш"); return 1; }
      return 0;
    }
  }
  for (i = 0; i < nAdapters; i++) {                           /* зовнішня адреса -> MAC шлюзу */
    if (aAdapters[i].uGateway && LookupArp(aAdapters[i].uGateway, lpbMac)) {
      snprintf(szHow, (size_t)cbHow, "MAC шлюзу");
      return 1;
    }
  }
  return 0;
}

/* Кінець файлу netutil.c */
