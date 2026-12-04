// ┌─────────────────────────────────────────────────────────────────────┐
// │  client/index.js — Node.js клієнт для Weather API                  │
// └─────────────────────────────────────────────────────────────────────┘

// require() — завантажує модуль; 'axios' — зовнішній модуль (npm install)
const axios = require('axios');

// URL API береться зі змінної середовища API_URL (у CI можна передати без зміни коду)
const API_URL = process.env.API_URL || 'http://localhost:5000';

// Асинхронна функція: мережеві операції в Node.js не блокують виконання
async function getWeather() {
  try {
    // HTTP GET до /weatherforecast; response.data містить JSON
    const response = await axios.get(`${API_URL}/weatherforecast`);

    console.log('Weather forecast received:');
    console.log(JSON.stringify(response.data, null, 2));

  } catch (error) {
    // ECONNREFUSED — сервер не запущений. У CI API не стартує,
    // тому ця помилка очікувана і не має зупиняти pipeline.
    if (error.code === 'ECONNREFUSED') {
      console.log('API server not running — OK for CI environment');
      process.exit(0);   // код 0 = успіх
    }

    // Будь-яка інша помилка (404, 500, некоректний JSON) — реальна проблема
    console.error('Error:', error.message);
    process.exit(1);     // код 1 = помилка → job Failed
  }
}

getWeather();
