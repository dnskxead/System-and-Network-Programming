// Модель прогнозу погоди. Винесена з Program.cs в окремий файл (клас зі встановлюваними властивостями),
// щоб її можна було створювати в юніт-тестах через ініціалізатор об'єкта.
public class WeatherForecast
{
    public DateOnly Date { get; init; }

    public int TemperatureC { get; init; }

    public string? Summary { get; init; }

    // Температура у Fahrenheit за формулою шаблону (округлення вниз)
    public int TemperatureF => 32 + (int)(TemperatureC / 0.5556);
}
