/*
 * Файл:       shim_powershell.c
 * Призначення: ТЕСТОВА заглушка powershell.exe для запуску lab.cmd під Wine (де немає справжнього
 *             PowerShell). Емулює лише команди, які використовує скрипт: Get-Date -Format,
 *             Get-Date (...).AddDays(-1), Compress-Archive (ZIP без стиснення), Send-MailMessage
 *             (лист дописується у mail_outbox.txt). На справжньому Windows НЕ використовується.
 * Автор:      Грицай Д.В.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static unsigned long g_aulCrc[256];

static void InitCrc(void) {
  unsigned long ulC; int i, k;
  for (i = 0; i < 256; i++) {
    ulC = (unsigned long)i;
    for (k = 0; k < 8; k++) ulC = (ulC & 1) ? 0xEDB88320UL ^ (ulC >> 1) : ulC >> 1;
    g_aulCrc[i] = ulC;
  }
}

static unsigned long Crc(const unsigned char *lpb, size_t cb) {
  unsigned long ulC = 0xFFFFFFFFUL; size_t i;
  for (i = 0; i < cb; i++) ulC = g_aulCrc[(ulC ^ lpb[i]) & 0xFF] ^ (ulC >> 8);
  return ulC ^ 0xFFFFFFFFUL;
}

/* значення після ключа: key 'value' або key "value" або key=value */
static int nGetValue(const char *szCmd, const char *szKey, char *szOut, int cbOut) {
  const char *lp = strstr(szCmd, szKey);
  char chQuote;
  int n = 0;
  if (!lp) return 0;
  lp += strlen(szKey);
  while (*lp == ' ' || *lp == '=') lp++;
  chQuote = (*lp == '\'' || *lp == '"') ? *lp++ : 0;
  while (*lp && n < cbOut - 1 && ((chQuote && *lp != chQuote) || (!chQuote && *lp != ' ' && *lp != ';' && *lp != '}'))) {
    szOut[n++] = *lp++;
  }
  szOut[n] = 0;
  return 1;
}

static void FmtDate(time_t t, const char *szFmt) {
  struct tm *lpTm = localtime(&t);
  char szOut[128] = ""; const char *p = szFmt;
  while (*p) {
    if (!strncmp(p, "yyyy", 4)) { sprintf(szOut + strlen(szOut), "%04d", lpTm->tm_year + 1900); p += 4; }
    else if (!strncmp(p, "MM", 2)) { sprintf(szOut + strlen(szOut), "%02d", lpTm->tm_mon + 1); p += 2; }
    else if (!strncmp(p, "dd", 2)) { sprintf(szOut + strlen(szOut), "%02d", lpTm->tm_mday); p += 2; }
    else if (!strncmp(p, "HH", 2)) { sprintf(szOut + strlen(szOut), "%02d", lpTm->tm_hour); p += 2; }
    else if (!strncmp(p, "mm", 2)) { sprintf(szOut + strlen(szOut), "%02d", lpTm->tm_min); p += 2; }
    else if (!strncmp(p, "ss", 2)) { sprintf(szOut + strlen(szOut), "%02d", lpTm->tm_sec); p += 2; }
    else { szOut[strlen(szOut)] = *p++; }
  }
  printf("%s\n", szOut);
}

static int nZip(const char *szDir, const char *szZip) {
  WIN32_FIND_DATAA fd; char szPat[MAX_PATH], szFull[MAX_PATH];
  FILE *fZip; HANDLE hFind;
  struct { char szName[260]; unsigned long ulCrc, ulSize, ulOff; } aEnt[512];
  int nEnt = 0, i; unsigned long ulOff = 0, ulCdStart, ulCdSize;
  snprintf(szPat, sizeof(szPat), "%s\\*", szDir);
  hFind = FindFirstFileA(szPat, &fd);
  if (hFind == INVALID_HANDLE_VALUE) return 1;
  fZip = fopen(szZip, "wb");
  if (!fZip) return 1;
  do {
    FILE *f; unsigned char *lpb; unsigned long ulSz;
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
    snprintf(szFull, sizeof(szFull), "%s\\%s", szDir, fd.cFileName);
    f = fopen(szFull, "rb"); if (!f) continue;
    fseek(f, 0, SEEK_END); ulSz = (unsigned long)ftell(f); fseek(f, 0, SEEK_SET);
    lpb = (unsigned char *)malloc(ulSz ? ulSz : 1); fread(lpb, 1, ulSz, f); fclose(f);
    strcpy(aEnt[nEnt].szName, fd.cFileName); aEnt[nEnt].ulCrc = Crc(lpb, ulSz);
    aEnt[nEnt].ulSize = ulSz; aEnt[nEnt].ulOff = ulOff;
    {
      unsigned short wNl = (unsigned short)strlen(fd.cFileName);
      unsigned char h[30] = {0x50,0x4b,3,4, 20,0, 0,0, 0,0, 0,0, 0x21,0};
      memcpy(h + 14, &aEnt[nEnt].ulCrc, 4); memcpy(h + 18, &ulSz, 4); memcpy(h + 22, &ulSz, 4);
      memcpy(h + 26, &wNl, 2);
      fwrite(h, 1, 30, fZip); fwrite(fd.cFileName, 1, wNl, fZip); fwrite(lpb, 1, ulSz, fZip);
      ulOff += 30 + wNl + ulSz;
    }
    free(lpb); nEnt++;
  } while (FindNextFileA(hFind, &fd) && nEnt < 512);
  FindClose(hFind);
  if (nEnt == 0) { fclose(fZip); remove(szZip); return 1; }
  ulCdStart = ulOff;
  for (i = 0; i < nEnt; i++) {
    unsigned short wNl = (unsigned short)strlen(aEnt[i].szName);
    unsigned char h[46] = {0x50,0x4b,1,2, 20,0, 20,0, 0,0, 0,0, 0,0, 0x21,0};
    memcpy(h + 16, &aEnt[i].ulCrc, 4); memcpy(h + 20, &aEnt[i].ulSize, 4); memcpy(h + 24, &aEnt[i].ulSize, 4);
    memcpy(h + 28, &wNl, 2); memcpy(h + 42, &aEnt[i].ulOff, 4);
    fwrite(h, 1, 46, fZip); fwrite(aEnt[i].szName, 1, wNl, fZip); ulOff += 46 + wNl;
  }
  ulCdSize = ulOff - ulCdStart;
  {
    unsigned char e[22] = {0x50,0x4b,5,6}; unsigned short w = (unsigned short)nEnt;
    memcpy(e + 8, &w, 2); memcpy(e + 10, &w, 2); memcpy(e + 12, &ulCdSize, 4); memcpy(e + 16, &ulCdStart, 4);
    fwrite(e, 1, 22, fZip);
  }
  fclose(fZip);
  return 0;
}

int main(int nArgc, char **lpszArgv) {
  char szCmd[8192] = "", szA[1024], szB[1024], szC[1024];
  int i;
  for (i = 1; i < nArgc; i++) { strcat(szCmd, lpszArgv[i]); strcat(szCmd, " "); }
  InitCrc();
  if (strstr(szCmd, "Send-MailMessage")) {
    FILE *f = fopen("mail_outbox.txt", "ab");
    nGetValue(szCmd, "Subject=", szA, sizeof(szA)); nGetValue(szCmd, "Body=", szB, sizeof(szB));
    nGetValue(szCmd, "To=", szC, sizeof(szC));
    if (f) { fprintf(f, "TO: %s\nSUBJECT: %s\nBODY: %s\n---\n", szC, szA, szB); fclose(f); }
    return 0;
  }
  if (strstr(szCmd, "Compress-Archive")) {
    nGetValue(szCmd, "-Path", szA, sizeof(szA)); nGetValue(szCmd, "-DestinationPath", szB, sizeof(szB));
    { char *lpStar = strrchr(szA, '\\'); if (lpStar) *lpStar = 0; }
    return nZip(szA, szB);
  }
  if (strstr(szCmd, "Get-Date")) {
    time_t t = time(NULL);
    if (strstr(szCmd, "AddDays(-1)")) t -= 86400;
    if (!nGetValue(szCmd, "-Format", szA, sizeof(szA))) strcpy(szA, "yyyyMMdd-HHmmss");
    FmtDate(t, szA);
    return 0;
  }
  return 1;  /* Get-PSDrive та ін.: не емулюється (скрипт використовує wmic) */
}

/* Кінець файлу shim_powershell.c */
