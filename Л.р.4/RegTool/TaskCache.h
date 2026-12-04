/*
 * Файл:        TaskCache.h
 * Призначення: перелік завдань Планувальника задач Windows безпосередньо з реєстру
 *              (Schedule\TaskCache\Tasks) без COM API Task Scheduler.
 * Автор:       Грицай Д.В.
 */
#ifndef REGTOOL_TASKCACHE_H
#define REGTOOL_TASKCACHE_H
#include "RegUtil.h"

int ListScheduledTasks();   /* п.7: повертає кількість знайдених завдань */

#endif /* REGTOOL_TASKCACHE_H */
/* Кінець файлу TaskCache.h */
