# ┌─────────────────────────────────────────────────────────────────────────┐
# │  api/Dockerfile — Multi-stage build для .NET Web API                   │
# │  Multi-stage = декілька FROM в одному Dockerfile                       │
# │  Перевага: фінальний image не містить компілятора (~200MB замість 800MB)│
# └─────────────────────────────────────────────────────────────────────────┘

# ══ ЕТАП 1: ЗБІРКА (build stage) ═════════════════════════════════════════
# mcr.microsoft.com/dotnet/sdk:8.0 — офіційний image Microsoft з повним SDK; AS build — ім'я етапу
FROM mcr.microsoft.com/dotnet/sdk:8.0 AS build

# Робоча директорія всередині контейнера (створюється автоматично)
WORKDIR /src

# Копіюємо ТІЛЬКИ файл проекту: якщо .csproj не змінився, Docker бере шар
# RUN dotnet restore з кешу і не завантажує NuGet пакети повторно
COPY Api.csproj .

# Завантаження NuGet залежностей (окремий кешований шар)
RUN dotnet restore

# Копіюємо весь код (цей шар змінюється часто)
COPY . .

# Компіляція і підготовка до розгортання: Release, результат у /app/publish
RUN dotnet publish -c Release -o /app/publish


# ══ ЕТАП 2: RUNTIME (фінальний image) ════════════════════════════════════
# Новий FROM скидає контекст: тільки ASP.NET Core Runtime, без SDK (~200MB замість ~800MB)
FROM mcr.microsoft.com/dotnet/aspnet:8.0 AS runtime

WORKDIR /app

# Беремо лише скомпільовані файли з етапу "build"
COPY --from=build /app/publish .

# EXPOSE — документація порту (реальний маппінг — docker run -p)
EXPOSE 5000

# ASP.NET Core слухає порт 5000 на всіх інтерфейсах (+ = усі IP)
ENV ASPNETCORE_URLS=http://+:5000

# exec-форма ENTRYPOINT: не запускає shell
ENTRYPOINT ["dotnet", "Api.dll"]
