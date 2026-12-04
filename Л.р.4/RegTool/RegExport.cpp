/*
 * Файл:        RegExport.cpp
 * Призначення: експорт розділу реєстру у .reg. Алгоритм: RegOpenKeyEx -> RegEnumValue (усі значення
 *              ключа) -> запис у форматі .reg -> RegEnumKeyEx (підключі) -> рекурсія; текст записується у
 *              файл у кодуванні UTF-16LE з BOM (як це робить regedit).
 * Автор:       Грицай Д.В.
 */
#include "RegExport.h"
#include <cstdio>
#include <cstdlib>

static int g_nKeys = 0, g_nValues = 0;

static std::wstring Escape(const std::wstring &wsz) {
  std::wstring wszOut;
  for (wchar_t ch : wsz) {
    if (ch == L'\\' || ch == L'"') wszOut += L'\\';
    wszOut += ch;
  }
  return wszOut;
}

/* hex-подання байтів: "41,00,42,00" з переносами рядків "\" як у regedit (довжина рядка ~80) */
static std::wstring HexBytes(const std::wstring &wszPrefix, const std::vector<BYTE> &ab) {
  std::wstring wszOut = wszPrefix;
  size_t nCol = wszPrefix.size();
  wchar_t wszTmp[8];
  for (size_t i = 0; i < ab.size(); i++) {
    swprintf(wszTmp, 8, L"%02x", ab[i]);
    wszOut += wszTmp;
    nCol += 2;
    if (i + 1 < ab.size()) {
      wszOut += L',';
      nCol++;
      if (nCol >= 77) { wszOut += L"\\\r\n  "; nCol = 2; }
    }
  }
  return wszOut;
}

static std::wstring ValueLine(const VALUEENTRY &ve) {
  std::wstring wszName = ve.wszName.empty() ? L"@" : L"\"" + Escape(ve.wszName) + L"\"";
  wchar_t wszTmp[64];
  switch (ve.dwType) {
    case REG_SZ: {
      std::wstring wszData((const wchar_t *)ve.abData.data(), ve.abData.size() / 2);
      while (!wszData.empty() && wszData.back() == L'\0') wszData.pop_back();
      return wszName + L"=\"" + Escape(wszData) + L"\"";
    }
    case REG_DWORD:
      if (ve.abData.size() >= 4) { swprintf(wszTmp, 64, L"=dword:%08lx", (unsigned long)*(const DWORD *)ve.abData.data()); return wszName + wszTmp; }
      break;
    default: break;
  }
  /* інші типи: hex(<тип>): - REG_BINARY має вигляд hex: */
  if (ve.dwType == REG_BINARY) return HexBytes(wszName + L"=hex:", ve.abData);
  swprintf(wszTmp, 64, L"=hex(%lx):", (unsigned long)ve.dwType);
  return HexBytes(wszName + wszTmp, ve.abData);
}

static void ExportKey(HKEY hRoot, const std::wstring &wszRootName, const std::wstring &wszSub, std::wstring &wszOut) {
  HKEY hKey;
  if (RegOpenKeyExW(hRoot, wszSub.c_str(), 0, KEY_READ, &hKey) != ERROR_SUCCESS) return;
  g_nKeys++;
  wszOut += L"[" + wszRootName + (wszSub.empty() ? L"" : L"\\" + wszSub) + L"]\r\n";
  for (const VALUEENTRY &ve : EnumValues(hKey)) { wszOut += ValueLine(ve) + L"\r\n"; g_nValues++; }
  wszOut += L"\r\n";
  std::vector<std::wstring> aSub = EnumSubKeys(hKey);
  RegCloseKey(hKey);
  for (const std::wstring &wszName : aSub) ExportKey(hRoot, wszRootName, wszSub.empty() ? wszName : wszSub + L"\\" + wszName, wszOut);
}

bool ExportKeyToRegFile(const std::wstring &wszKey, const std::wstring &wszFile) {
  HKEY hRoot;
  std::wstring wszSub, wszRootName;
  if (!ParseKeyPath(wszKey, hRoot, wszSub, wszRootName)) { Out("Невідомий корінь реєстру: %s\n", W8(wszKey)); return false; }
  HKEY hTest;
  LONG lRes = OpenKey(hRoot, wszSub, KEY_READ, hTest);
  if (lRes != ERROR_SUCCESS) { Out("Ключ \"%s\" не відкрито: %s\n", W8(wszKey), ErrorText((DWORD)lRes).c_str()); return false; }
  RegCloseKey(hTest);

  g_nKeys = g_nValues = 0;
  std::wstring wszText = L"Windows Registry Editor Version 5.00\r\n\r\n";
  ExportKey(hRoot, wszRootName, wszSub, wszText);

  FILE *f = _wfopen(wszFile.c_str(), L"wb");
  if (!f) { Out("Не вдалося створити файл \"%s\"\n", W8(wszFile)); return false; }
  const unsigned char abBom[2] = { 0xFF, 0xFE };
  fwrite(abBom, 1, 2, f);
  fwrite(wszText.data(), sizeof(wchar_t), wszText.size(), f);
  fclose(f);
  Out("Експорт (RegEnumKeyEx + RegEnumValue): %s -> %s\n   ключів: %d, значень: %d, розмір файлу: %u байт\n",
      W8(wszKey), W8(wszFile), g_nKeys, g_nValues, (unsigned)(2 + wszText.size() * 2));
  return true;
}

bool ExportWithRegExe(const std::wstring &wszKey, const std::wstring &wszFile) {
  std::wstring wszCmd = L"reg export \"" + wszKey + L"\" \"" + wszFile + L"\" /y";
  Out("Виклик: %s\n", W8(wszCmd));
  int nRes = _wsystem(wszCmd.c_str());
  Out("reg.exe завершився з кодом %d\n", nRes);
  return nRes == 0;
}

bool ImportRegFile(const std::wstring &wszFile) {
  std::wstring wszCmd = L"reg import \"" + wszFile + L"\"";
  Out("Виклик: %s\n", W8(wszCmd));
  int nRes = _wsystem(wszCmd.c_str());
  Out("reg.exe завершився з кодом %d\n", nRes);
  return nRes == 0;
}

/* Кінець файлу RegExport.cpp */
