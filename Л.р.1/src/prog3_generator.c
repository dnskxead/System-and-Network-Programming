/*
 * Файл:       prog3_generator.c
 * Призначення: Програма №3 (консольна) - "Генератор масиву". Створює або
 *             перезаповнює бінарний файл data.dat 20-30 випадковими
 *             32-бітними числами int у діапазоні 10..100.
 * Автор:      Грицай Д.В.
 */
#include "mmf_common.h"

int main(int nArgc, char **lpszArgv) {
  MMFOPTS  Opt;
  HANDLE   hFile = INVALID_HANDLE_VALUE;
  HANDLE   hMutex = NULL;
  OVERLAPPED ov;
  LARGE_INTEGER liSize, liNew;
  int      aiData[MMF_MAX_ELEMS];
  int      nCount, iIndex, nLocked = 0, nHeld = 0, nExit = 1;
  DWORD    dwWritten, dwWait;
  int      nNet;

  SetConsoleOutputCP(CP_UTF8);
  SetConsoleTitleW(L"Програма №3 - Генератор масиву");
  SetConsoleCtrlHandler(CtrlHandler, TRUE);
  MmfParseArgs(nArgc, lpszArgv, &Opt, 0);
  nNet = Opt.nNet;
  printf("Програма №3: генератор масиву. Файл: %s\n", Opt.szPath);

  /* критична секція: запис у файл */
  if (Opt.nSync) {
    hMutex = hMmfCreateMutex(MMF_MUTEX_NAME);
    if (!hMutex) {
      MmfFail(NULL, "CreateMutex(Global\\MMF_MUTEX)");
      return 1;
    }
    dwWait = WaitForSingleObject(hMutex, 10000);
    if (dwWait != WAIT_OBJECT_0 && dwWait != WAIT_ABANDONED) {
      printf("[ПОМИЛКА] Mutex не отримано за 10 с (можливий deadlock)\n");
      CloseHandle(hMutex);
      return 1;
    }
    nHeld = 1;
  }

  hFile = CreateFileA(Opt.szPath, GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL, NULL);
  if (hFile == INVALID_HANDLE_VALUE) {
    MmfFail(NULL, "CreateFile");
    goto cleanup;
  }
  if (nNet && Opt.nSync) {
    memset(&ov, 0, sizeof(ov));
    ov.Offset = MMF_LOCK_OFFSET;
    if (!LockFileEx(hFile, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &ov)) {
      MmfFail(NULL, "LockFileEx");
      goto cleanup;
    }
    nLocked = 1;
  }

  srand((unsigned)(GetTickCount() ^ (GetCurrentProcessId() << 8)));
  if (!GetFileSizeEx(hFile, &liSize)) {
    MmfFail(NULL, "GetFileSizeEx");
    goto cleanup;
  }
  if (Opt.nCount >= MMF_MIN_COUNT && Opt.nCount <= MMF_MAX_COUNT) {
    nCount = Opt.nCount;
  } else if (liSize.QuadPart >= MMF_MIN_COUNT * 4 && liSize.QuadPart <= MMF_MAX_COUNT * 4 &&
             liSize.QuadPart % 4 == 0) {
    /* файл уже існує: зберігаємо розмір, бо інші програми могли відобразити його */
    nCount = (int)(liSize.QuadPart / 4);
  } else {
    nCount = MMF_MIN_COUNT + rand() % (MMF_MAX_COUNT - MMF_MIN_COUNT + 1);
  }
  for (iIndex = 0; iIndex < nCount; iIndex++) {
    aiData[iIndex] = MMF_MIN_VALUE + rand() % (MMF_MAX_VALUE - MMF_MIN_VALUE + 1);
  }

  if (liSize.QuadPart != (LONGLONG)nCount * 4) {
    liNew.QuadPart = (LONGLONG)nCount * 4;
    if (!SetFilePointerEx(hFile, liNew, NULL, FILE_BEGIN) || !SetEndOfFile(hFile)) {
      MmfFail(NULL, "SetEndOfFile (файл відображено іншою програмою?)");
      goto cleanup;
    }
  }
  liNew.QuadPart = 0;
  SetFilePointerEx(hFile, liNew, NULL, FILE_BEGIN);
  if (!WriteFile(hFile, aiData, (DWORD)(nCount * sizeof(int)), &dwWritten, NULL) ||
      dwWritten != (DWORD)(nCount * sizeof(int))) {
    MmfFail(NULL, "WriteFile");
    goto cleanup;
  }
  FlushFileBuffers(hFile);
  PrintArray("Записано масив: ", aiData, nCount);
  printf("Чисел: %d, розмір файлу: %d байт. Готово.\n", nCount, nCount * 4);
  nExit = 0;

cleanup:
  if (nLocked) {
    memset(&ov, 0, sizeof(ov));
    ov.Offset = MMF_LOCK_OFFSET;
    UnlockFileEx(hFile, 0, 1, 0, &ov);
  }
  if (hFile != INVALID_HANDLE_VALUE) {
    CloseHandle(hFile);
  }
  if (nHeld) {
    ReleaseMutex(hMutex);
  }
  if (hMutex) {
    CloseHandle(hMutex);
  }
  return nExit;
}

/* Кінець файлу prog3_generator.c */
