/*
 * Файл:        DiskBench.h
 * Призначення: додаткове завдання A - швидкість послідовного читання/запису диска.
 * Автор:       Грицай Д.В.
 */
#ifndef DISKINFO_DISKBENCH_H
#define DISKINFO_DISKBENCH_H
#include "utils.h"

/* szDir - каталог, де створюється тимчасовий файл; nSizeMb - обсяг тесту. Повертає 0 при успіху. */
int RunDiskBenchmark(const std::string &szDir, int nSizeMb);

#endif /* DISKINFO_DISKBENCH_H */
/* Кінець файлу DiskBench.h */
