# Лабораторна робота №2 — Скрипти Windows (Batch / CMD)

`lab.cmd <log> <каталог_архівування> <процес> <каталог_архівів> <IP> <макс_log_КБ>` виконує 16 кроків:
журнал, NTP (`w32tm`), `tasklist`, `taskkill`, видалення `*.TMP`/`temp*`, ZIP (`Compress-Archive`) + копіювання,
перевірка архіву за вчора, ротація архівів (`forfiles`), Internet, віддалене вимкнення, `net view`/`arp -a`,
перевірка `ipon.txt`, розмір log, диски, `systeminfo`, автозапуск (`install_task.cmd` → `schtasks`).

```
lab.cmd lab.log d:\baza xx.exe d:\archive 192.168.1.2 500
install_task.cmd lab.log d:\baza xx.exe d:\archive 192.168.1.2 500
```

Пошта: змінні `szSmtpServer`, `szMailFrom`, `szMailTo`, `nSmtpPort`, `SMTP_USER`, `SMTP_PASS`.
Звіт: `ГрицайДенис_СМП_ЛР_2.pdf` / `.docx`; журнали та скриншоти — `report/logs`, `screenshots`.
Перевірено у Wine з заглушками (`test/`); на справжньому Windows заглушки не потрібні.
