// ┌─────────────────────────────────────────────────────────────────────┐
// │  client/test.js — прості тести без зовнішніх залежностей           │
// │  Запуск: node test.js  або  npm test                               │
// └─────────────────────────────────────────────────────────────────────┘

// assert і fs — вбудовані модулі Node.js (npm install не потрібен)
const assert = require('assert');
const fs = require('fs');

console.log('Running tests...');

// Тест 1: чи існує головний файл застосунку
assert.ok(fs.existsSync('./index.js'), 'index.js must exist');
console.log('✓ index.js exists');

// Тест 2: чи валідний package.json (require парсить JSON)
const pkg = require('./package.json');
assert.ok(pkg.name, 'package.json must have name');
assert.ok(pkg.version, 'package.json must have version');
console.log('✓ package.json is valid');

// Тест 3: чи коректна змінна середовища API_URL
const apiUrl = process.env.API_URL || 'http://localhost:5000';
assert.ok(apiUrl.startsWith('http'), 'API_URL must be a valid URL');
console.log('✓ API_URL is valid:', apiUrl);

// Якщо жоден assert не кинув виняток — усі тести пройшли (код виходу 0)
console.log('\nAll tests passed!');
