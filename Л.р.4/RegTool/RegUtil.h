/*
 * Файл:        RegUtil.h
 * Призначення: спільні засоби роботи з реєстром: розбір шляхів "HKCU\...", перелічення
 *              підключів і значень, текстове подання значень різних типів.
 * Автор:       Грицай Д.В.
 */
#ifndef REGTOOL_REGUTIL_H
#define REGTOOL_REGUTIL_H
#include "utils.h"
#include <vector>

struct VALUEENTRY {
  std::wstring      wszName;     /* ім'я параметра (порожнє = "за замовчуванням") */
  DWORD             dwType;      /* REG_SZ, REG_DWORD, ...                        */
  std::vector<BYTE> abData;      /* сирі дані значення                            */
};

#define W8(x) WideToUtf8(x).c_str()

/* "HKCU\Software\X" або "HKEY_CURRENT_USER\Software\X" -> корінь + підключ. false, якщо корінь невідомий */
bool ParseKeyPath(const std::wstring &wszFull, HKEY &hRoot, std::wstring &wszSub, std::wstring &wszRootName);
const wchar_t *RootName(HKEY hRoot);                              /* "HKEY_CURRENT_USER" */
const char    *TypeName(DWORD dwType);                            /* "REG_SZ" ...        */

/* Відкриття ключа: RegOpenKeyEx; dwAccess - KEY_READ тощо. Повертає ERROR_SUCCESS або код помилки */
LONG OpenKey(HKEY hRoot, const std::wstring &wszSub, REGSAM dwAccess, HKEY &hKey);

std::vector<std::wstring> EnumSubKeys(HKEY hKey);                 /* RegEnumKeyEx   */
std::vector<VALUEENTRY>   EnumValues(HKEY hKey);                  /* RegEnumValue   */
bool ReadValue(HKEY hKey, const std::wstring &wszName, VALUEENTRY &ve);   /* RegQueryValueEx */

std::wstring DataToString(const VALUEENTRY &ve);                  /* зручне для людини подання */
std::wstring ReadString(HKEY hKey, const wchar_t *wszName);       /* REG_SZ/EXPAND_SZ або "" */

#endif /* REGTOOL_REGUTIL_H */
/* Кінець файлу RegUtil.h */
