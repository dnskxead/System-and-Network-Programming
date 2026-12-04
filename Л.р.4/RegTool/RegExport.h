/*
 * Файл:        RegExport.h
 * Призначення: збереження розділу реєстру у файл .reg: власна генерація (RegEnumKeyEx/RegEnumValue)
 *              та виклик reg.exe; імпорт .reg через reg import.
 * Автор:       Грицай Д.В.
 */
#ifndef REGTOOL_REGEXPORT_H
#define REGTOOL_REGEXPORT_H
#include "RegUtil.h"

/* Варіант 1: самостійна генерація файлу (формат Windows Registry Editor Version 5.00, UTF-16LE) */
bool ExportKeyToRegFile(const std::wstring &wszKey, const std::wstring &wszFile);
/* Варіант 2: reg export "ключ" "файл" /y через system */
bool ExportWithRegExe(const std::wstring &wszKey, const std::wstring &wszFile);
/* reg import "файл" */
bool ImportRegFile(const std::wstring &wszFile);

#endif /* REGTOOL_REGEXPORT_H */
/* Кінець файлу RegExport.h */
