/*
 * Файл:       shim_shutdown.c
 * Призначення: ТЕСТОВА заглушка shutdown.exe: нічого не вимикає, лише дописує отримані аргументи
 *             у shutdown_calls.txt і повертає 0 (щоб не вимикати реальні комп'ютери під час тестів).
 * Автор:      Грицай Д.В.
 */
#include <stdio.h>

int main(int nArgc, char **lpszArgv) {
  FILE *f = fopen("shutdown_calls.txt", "ab");
  int i;
  if (f) {
    fprintf(f, "shutdown");
    for (i = 1; i < nArgc; i++) fprintf(f, " %s", lpszArgv[i]);
    fprintf(f, "\n");
    fclose(f);
  }
  return 0;
}

/* Кінець файлу shim_shutdown.c */
