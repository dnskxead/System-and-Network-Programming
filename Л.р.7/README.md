# Лабораторна робота №7 — CI/CD у GitLab (Docker, GitLab Runner, .NET + Node.js)

| Файл / каталог | Вміст |
|----------------|-------|
| `cicd-lab/` | наскрізний проєкт: `api/` (.NET 8 Web API + NUnit + Dockerfile), `client/` (Node.js + Dockerfile), `.gitlab-ci.yml` (build → test → docker → deploy) |
| `cicd-lab.bundle` | git-bundle з історією комітів проєкту (гілки `main`, `debug-pipeline`) |
| `push_to_ztu.sh` | публікація проєкту з історією у https://git.ztu.edu.ua/ipz/2024-2028/ipz-24-2/Hrytsai-Denys/lab7-systemandnetworking (потрібні логін і токен) |
| `ГрицайДенис_СМП_ЛР_7.pdf` / `.docx` | звіт |
| `screenshots/`, `report/logs/` | знімки екрана, журнали pipelines |

Перевірка виконана на локальному GitLab CE (Docker), потім на git.ztu.edu.ua (Runner online, pipeline passed); Runner 19.6.2 (docker executor, теги `student,docker`):
усі 8 jobs пройшли (pipeline #5), деплой — лише для `main`.
Реєстрація Runner-а для git.ztu.edu.ua — розділ 6 звіту; теги Runner-а мають збігатися з `tags: [student]`.
