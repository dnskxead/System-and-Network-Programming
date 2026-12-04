/*
 * Файл:        RegDemo.h
 * Призначення: програмні аналоги дій RegEdit: створення/зміна/читання/видалення ключів і параметрів,
 *              перегляд ключа та пошук по реєстру.
 * Автор:       Грицай Д.В.
 */
#ifndef REGTOOL_REGDEMO_H
#define REGTOOL_REGDEMO_H
#include "RegUtil.h"

void RunRegistryDemo();                                              /* RegCreateKeyEx, RegSetValueEx, RegQueryValueEx, RegDeleteValue */
void CleanRegistryDemo();                                            /* видалення розділу LabRegistry (RegDeleteKeyEx) */
void QueryKey(const std::wstring &wszKey);                           /* перегляд підключів і значень */
void SearchRegistry(const std::wstring &wszText, const std::wstring &wszStartKey);   /* аналог "Знайти" у RegEdit */

#endif /* REGTOOL_REGDEMO_H */
/* Кінець файлу RegDemo.h */
