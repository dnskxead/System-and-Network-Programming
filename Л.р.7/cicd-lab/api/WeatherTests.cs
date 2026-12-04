// ┌─────────────────────────────────────────────────────────────────────┐
// │  api/WeatherTests.cs — юніт-тести для моделі WeatherForecast       │
// └─────────────────────────────────────────────────────────────────────┘

using NUnit.Framework;   // атрибути і методи NUnit

namespace Api.Tests;

// [TestFixture] — клас-контейнер тестів; виявляється "dotnet test" через NUnit3TestAdapter
[TestFixture]
public class WeatherTests
{
    // [Test] — тест-кейс: public, void, без параметрів
    [Test]
    public void WeatherForecast_HasTemperatureCelsius()
    {
        // ARRANGE: об'єкт з відомими вхідними даними
        var forecast = new WeatherForecast
        {
            Date = DateOnly.FromDateTime(DateTime.Now),
            TemperatureC = 25,
            Summary = "Warm"
        };

        // ASSERT: TemperatureF = 32 + (int)(25 / 0.5556) = 32 + 44 = 76
        // (формула шаблону округлює вниз, тому очікуємо 76, а не 77)
        Assert.That(forecast.TemperatureF, Is.EqualTo(76));
    }

    [Test]
    public void WeatherForecast_SummaryIsNotEmpty()
    {
        var forecast = new WeatherForecast { Summary = "Test" };

        // Is.Not.Empty — рядок не null і не ""
        Assert.That(forecast.Summary, Is.Not.Empty);
    }
}
