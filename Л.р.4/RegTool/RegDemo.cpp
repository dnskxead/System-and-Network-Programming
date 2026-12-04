/*
 * Файл:        RegDemo.cpp
 * Призначення: демонстрація операцій RegEdit через WinAPI: створення ключа та параметрів усіх основних
 *              типів, читання, зміна, видалення параметра та ключа; перегляд ключа; пошук рядка.
 * Автор:       Грицай Д.В.
 */
#include "RegDemo.h"
#include <cwctype>

#define DEMO_ROOT L"Software\\LabRegistry"
#define DEMO_KEY  L"Software\\LabRegistry\\Demo"

static void PrintValues(HKEY hKey, const char *szIndent) {
  for (const VALUEENTRY &ve : EnumValues(hKey))
    Out("%s%-12s %-14s %s\n", szIndent, ve.wszName.empty() ? "(за замовч.)" : W8(ve.wszName), TypeName(ve.dwType), W8(DataToString(ve)));
}

void RunRegistryDemo() {
  Title("Операції з реєстром (аналог дій RegEdit): HKCU\\Software\\LabRegistry\\Demo");
  HKEY  hKey = NULL;
  DWORD dwDisp = 0;
  LONG  lRes = RegCreateKeyExW(HKEY_CURRENT_USER, DEMO_KEY, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL, &hKey, &dwDisp);
  if (lRes != ERROR_SUCCESS) { Out("RegCreateKeyEx: %s\n", ErrorText((DWORD)lRes).c_str()); return; }
  Out("1. RegCreateKeyEx: ключ HKCU\\%s %s\n", "Software\\LabRegistry\\Demo", dwDisp == REG_CREATED_NEW_KEY ? "створено" : "уже існував");

  /* 2. створення параметрів різних типів: RegSetValueEx */
  const wchar_t wszText[]    = L"Привіт, реєстр!";
  const wchar_t wszExpand[]  = L"%SystemRoot%\\notepad.exe";
  const wchar_t wszMulti[]   = L"перший\0другий\0третій\0";
  DWORD dwNumber = 5;
  unsigned long long ullBig = 0x1122334455667788ULL;
  BYTE  abBytes[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x01 };
  RegSetValueExW(hKey, NULL,       0, REG_SZ,        (const BYTE *)L"значення за замовчуванням", sizeof(L"значення за замовчуванням"));
  RegSetValueExW(hKey, L"Text",    0, REG_SZ,        (const BYTE *)wszText,   sizeof(wszText));
  RegSetValueExW(hKey, L"Path",    0, REG_EXPAND_SZ, (const BYTE *)wszExpand, sizeof(wszExpand));
  RegSetValueExW(hKey, L"Number",  0, REG_DWORD,     (const BYTE *)&dwNumber, sizeof(dwNumber));
  RegSetValueExW(hKey, L"Big",     0, REG_QWORD,     (const BYTE *)&ullBig,   sizeof(ullBig));
  RegSetValueExW(hKey, L"Bytes",   0, REG_BINARY,    abBytes,                 sizeof(abBytes));
  RegSetValueExW(hKey, L"List",    0, REG_MULTI_SZ,  (const BYTE *)wszMulti,  sizeof(wszMulti));
  Out("2. RegSetValueEx: створено параметри (SZ, EXPAND_SZ, DWORD, QWORD, BINARY, MULTI_SZ)\n");

  /* 3. читання: RegQueryValueEx */
  Out("3. Читання (RegEnumValue / RegQueryValueEx):\n");
  PrintValues(hKey, "     ");

  /* 4. редагування */
  dwNumber = 10;
  const wchar_t wszText2[] = L"Текст змінено";
  RegSetValueExW(hKey, L"Number", 0, REG_DWORD, (const BYTE *)&dwNumber, sizeof(dwNumber));
  RegSetValueExW(hKey, L"Text",   0, REG_SZ,    (const BYTE *)wszText2,  sizeof(wszText2));
  VALUEENTRY ve;
  if (ReadValue(hKey, L"Number", ve)) Out("4. Редагування: Number тепер = %s; ", W8(DataToString(ve)));
  if (ReadValue(hKey, L"Text", ve))   Out("Text тепер = \"%s\"\n", W8(DataToString(ve)));

  /* 5. підключ + RegEnumKeyEx */
  HKEY hSub = NULL;
  if (RegCreateKeyExW(hKey, L"Sub1", 0, NULL, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL, &hSub, NULL) == ERROR_SUCCESS) {
    DWORD dwFlag = 1;
    RegSetValueExW(hSub, L"Flag", 0, REG_DWORD, (const BYTE *)&dwFlag, sizeof(dwFlag));
    RegCloseKey(hSub);
  }
  Out("5. Підключі (RegEnumKeyEx):");
  for (const std::wstring &wsz : EnumSubKeys(hKey)) Out(" %s", W8(wsz));
  Out("\n");

  /* 6. видалення параметра */
  lRes = RegDeleteValueW(hKey, L"Bytes");
  Out("6. RegDeleteValue(\"Bytes\"): %s\n", lRes == ERROR_SUCCESS ? "видалено" : ErrorText((DWORD)lRes).c_str());
  Out("   Параметри після видалення:\n");
  PrintValues(hKey, "     ");
  RegCloseKey(hKey);
  Out("7. RegCloseKey: дескриптор закрито. Ключ залишено для перегляду в RegEdit; видалити: RegTool --demo-clean\n");
}

static bool DeleteTree(HKEY hRoot, const std::wstring &wszSub) {
  HKEY hKey;
  if (RegOpenKeyExW(hRoot, wszSub.c_str(), 0, KEY_READ, &hKey) != ERROR_SUCCESS) return false;
  std::vector<std::wstring> aSub = EnumSubKeys(hKey);
  RegCloseKey(hKey);
  for (const std::wstring &wszName : aSub) DeleteTree(hRoot, wszSub + L"\\" + wszName);
  return RegDeleteKeyExW(hRoot, wszSub.c_str(), 0, 0) == ERROR_SUCCESS;     /* RegDeleteKeyEx видаляє лише порожній ключ */
}

void CleanRegistryDemo() {
  Title("Видалення розділу HKCU\\Software\\LabRegistry (RegDeleteKeyEx, рекурсивно)");
  bool bOk = DeleteTree(HKEY_CURRENT_USER, DEMO_ROOT);
  Out("%s\n", bOk ? "Розділ видалено" : "Розділ не знайдено або не видалено");
}

void QueryKey(const std::wstring &wszKey) {
  HKEY hRoot;
  std::wstring wszSub, wszRootName;
  if (!ParseKeyPath(wszKey, hRoot, wszSub, wszRootName)) { Out("Невідомий корінь реєстру: %s\n", W8(wszKey)); return; }
  HKEY hKey;
  LONG lRes = OpenKey(hRoot, wszSub, KEY_READ, hKey);
  if (lRes != ERROR_SUCCESS) { Out("Ключ %s: %s\n", W8(wszKey), ErrorText((DWORD)lRes).c_str()); return; }
  Out("[%s%s%s]\n", W8(wszRootName), wszSub.empty() ? "" : "\\", W8(wszSub));
  PrintValues(hKey, "  ");
  for (const std::wstring &wszName : EnumSubKeys(hKey)) Out("  <підключ> %s\n", W8(wszName));
  RegCloseKey(hKey);
}

static std::wstring Lower(std::wstring wsz) {
  for (wchar_t &ch : wsz) ch = (wchar_t)towlower(ch);
  return wsz;
}

static int g_nFound = 0;
static void SearchKey(HKEY hRoot, const std::wstring &wszRootName, const std::wstring &wszSub, const std::wstring &wszNeedle) {
  HKEY hKey;
  if (g_nFound >= 100 || RegOpenKeyExW(hRoot, wszSub.c_str(), 0, KEY_READ, &hKey) != ERROR_SUCCESS) return;
  std::wstring wszFull = wszRootName + (wszSub.empty() ? L"" : L"\\" + wszSub);
  size_t nSlash = wszSub.find_last_of(L'\\');
  if (Lower(nSlash == std::wstring::npos ? wszSub : wszSub.substr(nSlash + 1)).find(wszNeedle) != std::wstring::npos) {
    Out("[ключ]      %s\n", W8(wszFull)); g_nFound++;
  }
  for (const VALUEENTRY &ve : EnumValues(hKey)) {
    bool bName = Lower(ve.wszName).find(wszNeedle) != std::wstring::npos;
    std::wstring wszData = (ve.dwType == REG_SZ || ve.dwType == REG_EXPAND_SZ || ve.dwType == REG_MULTI_SZ) ? DataToString(ve) : L"";
    bool bData = !wszData.empty() && Lower(wszData).find(wszNeedle) != std::wstring::npos;
    if (bName || bData) {
      Out("[%s] %s\n             %s = %s\n", bName ? "параметр" : "дані    ", W8(wszFull), ve.wszName.empty() ? "(за замовч.)" : W8(ve.wszName), W8(wszData));
      g_nFound++;
    }
  }
  std::vector<std::wstring> aSub = EnumSubKeys(hKey);
  RegCloseKey(hKey);
  for (const std::wstring &wszName : aSub) SearchKey(hRoot, wszRootName, wszSub.empty() ? wszName : wszSub + L"\\" + wszName, wszNeedle);
}

void SearchRegistry(const std::wstring &wszText, const std::wstring &wszStartKey) {
  Title("Пошук по реєстру (RegEnumKeyEx + RegEnumValue), аналог Ctrl+F у RegEdit");
  HKEY hRoot;
  std::wstring wszSub, wszRootName;
  if (!ParseKeyPath(wszStartKey, hRoot, wszSub, wszRootName)) { Out("Невідомий корінь реєстру: %s\n", W8(wszStartKey)); return; }
  Out("Шукаємо \"%s\" у %s (імена ключів, імена параметрів, рядкові дані; максимум 100 збігів)\n\n", W8(wszText), W8(wszStartKey));
  g_nFound = 0;
  SearchKey(hRoot, wszRootName, wszSub, Lower(wszText));
  Out("\nЗнайдено збігів: %d\n", g_nFound);
}

/* Кінець файлу RegDemo.cpp */
