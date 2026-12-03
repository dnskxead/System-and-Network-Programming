/*
 * Файл:        MemoryInfo.cpp
 * Призначення: розділ 5 - завантаження RAM, фізична пам'ять, pagefile, віртуальна пам'ять.
 * Автор:       Грицай Д.В.
 */
#include "MemoryInfo.h"

void ShowMemoryInfo() {
  Title("5. Системна пам'ять (GlobalMemoryStatus / GlobalMemoryStatusEx)");

  /* Застаріла структура MEMORYSTATUS: поля 32-бітні, великі значення обрізаються до 4 ГБ */
  MEMORYSTATUS ms;
  ms.dwLength = sizeof(ms);
  GlobalMemoryStatus(&ms);
  Out("GlobalMemoryStatus (MEMORYSTATUS, 32-бітні поля):\n");
  Out("  Завантаження RAM (dwMemoryLoad): %lu %%\n", (unsigned long)ms.dwMemoryLoad);
  Out("  Загальна фізична пам'ять       : %s\n", FormatSize(ms.dwTotalPhys).c_str());
  Out("  Вільна фізична пам'ять         : %s\n", FormatSize(ms.dwAvailPhys).c_str());
  Out("  Обсяг pagefile (всього)        : %s\n", FormatSize(ms.dwTotalPageFile).c_str());
  Out("  Pagefile (вільно)              : %s\n", FormatSize(ms.dwAvailPageFile).c_str());
  Out("  Віртуальна пам'ять (всього)    : %s\n", FormatSize(ms.dwTotalVirtual).c_str());
  Out("  Віртуальна пам'ять (вільно)    : %s\n", FormatSize(ms.dwAvailVirtual).c_str());

  /* Сучасна структура MEMORYSTATUSEX: 64-бітні поля, коректна на системах з RAM > 4 ГБ */
  MEMORYSTATUSEX mx;
  mx.dwLength = sizeof(mx);
  if (GlobalMemoryStatusEx(&mx)) {
    Out("\nGlobalMemoryStatusEx (MEMORYSTATUSEX, 64-бітні поля):\n");
    Out("  Завантаження RAM (dwMemoryLoad): %lu %%\n", (unsigned long)mx.dwMemoryLoad);
    Out("  Загальна фізична пам'ять       : %s\n", FormatSize(mx.ullTotalPhys).c_str());
    Out("  Вільна фізична пам'ять         : %s\n", FormatSize(mx.ullAvailPhys).c_str());
    Out("  Зайнята фізична пам'ять        : %s\n", FormatSize(mx.ullTotalPhys - mx.ullAvailPhys).c_str());
    Out("  Ліміт підкачки (commit limit)  : %s\n", FormatSize(mx.ullTotalPageFile).c_str());
    Out("  Підкачка (вільно)              : %s\n", FormatSize(mx.ullAvailPageFile).c_str());
    Out("  Віртуальний адресний простір   : %s\n", FormatSize(mx.ullTotalVirtual).c_str());
    Out("  Віртуальний простір (вільно)   : %s\n", FormatSize(mx.ullAvailVirtual).c_str());
    if ((unsigned long long)ms.dwTotalPhys != mx.ullTotalPhys) {
      Out("\n  Примітка: старий GlobalMemoryStatus показує інше значення, ніж GlobalMemoryStatusEx (обмеження 32-бітних полів) -\n"
          "  для систем з пам'яттю понад 4 ГБ слід використовувати GlobalMemoryStatusEx.\n");
    } else {
      Out("\n  Примітка: обидва виклики дали однакові значення (64-бітний процес). У 32-бітних програмах на системах\n"
          "  з RAM понад 4 ГБ старий GlobalMemoryStatus обмежує значення, тому надійнішим є GlobalMemoryStatusEx.\n");
    }
  } else {
    Out("\nGlobalMemoryStatusEx: %s\n", ErrorText(GetLastError()).c_str());
  }
}

/* Кінець файлу MemoryInfo.cpp */
