/*
 * Файл:        proto.c
 * Призначення: ручний розбір заголовків Ethernet, ARP, IPv4, ICMP, TCP, UDP та виведення пакета у
 *              зручному форматі; контрольна сума IPv4; статистика.
 * Автор:       Грицай Д.В.
 */
#include "proto.h"
#include "netutil.h"
#include <ws2tcpip.h>

unsigned short IpChecksum(const unsigned char *lpb, int cb) {
  unsigned long ulSum = 0;
  int i;
  for (i = 0; i + 1 < cb; i += 2) ulSum += (unsigned long)((lpb[i] << 8) | lpb[i + 1]);
  if (cb & 1) ulSum += (unsigned long)(lpb[cb - 1] << 8);
  while (ulSum >> 16) ulSum = (ulSum & 0xFFFF) + (ulSum >> 16);
  return (unsigned short)(~ulSum & 0xFFFF);
}

static const char *EtherTypeName(unsigned short wType) {
  switch (wType) {
    case ETH_IPV4: return "IPv4";
    case ETH_ARP:  return "ARP";
    case ETH_IPV6: return "IPv6";
    case ETH_VLAN: return "VLAN 802.1Q";
    default:       return "інший";
  }
}

static const char *ProtoName(unsigned char bProto) {
  switch (bProto) {
    case 1:  return "ICMP";
    case 2:  return "IGMP";
    case 6:  return "TCP";
    case 17: return "UDP";
    case 41: return "IPv6-in-IPv4";
    case 47: return "GRE";
    case 50: return "ESP";
    default: return "інший";
  }
}

static const char *IcmpTypeName(unsigned char bType, unsigned char bCode) {
  switch (bType) {
    case 0:  return "Echo Reply";
    case 3:  return bCode == 0 ? "Destination Unreachable: Network" : bCode == 1 ? "Destination Unreachable: Host" : bCode == 3 ? "Destination Unreachable: Port" : "Destination Unreachable";
    case 4:  return "Source Quench";
    case 5:  return "Redirect";
    case 8:  return "Echo Request";
    case 11: return bCode == 0 ? "Time Exceeded: TTL" : "Time Exceeded";
    case 12: return "Parameter Problem";
    case 13: return "Timestamp Request";
    case 14: return "Timestamp Reply";
    default: return "інший";
  }
}

static const char *WellKnownPort(unsigned short wPort) {
  switch (wPort) {
    case 20: case 21: return "FTP";   case 22: return "SSH";    case 23: return "Telnet";
    case 25: return "SMTP";           case 53: return "DNS";    case 67: case 68: return "DHCP";
    case 80: return "HTTP";           case 110: return "POP3";  case 123: return "NTP";
    case 137: case 138: case 139: return "NetBIOS";
    case 143: return "IMAP";          case 443: return "HTTPS";  case 445: return "SMB";
    case 1900: return "SSDP";         case 5353: return "mDNS";  case 3389: return "RDP";
    default: return NULL;
  }
}

static void PortText(unsigned short wPort, char *szBuf, int cbBuf) {
  const char *szName = WellKnownPort(wPort);
  if (szName) snprintf(szBuf, (size_t)cbBuf, "%u(%s)", wPort, szName);
  else        snprintf(szBuf, (size_t)cbBuf, "%u", wPort);
}

static void PrintHex(const unsigned char *lpb, int cb, int nMax) {
  int i, nShow = cb < nMax ? cb : nMax;
  if (nShow <= 0) return;
  Out("[DATA] перші %d з %d байт корисного навантаження:\n", nShow, cb);
  for (i = 0; i < nShow; i += 16) {
    char szHex[64] = "", szAsc[20] = "";
    int  k;
    for (k = 0; k < 16 && i + k < nShow; k++) {
      char szB[8];
      snprintf(szB, sizeof(szB), "%02X ", lpb[i + k]);
      strcat(szHex, szB);
      szAsc[k] = (lpb[i + k] >= 32 && lpb[i + k] < 127) ? (char)lpb[i + k] : '.';
    }
    szAsc[k] = 0;
    Out("       %04X  %-48s %s\n", i, szHex, szAsc);
  }
}

static void PrintTcp(const unsigned char *lpb, int cb, STATS *lpStats, const VIEWOPTS *lpView) {
  const struct tcp_header *lpTcp = (const struct tcp_header *)lpb;
  unsigned short wOffFlags, wFlags;
  int  nHdr;
  char szFlags[64] = "", szSrc[32], szDst[32];
  if (cb < (int)sizeof(struct tcp_header)) { Out("[TCP] заголовок обрізано (%d байт)\n", cb); lpStats->ullTruncated++; return; }
  wOffFlags = ntohs(lpTcp->offset_flags);
  nHdr = ((wOffFlags >> 12) & 0x0F) * 4;                        /* Data Offset (4 біти) */
  wFlags = wOffFlags & 0x01FF;                                  /* 9 прапорців NS CWR ECE URG ACK PSH RST SYN FIN */
  if (wFlags & 0x002) strcat(szFlags, "SYN ");
  if (wFlags & 0x010) strcat(szFlags, "ACK ");
  if (wFlags & 0x001) strcat(szFlags, "FIN ");
  if (wFlags & 0x004) strcat(szFlags, "RST ");
  if (wFlags & 0x008) strcat(szFlags, "PSH ");
  if (wFlags & 0x020) strcat(szFlags, "URG ");
  if (wFlags & 0x040) strcat(szFlags, "ECE ");
  if (wFlags & 0x080) strcat(szFlags, "CWR ");
  if (wFlags & 0x100) strcat(szFlags, "NS ");
  if (szFlags[0] == 0) strcpy(szFlags, "(немає) ");
  szFlags[strlen(szFlags) - 1] = 0;
  if (wFlags & 0x002) lpStats->ullSyn++;
  if (wFlags & 0x001) lpStats->ullFin++;
  if (wFlags & 0x004) lpStats->ullRst++;
  PortText(ntohs(lpTcp->src_port), szSrc, sizeof(szSrc));
  PortText(ntohs(lpTcp->dst_port), szDst, sizeof(szDst));
  Out("[TCP] %s -> %s  FLAGS=%s  SEQ=%lu  ACK=%lu  WIN=%u  HDR=%d\n", szSrc, szDst, szFlags,
      (unsigned long)ntohl(lpTcp->seq), (unsigned long)ntohl(lpTcp->ack), ntohs(lpTcp->window), nHdr);
  if (nHdr >= 20 && nHdr <= cb && lpView->nHexBytes > 0) PrintHex(lpb + nHdr, cb - nHdr, lpView->nHexBytes);
}

static void PrintUdp(const unsigned char *lpb, int cb, STATS *lpStats, const VIEWOPTS *lpView) {
  const struct udp_header *lpUdp = (const struct udp_header *)lpb;
  char szSrc[32], szDst[32];
  if (cb < (int)sizeof(struct udp_header)) { Out("[UDP] заголовок обрізано (%d байт)\n", cb); lpStats->ullTruncated++; return; }
  PortText(ntohs(lpUdp->src_port), szSrc, sizeof(szSrc));
  PortText(ntohs(lpUdp->dst_port), szDst, sizeof(szDst));
  Out("[UDP] %s -> %s  LENGTH=%u  CHECKSUM=0x%04X\n", szSrc, szDst, ntohs(lpUdp->length), ntohs(lpUdp->checksum));
  if (cb > 8 && lpView->nHexBytes > 0) PrintHex(lpb + 8, cb - 8, lpView->nHexBytes);
}

static void PrintIcmp(const unsigned char *lpb, int cb, STATS *lpStats) {
  const struct icmp_header *lpIcmp = (const struct icmp_header *)lpb;
  if (cb < (int)sizeof(struct icmp_header)) { Out("[ICMP] заголовок обрізано\n"); lpStats->ullTruncated++; return; }
  Out("[ICMP] TYPE=%u (%s)  CODE=%u", lpIcmp->type, IcmpTypeName(lpIcmp->type, lpIcmp->code), lpIcmp->code);
  if (lpIcmp->type == 0 || lpIcmp->type == 8) Out("  ID=%u  SEQ=%u", ntohs(lpIcmp->id), ntohs(lpIcmp->seq));
  Out("\n");
}

static void PrintArp(const unsigned char *lpb, int cb, STATS *lpStats) {
  const struct arp_header *lpArp = (const struct arp_header *)lpb;
  char szSm[24], szTm[24], szSi[20], szTi[20];
  if (cb < (int)sizeof(struct arp_header)) { Out("[ARP] пакет обрізано\n"); lpStats->ullTruncated++; return; }
  FormatMac(lpArp->sender_mac, szSm, sizeof(szSm));
  FormatMac(lpArp->target_mac, szTm, sizeof(szTm));
  snprintf(szSi, sizeof(szSi), "%u.%u.%u.%u", lpArp->sender_ip[0], lpArp->sender_ip[1], lpArp->sender_ip[2], lpArp->sender_ip[3]);
  snprintf(szTi, sizeof(szTi), "%u.%u.%u.%u", lpArp->target_ip[0], lpArp->target_ip[1], lpArp->target_ip[2], lpArp->target_ip[3]);
  if (ntohs(lpArp->opcode) == 1) Out("[ARP] REQUEST: хто має %s? Повідомити %s (%s)\n", szTi, szSi, szSm);
  else if (ntohs(lpArp->opcode) == 2) Out("[ARP] REPLY: %s має MAC %s (відповідь для %s / %s)\n", szSi, szSm, szTi, szTm);
  else Out("[ARP] OPCODE=%u  SENDER=%s/%s  TARGET=%s/%s\n", ntohs(lpArp->opcode), szSm, szSi, szTm, szTi);
}

/* IPv4-пакет (від IP-заголовка); lpbEth - Ethernet-заголовок або NULL */
static void PrintIpv4(const unsigned char *lpb, int cb, STATS *lpStats, const VIEWOPTS *lpView, int nPrint) {
  const struct ip_header *lpIp = (const struct ip_header *)lpb;
  unsigned char bIhl;
  int  nHdr, nTotal, nPayload;
  unsigned short wFlagsOff, wCsum;
  char szSrc[20], szDst[20], szFl[24] = "";
  if (cb < (int)sizeof(struct ip_header)) { Out("[IP] заголовок обрізано (%d байт)\n", cb); lpStats->ullTruncated++; return; }
  bIhl = lpIp->ihl_version & 0x0F;                              /* IHL: молодші 4 біти */
  nHdr = bIhl * 4;
  nTotal = ntohs(lpIp->total_length);
  if (nHdr < 20 || nHdr > cb) { Out("[IP] некоректна довжина заголовка IHL=%u\n", bIhl); lpStats->ullTruncated++; return; }
  wFlagsOff = ntohs(lpIp->flags_offset);
  wCsum = IpChecksum(lpb, nHdr);
  if (wCsum != 0) lpStats->ullBadCsum++;
  if (wFlagsOff & 0x4000) strcat(szFl, "DF ");
  if (wFlagsOff & 0x2000) strcat(szFl, "MF ");
  if (szFl[0]) szFl[strlen(szFl) - 1] = 0; else strcpy(szFl, "-");
  FormatIp(lpIp->src, szSrc, sizeof(szSrc));
  FormatIp(lpIp->dst, szDst, sizeof(szDst));
  switch (lpIp->protocol) {
    case 6: lpStats->ullTcp++; break; case 17: lpStats->ullUdp++; break; case 1: lpStats->ullIcmp++; break; default: lpStats->ullOtherIp++; break;
  }
  nPayload = (nTotal < cb ? nTotal : cb) - nHdr;
  if (nPayload < 0) nPayload = 0;
  if (!nPrint) return;
  Out("[IP] SRC=%s  DST=%s  TTL=%u  HDR=%d  TOTAL=%d  PROTO=%s(%u)  ID=%u  FLAGS=%s  OFFSET=%u  CSUM=%s\n", szSrc, szDst, lpIp->ttl, nHdr, nTotal,
      ProtoName(lpIp->protocol), lpIp->protocol, ntohs(lpIp->id), szFl, (wFlagsOff & 0x1FFF) * 8, wCsum == 0 ? "ok" : "ПОМИЛКА");
  if ((wFlagsOff & 0x1FFF) != 0) { Out("[IP] це не перший фрагмент: заголовок транспортного рівня відсутній\n"); return; }
  switch (lpIp->protocol) {
    case 6:  PrintTcp(lpb + nHdr, nPayload, lpStats, lpView); break;
    case 17: PrintUdp(lpb + nHdr, nPayload, lpStats, lpView); break;
    case 1:  PrintIcmp(lpb + nHdr, nPayload, lpStats); break;
    default: break;
  }
}

static int MatchesFilter(const unsigned char *lpbIp, int cb, int nHasEthArp, const VIEWOPTS *lpView) {
  if (lpView->nFilterProto == 0) return 1;
  if (lpView->nFilterProto == -1) return nHasEthArp;
  return !nHasEthArp && cb >= 20 && lpbIp[9] == lpView->nFilterProto;
}

int ProcessPacket(const unsigned char *lpbBuf, int cbLen, int nHasEth, unsigned long long ullSeq,
                   const char *szStamp, const VIEWOPTS *lpView, STATS *lpStats) {
  const unsigned char *lpbIp = lpbBuf;
  int  cbIp = cbLen, nArp = 0, nIpv6 = 0, nPrint;
  unsigned short wType = ETH_IPV4;
  char szSm[24], szDm[24], szHowS[32] = "", szHowD[32] = "";
  const struct eth_header *lpEth = NULL;

  lpStats->ullPackets++;
  lpStats->ullBytes += (unsigned long long)cbLen;
  if (nHasEth) {
    if (cbLen < (int)sizeof(struct eth_header)) { lpStats->ullTruncated++; return 0; }
    lpEth = (const struct eth_header *)lpbBuf;
    wType = ntohs(lpEth->type);
    lpbIp = lpbBuf + sizeof(struct eth_header);
    cbIp = cbLen - (int)sizeof(struct eth_header);
    if (wType == ETH_VLAN && cbIp >= 4) { wType = (unsigned short)((lpbIp[2] << 8) | lpbIp[3]); lpbIp += 4; cbIp -= 4; }
    nArp = (wType == ETH_ARP);
    nIpv6 = (wType == ETH_IPV6);
    if (nArp) lpStats->ullArp++; else if (nIpv6) lpStats->ullIpv6++; else if (wType == ETH_IPV4) lpStats->ullIpv4++; else lpStats->ullOtherEth++;
  } else {
    lpStats->ullIpv4++;
  }
  nPrint = !lpView->nQuiet && MatchesFilter(lpbIp, cbIp, nArp, lpView);
  if (!nPrint) {                                                /* пакет не показується, але враховується в статистиці */
    if (!nArp && !nIpv6 && wType == ETH_IPV4) { g_nMute = 1; PrintIpv4(lpbIp, cbIp, lpStats, lpView, 1); g_nMute = 0; }
    return 0;
  }
  Out("#%llu  %s  довжина=%d байт\n", ullSeq, szStamp, cbLen);
  if (nHasEth) {
    FormatMac(lpEth->dst, szDm, sizeof(szDm));
    FormatMac(lpEth->src, szSm, sizeof(szSm));
    Out("[ETHER] SRC=%s  DST=%s  TYPE=0x%04X (%s)\n", szSm, szDm, wType, EtherTypeName(wType));
  } else if (lpView->nResolveMac && cbIp >= 20) {
    const struct ip_header *lpIp = (const struct ip_header *)lpbIp;
    unsigned char abS[6], abD[6];
    int nS = ResolveMac(lpIp->src, abS, szHowS, sizeof(szHowS)), nD = ResolveMac(lpIp->dst, abD, szHowD, sizeof(szHowD));
    if (nS) FormatMac(abS, szSm, sizeof(szSm)); else strcpy(szSm, "??:??:??:??:??:??");
    if (nD) FormatMac(abD, szDm, sizeof(szDm)); else strcpy(szDm, "??:??:??:??:??:??");
    Out("[ETHER*] SRC=%s (%s)  DST=%s (%s)  TYPE=0x0800 (IPv4)\n",
        szSm, nS ? szHowS : "невідомо", szDm, nD ? szHowD : "невідомо");
  } else {
    Out("[ETHER] недоступний: raw-сокет Windows повертає пакет, що починається з IP-заголовка\n");
  }
  if (nArp) PrintArp(lpbIp, cbIp, lpStats);
  else if (nIpv6) {
    if (cbIp >= 40) {
      char szA[INET6_ADDRSTRLEN], szB[INET6_ADDRSTRLEN];
      struct in6_addr a6;
      memcpy(&a6, lpbIp + 8, 16);  inet_ntop(AF_INET6, &a6, szA, sizeof(szA));
      memcpy(&a6, lpbIp + 24, 16); inet_ntop(AF_INET6, &a6, szB, sizeof(szB));
      Out("[IPv6] SRC=%s  DST=%s  NEXT=%u (%s)  HOPLIMIT=%u  PAYLOAD=%u  (розбір IPv6 не виконується)\n", szA, szB, lpbIp[6], ProtoName(lpbIp[6]), lpbIp[7], (lpbIp[4] << 8) | lpbIp[5]);
    }
  } else if (wType == ETH_IPV4) PrintIpv4(lpbIp, cbIp, lpStats, lpView, 1);
  else Out("[ETHER] тип 0x%04X не розбирається\n", wType);
  Out("---------------------------------------------------------\n");
  return 1;
}

void PrintStats(const STATS *lpStats, double dSeconds) {
  Out("\n=============== СТАТИСТИКА ===============\n");
  Out("Пакетів: %llu, байт: %llu, тривалість: %.2f с", lpStats->ullPackets, lpStats->ullBytes, dSeconds);
  if (dSeconds > 0.001) Out(" (%.1f пакетів/с, %.1f КБ/с)", (double)lpStats->ullPackets / dSeconds, (double)lpStats->ullBytes / 1024.0 / dSeconds);
  Out("\nEthernet: IPv4 %llu, ARP %llu, IPv6 %llu, інші %llu\n", lpStats->ullIpv4, lpStats->ullArp, lpStats->ullIpv6, lpStats->ullOtherEth);
  Out("IPv4: TCP %llu, UDP %llu, ICMP %llu, інші %llu\n", lpStats->ullTcp, lpStats->ullUdp, lpStats->ullIcmp, lpStats->ullOtherIp);
  Out("TCP-прапорці: SYN %llu, FIN %llu, RST %llu\n", lpStats->ullSyn, lpStats->ullFin, lpStats->ullRst);
  Out("Помилкових контрольних сум IP: %llu, обрізаних пакетів: %llu\n", lpStats->ullBadCsum, lpStats->ullTruncated);
}

/* Кінець файлу proto.c */
