/*
 * Файл:        Interface.h
 * Призначення: загальний інтерфейс обчислень ICompute (Interface.dll): абстрактний клас, режими
 *              обчислень, фабрична функція CreateCompute та допоміжні функції (версія, журнал).
 *              Заголовок використовують Interface.dll, Compute.dll та MainApp.exe.
 * Автор:       Грицай Д.В.
 */
#ifndef LAB5_INTERFACE_H
#define LAB5_INTERFACE_H

#include <vector>

#ifdef INTERFACE_EXPORTS
#define INTERFACE_API __declspec(dllexport)
#else
#define INTERFACE_API __declspec(dllimport)
#endif

/* Режим обчислень */
enum ComputeMode {
  MODE_SUM_EVEN = 0,   /* повний перебір: сума парних чисел             */
  MODE_STD_SORT = 1,   /* сортування std::sort (<algorithm>) по частинах + злиття */
  MODE_QSORT    = 2    /* сортування qsort (C runtime) по частинах + злиття       */
};

/* Спосіб синхронізації потоків при накопиченні результату (режим MODE_SUM_EVEN) */
enum SyncMode {
  SYNC_LOCAL  = 0,     /* локальні суми, один раз додаються в кінці     */
  SYNC_MUTEX  = 1,     /* кожен блок додається в загальну суму під std::mutex */
  SYNC_ATOMIC = 2      /* кожен блок додається через std::atomic        */
};

/* Абстрактний інтерфейс обчислень. Об'єкт створюється фабрикою та знищується методом Release(). */
class INTERFACE_API ICompute {
public:
  virtual void        SetData(const std::vector<int> &data) = 0;   /* вхідні дані (копіюються)      */
  virtual void        Run(int threadsCount) = 0;                   /* запуск обчислень              */
  virtual long long   GetResult() = 0;                             /* результат останнього Run      */
  virtual const char *GetVersion() = 0;                            /* версія й назва реалізації     */
  virtual void        Release() = 0;                               /* знищення об'єкта              */

  virtual void        SetMode(int mode) = 0;                       /* ComputeMode                   */
  virtual void        SetIntensity(int iterations) = 0;            /* додаткові ітерації на елемент */
  virtual void        SetMemoryLoadMb(int megabytes) = 0;          /* штучне навантаження пам'яті   */
  virtual void        SetDelayMs(int milliseconds) = 0;            /* затримка на блок даних        */
  virtual void        SetSyncMode(int syncMode) = 0;               /* SyncMode                      */
  virtual void        SetBlockSize(int elements) = 0;              /* розмір блоку між синхронізаціями */
  virtual void        EnableLog(bool enable) = 0;                  /* журнал у консоль і compute.log*/
  virtual double      GetElapsedMs() = 0;                          /* тривалість останнього Run, мс */
  virtual int         GetThreadsUsed() = 0;                        /* скільки потоків запущено      */
};

/* Фабрика еталонної (однопотокової) реалізації, що міститься в самій Interface.dll.
   У Compute.dll (COMPUTE_DLL_IMPL) визначається власна фабрика з тим самим іменем. */
#ifndef COMPUTE_DLL_IMPL
extern "C" INTERFACE_API ICompute *CreateCompute();
#endif

/* Допоміжні експортовані функції Interface.dll */
extern "C" INTERFACE_API const char *InterfaceVersion();
extern "C" INTERFACE_API void        ComputeLog(const char *source, const char *message);   /* запис у журнал */
extern "C" INTERFACE_API void        ComputeLogEnable(bool enable);

/* Тип фабрики для динамічного завантаження Compute.dll через GetProcAddress */
typedef ICompute *(*CreateCompute_t)();

#endif /* LAB5_INTERFACE_H */
/* Кінець файлу Interface.h */
