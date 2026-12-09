#pragma once
#include <mysql/jdbc.h>
#include <string>
#include "user.h"

using namespace std;

// Вход в систему. Бросает:
// InputValidationException - неверный логин или пароль;
// AccessDeniedException - аккаунт заблокирован;
// StorageException - сбой базы данных
User authorization(sql::Connection*);

// Регистрация нового клиента. Ошибки бросаются как исключения
void registerUser(sql::Connection*);

// Генерирует случайную соль в виде hex-строки (16 символов)
string generateSalt();

// Хэширование пароля с солью и без соли (перегрузка)
string Hash(const string& password, const string& salt);
string Hash(string password);

string getSqlDateTime();

string getPasswordWindows();

// Строка из консоли без лишних пробелов по краям
string readLineRaw(const string& prompt);

// Фамилия или имя: только буквы (латиница или кириллица) и пробелы, не пустые
bool isValidPersonName(const string& name);

// Проверка белорусского номера: +375 и 9 цифр
bool isValidPhone(const string& phone);