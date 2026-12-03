/*
 * Файл:        Watcher.h
 * Призначення: відстеження змін у каталозі (п.9): FindFirstChangeNotification та
 *              ReadDirectoryChangesW, запис подій у log-файл.
 * Автор:       Грицай Д.В.
 */
#ifndef DISKINFO_WATCHER_H
#define DISKINFO_WATCHER_H
#include "utils.h"

/* szDir - каталог; nSeconds - тривалість (0 = до Ctrl+C); szLog - log-файл;
   nUseRdcw = 1 - режим ReadDirectoryChangesW. Повертає 0 при успіху. */
int WatchDirectory(const std::string &szDir, int nSeconds, const std::string &szLog, int nUseRdcw);

#endif /* DISKINFO_WATCHER_H */
/* Кінець файлу Watcher.h */
