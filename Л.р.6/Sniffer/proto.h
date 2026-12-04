/*
 * Файл:        proto.h
 * Призначення: структури заголовків мережевих протоколів (Ethernet II, ARP, IPv4, ICMP, TCP, UDP),
 *              описані вручну (вирівнювання 1 байт), статистика та функції розбору й виведення пакетів.
 * Автор:       Грицай Д.В.
 */
#ifndef SNIFFER_PROTO_H
#define SNIFFER_PROTO_H

#include "utils.h"

#define ETH_IPV4  0x0800
#define ETH_ARP   0x0806
#define ETH_IPV6  0x86DD
#define ETH_VLAN  0x8100

#define IPPROTO_ICMP_N 1
#define IPPROTO_TCP_N  6
#define IPPROTO_UDP_N  17

#pragma pack(push, 1)
struct eth_header {                  /* Ethernet II: 14 байт */
  unsigned char  dst[6];
  unsigned char  src[6];
  unsigned short type;
};
struct arp_header {                  /* ARP для Ethernet/IPv4: 28 байт */
  unsigned short hw_type, proto_type;
  unsigned char  hw_len, proto_len;
  unsigned short opcode;
  unsigned char  sender_mac[6];
  unsigned char  sender_ip[4];
  unsigned char  target_mac[6];
  unsigned char  target_ip[4];
};
struct ip_header {                   /* IPv4: 20 байт без опцій */
  unsigned char  ihl_version;
  unsigned char  tos;
  unsigned short total_length;
  unsigned short id;
  unsigned short flags_offset;
  unsigned char  ttl;
  unsigned char  protocol;
  unsigned short checksum;
  unsigned int   src;
  unsigned int   dst;
};
struct icmp_header {                 /* ICMP: 8 байт */
  unsigned char  type;
  unsigned char  code;
  unsigned short checksum;
  unsigned short id;
  unsigned short seq;
};
struct tcp_header {                  /* TCP: 20 байт без опцій */
  unsigned short src_port;
  unsigned short dst_port;
  unsigned int   seq;
  unsigned int   ack;
  unsigned short offset_flags;
  unsigned short window;
  unsigned short checksum;
  unsigned short urgent_ptr;
};
struct udp_header {                  /* UDP: 8 байт */
  unsigned short src_port;
  unsigned short dst_port;
  unsigned short length;
  unsigned short checksum;
};
#pragma pack(pop)

/* Параметри відображення та фільтр */
typedef struct {
  int nHexBytes;                     /* скільки байтів корисного навантаження показувати (0 - не показувати) */
  int nFilterProto;                  /* 0 - усі; 1 - ICMP; 6 - TCP; 17 - UDP; -1 - лише ARP                   */
  int nResolveMac;                   /* 1 - для live-режиму відновлювати MAC (адаптер/ARP-кеш)               */
  int nQuiet;                        /* 1 - не виводити пакети, лише статистику                              */
} VIEWOPTS;

/* Статистика */
typedef struct {
  unsigned long long ullPackets, ullBytes;
  unsigned long long ullArp, ullIpv4, ullIpv6, ullOtherEth;
  unsigned long long ullTcp, ullUdp, ullIcmp, ullOtherIp;
  unsigned long long ullSyn, ullFin, ullRst, ullBadCsum, ullTruncated;
} STATS;

/* Розбір і виведення одного пакета. nHasEth = 1 - буфер починається з Ethernet-заголовка,
   0 - з IPv4-заголовка (raw-сокет Windows). nSeq - порядковий номер, szStamp - час.
   Повертає 1, якщо пакет виведено (пройшов фільтр), інакше 0. */
int  ProcessPacket(const unsigned char *lpbBuf, int cbLen, int nHasEth, unsigned long long ullSeq,
                   const char *szStamp, const VIEWOPTS *lpView, STATS *lpStats);
void PrintStats(const STATS *lpStats, double dSeconds);
unsigned short IpChecksum(const unsigned char *lpb, int cb);   /* контрольна сума IPv4-заголовка */

#endif /* SNIFFER_PROTO_H */
/* Кінець файлу proto.h */
