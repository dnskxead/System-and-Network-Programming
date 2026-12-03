/*
 * Файл:        DiskBench.cpp
 * Призначення: тест швидкості диска: запис файлу блоками по 1 МБ з FILE_FLAG_WRITE_THROUGH,
 *              потім читання без кешування (FILE_FLAG_NO_BUFFERING). Час - GetTickCount64
 *              (та QueryPerformanceCounter для уточнення).
 * Автор:       Грицай Д.В.
 */
#include "DiskBench.h"

static double Qpc(LONGLONG llTicks) {
  LARGE_INTEGER liFreq;
  QueryPerformanceFrequency(&liFreq);
  return (double)llTicks * 1000.0 / (double)liFreq.QuadPart;   /* мс */
}

int RunDiskBenchmark(const std::string &szDir, int nSizeMb) {
  Title("A. Швидкість читання/запису диска (CreateFile, WriteFile, ReadFile, GetTickCount)");
  if (nSizeMb < 1) nSizeMb = 64;
  const DWORD cbBlock = 1024 * 1024;
  std::wstring wszDir = Utf8ToWide(szDir);
  if (!wszDir.empty() && wszDir.back() != L'\\') wszDir += L'\\';
  std::wstring wszFile = wszDir + L"diskinfo_bench.tmp";
  Out("Файл тесту: %s, обсяг: %d МБ, блок: 1 МБ\n", WideToUtf8(wszFile).c_str(), nSizeMb);

  BYTE *lpbBuf = (BYTE *)VirtualAlloc(NULL, cbBlock, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);  /* вирівняно за сектором */
  if (!lpbBuf) { Out("VirtualAlloc: %s\n", ErrorText(GetLastError()).c_str()); return 1; }
  for (DWORD i = 0; i < cbBlock; i++) lpbBuf[i] = (BYTE)(i * 31 + 7);

  /* ---- запис ---- */
  HANDLE hFile = CreateFileW(wszFile.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, NULL);
  if (hFile == INVALID_HANDLE_VALUE) {
    Out("CreateFile (запис): %s\n", ErrorText(GetLastError()).c_str());
    VirtualFree(lpbBuf, 0, MEM_RELEASE);
    return 1;
  }
  ULONGLONG ullTick0 = GetTickCount64();
  LARGE_INTEGER liQ0, liQ1;
  QueryPerformanceCounter(&liQ0);
  DWORD dwDone;
  for (int i = 0; i < nSizeMb; i++) {
    if (!WriteFile(hFile, lpbBuf, cbBlock, &dwDone, NULL) || dwDone != cbBlock) {
      Out("WriteFile: %s\n", ErrorText(GetLastError()).c_str());
      CloseHandle(hFile); DeleteFileW(wszFile.c_str()); VirtualFree(lpbBuf, 0, MEM_RELEASE);
      return 1;
    }
  }
  FlushFileBuffers(hFile);
  QueryPerformanceCounter(&liQ1);
  ULONGLONG ullWriteMs = GetTickCount64() - ullTick0;
  double dWriteQpc = Qpc(liQ1.QuadPart - liQ0.QuadPart);
  CloseHandle(hFile);

  /* ---- читання (без кешу файлової системи) ---- */
  hFile = CreateFileW(wszFile.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                      FILE_ATTRIBUTE_NORMAL | FILE_FLAG_NO_BUFFERING | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
  if (hFile == INVALID_HANDLE_VALUE) {
    Out("CreateFile (читання): %s\n", ErrorText(GetLastError()).c_str());
    DeleteFileW(wszFile.c_str()); VirtualFree(lpbBuf, 0, MEM_RELEASE);
    return 1;
  }
  ullTick0 = GetTickCount64();
  QueryPerformanceCounter(&liQ0);
  unsigned long long ullRead = 0;
  while (ReadFile(hFile, lpbBuf, cbBlock, &dwDone, NULL) && dwDone > 0) ullRead += dwDone;
  QueryPerformanceCounter(&liQ1);
  ULONGLONG ullReadMs = GetTickCount64() - ullTick0;
  double dReadQpc = Qpc(liQ1.QuadPart - liQ0.QuadPart);
  CloseHandle(hFile);
  DeleteFileW(wszFile.c_str());
  VirtualFree(lpbBuf, 0, MEM_RELEASE);

  double dMb = (double)nSizeMb;
  Out("\nЗапис   : %lu мс (GetTickCount64), %.1f мс (QPC)  ->  %.1f МБ/с\n", (unsigned long)ullWriteMs, dWriteQpc, dMb * 1000.0 / (dWriteQpc > 0.01 ? dWriteQpc : 0.01));
  Out("Читання : %lu мс (GetTickCount64), %.1f мс (QPC)  ->  %.1f МБ/с (прочитано %s)\n", (unsigned long)ullReadMs, dReadQpc,
      (double)ullRead / 1048576.0 * 1000.0 / (dReadQpc > 0.01 ? dReadQpc : 0.01), FormatMb(ullRead).c_str());
  Out("Тимчасовий файл видалено. Примітка: точність GetTickCount ≈ 10-16 мс, тому швидкість рахується за QPC.\n");
  return 0;
}

/* Кінець файлу DiskBench.cpp */
