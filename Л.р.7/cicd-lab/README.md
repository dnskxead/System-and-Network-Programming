# cicd-lab

Наскрізний проєкт лабораторної роботи «Налаштування CI/CD у GitLab з використанням Docker та GitLab Runner»:

- `api/` — .NET 8 Web API (`/weatherforecast`) + юніт-тести NUnit + `Dockerfile` (multi-stage);
- `client/` — Node.js клієнт (axios) + тест + `Dockerfile`;
- `.gitlab-ci.yml` — pipeline: build → test → docker → deploy.
