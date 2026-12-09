#include <iostream>
#include <fstream>
#include <mysql/jdbc.h>
#include <windows.h>
#include <string>
#include <chrono>
#include <format>
#include <memory>
#include <cstdlib>
#include <cctype>
#include <cstdint>
#include <random>
#include <conio.h>
#include "authorization.h"
#include "user.h"
#include "ui.h"
#include "exceptions.h"
#include "historyBuffer.h"

using namespace std;

// Строка из консоли без лишних пробелов по краям
string readLineRaw(const string& prompt) {
	cout << prompt;
	string s;
	if (!getline(cin, s)) {
		// Поток ввода закрыт (например, Ctrl+Z и Enter): выходим, чтобы меню не зацикливались
		cout << "\nВвод завершен, программа закрывается.\n";
		exit(0);
	}
	size_t start = s.find_first_not_of(" \r");
	if (start == string::npos) return "";
	size_t end = s.find_last_not_of(" \r");
	return s.substr(start, end - start + 1);
}

// Проверка белорусского номера: +375 и 9 цифр
bool isValidPhone(const string& phone) {
	if (phone.size() != 13 || phone.substr(0, 4) != "+375") return false;
	for (size_t i = 4; i < phone.size(); i++) {
		if (!isdigit((unsigned char)phone[i])) return false;
	}
	return true;
}

// Фамилия или имя: только буквы (латиница или кириллица) и пробелы, не пустые
bool isValidPersonName(const string& name) {
	if (name.empty()) return false;
	for (size_t i = 0; i < name.size(); i++) {
		unsigned char c = name[i];
		if (c == ' ') continue;
		if (c < 0x80) {
			if (isalpha(c)) continue;
			return false;
		}
		// Кириллица в UTF-8: А-Я, а-я (D0 90 - D1 8F), Ё/ё (D0 81, D1 91)
		if (c == 0xD0 && i + 1 < name.size()) {
			unsigned char n = name[i + 1];
			if (n == 0x81 || (n >= 0x90 && n <= 0xBF)) { i++; continue; }
		}
		if (c == 0xD1 && i + 1 < name.size()) {
			unsigned char n = name[i + 1];
			if ((n >= 0x80 && n <= 0x8F) || n == 0x91) { i++; continue; }
		}
		return false;
	}
	return true;
}

// Запрашивает фамилию или имя, пока не введут корректное значение
static string readPersonName(const string& prompt, const string& errorText) {
	while (true) {
		string value = readLineRaw(prompt);
		if (isValidPersonName(value)) return value;
		UI::UIManager::printError(errorText);
	}
}

string getSqlDateTime() {
	auto now = std::chrono::system_clock::now();
	return std::format("{:%Y-%m-%d}", now);
}

string getPasswordWindows() {
	string password = "";
	char ch = 0;

	// _getch() считывает символ сразу при нажатии, без ожидания Enter и без вывода на экран
	while ((ch = _getch()) != '\r' && ch != '\n') { // '\r' — это Enter в Windows
		if (ch == '\b' || ch == 127) { // Обработка Backspace
			if (!password.empty()) {
				password.pop_back();
				cout << "\b \b"; // Стираем звёздочку в консоли
			}
		}
		else if (ch == 0 || ch == -32) {
			// Обработка стрелок и служебных клавиш, чтобы они не ломали ввод
			_getch();
		}
		else {
			password += ch;
			cout << '*'; // Сразу рисуем звёздочку
		}
	}
	cout << endl; // Переходим на новую строку после Enter
	return password;
}

static uint64_t mix64(uint64_t x) {
	x ^= x >> 30;
	x *= 0xbf58476d1ce4e5b9ULL;
	x ^= x >> 27;
	x *= 0x94d049bb133111ebULL;
	x ^= x >> 31;
	return x;
}

string generateSalt() {
	static const char hexDigits[] = "0123456789abcdef";
	random_device rd;
	mt19937_64 gen(rd());
	uniform_int_distribution<uint64_t> dist;

	uint64_t rnd = dist(gen);
	string salt(16, '0');
	for (int i = 15; i >= 0; --i) {
		salt[i] = hexDigits[rnd & 0x0FULL];
		rnd >>= 4;
	}
	return salt;
}

string Hash(const string& password, const string& salt) {
	constexpr uint64_t FNV_OFFSET = 14695981039346656037ULL;
	constexpr uint64_t FNV_PRIME = 1099511628211ULL;
	constexpr uint64_t DOMAIN_MIX = 0x9e3779b97f4a7c15ULL;

	uint64_t h1 = FNV_OFFSET;
	uint64_t h2 = FNV_OFFSET ^ DOMAIN_MIX;

	for (unsigned char ch : salt) {
		h1 ^= static_cast<uint64_t>(ch);
		h1 *= FNV_PRIME;
		h2 = mix64(h2 ^ static_cast<uint64_t>(ch));
	}

	for (unsigned char ch : password) {
		h1 ^= static_cast<uint64_t>(ch);
		h1 *= FNV_PRIME;

		h2 ^= static_cast<uint64_t>(ch) + DOMAIN_MIX;
		h2 *= FNV_PRIME;
	}

	h1 = mix64(h1 ^ static_cast<uint64_t>(password.size() * 1315423911ULL + salt.size()));
	h2 = mix64(h2 ^ (h1 >> 19));

	uint64_t finalHash = mix64(h1 ^ h2);

	static const char hexDigits[] = "0123456789abcdef";
	string result(16, '0');
	for (int i = 15; i >= 0; --i) {
		result[i] = hexDigits[finalHash & 0x0FULL];
		finalHash >>= 4;
	}
	return result;
}

string Hash(string password) {
	return Hash(password, "");
}

// Занят ли логин
static bool loginExists(sql::Connection* con, const string& login) {
	try {
		unique_ptr<sql::PreparedStatement> ps(con->prepareStatement("SELECT COUNT(*) FROM users WHERE login = ?"));
		ps->setString(1, login);
		unique_ptr<sql::ResultSet> res(ps->executeQuery());
		return res->next() && res->getInt(1) > 0;
	}
	catch (sql::SQLException& e) {
		throw StorageException(string("Ошибка проверки логина: ") + e.what());
	}
}

// Занят ли телефон
static bool phoneExists(sql::Connection* con, const string& phone) {
	try {
		unique_ptr<sql::PreparedStatement> ps(con->prepareStatement("SELECT COUNT(*) FROM users WHERE phone = ?"));
		ps->setString(1, phone);
		unique_ptr<sql::ResultSet> res(ps->executeQuery());
		return res->next() && res->getInt(1) > 0;
	}
	catch (sql::SQLException& e) {
		throw StorageException(string("Ошибка проверки телефона: ") + e.what());
	}
}

User authorization(sql::Connection* con) {
	SetConsoleCP(65001);
	SetConsoleOutputCP(65001);
	system("cls");
	cout << "---АВТОРИЗАЦИЯ---\n";

	string login = readLineRaw("Логин: ");
	if (login.empty()) {
		throw InputValidationException("Логин не может быть пустым!");
	}
	cout << "Пароль: ";
	string password = getPasswordWindows();
	if (password.empty()) {
		throw InputValidationException("Пароль не может быть пустым!");
	}

	try {
		con->setSchema("logins");
		unique_ptr<sql::PreparedStatement> pstmt(
			con->prepareStatement("SELECT id, password_hash, password_salt, user_rights, name, surname, phone, is_blocked, created_at FROM users WHERE login = ?")
		);
		pstmt->setString(1, login);
		unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

		if (!res->next()) {
			throw InputValidationException("Неверный логин или пароль!");
		}
		string storedHash = res->getString("password_hash").c_str();
		string salt = res->getString("password_salt").c_str();
		if (Hash(password, salt) != storedHash) {
			throw InputValidationException("Неверный логин или пароль!");
		}
		if (res->getBoolean("is_blocked")) {
			throw AccessDeniedException("Аккаунт заблокирован. Обратитесь к администратору.");
		}
		return User(
			res->getInt("id"),
			login.c_str(),
			storedHash.c_str(),
			salt.c_str(),
			res->getString("user_rights").c_str(),
			res->getString("name").c_str(),
			res->getString("surname").c_str(),
			res->getString("phone").c_str(),
			res->getString("created_at").c_str()
		);
	}
	catch (sql::SQLException& e) {
		throw StorageException(string("Ошибка входа: ") + e.what());
	}
}

void registerUser(sql::Connection* con) {
	SetConsoleCP(65001);
	SetConsoleOutputCP(65001);
	system("cls");
	cout << "---РЕГИСТРАЦИЯ НОВОГО ПОЛЬЗОВАТЕЛЯ---\n";

	string surname = readPersonName("Фамилия: ", "Фамилия может содержать только буквы и пробелы, попробуйте ещё раз!");
	string name = readPersonName("Имя: ", "Имя может содержать только буквы и пробелы, попробуйте ещё раз!");
	string login = readLineRaw("Логин: ");
	cout << "Пароль: ";
	string password = getPasswordWindows();
	cout << "Повторите пароль: ";
	string password2 = getPasswordWindows();
	string phone = readLineRaw("Номер телефона (+375 и 9 цифр): ");

	if (login.empty() || password.empty()) {
		throw InputValidationException("Все поля должны быть заполнены!");
	}
	if (password != password2) {
		throw InputValidationException("Пароли не совпадают!");
	}
	if (!isValidPhone(phone)) {
		throw InputValidationException("Телефон должен быть в формате +375 и 9 цифр!");
	}

	con->setSchema("logins");
	if (loginExists(con, login)) {
		throw InputValidationException("Этот логин уже занят!");
	}
	if (phoneExists(con, phone)) {
		throw InputValidationException("Этот телефон уже зарегистрирован!");
	}

	string salt = generateSalt();
	string passHash = Hash(password, salt);

	try {
		unique_ptr<sql::PreparedStatement> pstmt(
			con->prepareStatement("INSERT INTO users (login, password_hash, password_salt, user_rights, name, surname, phone, is_blocked, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)")
		);
		pstmt->setString(1, login);
		pstmt->setString(2, passHash);
		pstmt->setString(3, salt);
		pstmt->setString(4, string("Client"));
		pstmt->setString(5, name);
		pstmt->setString(6, surname);
		pstmt->setString(7, phone);
		pstmt->setBoolean(8, false);
		pstmt->setString(9, getSqlDateTime());
		pstmt->executeUpdate();
	}
	catch (sql::SQLException& e) {
		throw StorageException(string("Ошибка регистрации: ") + e.what());
	}

	recordAction("Пользователь", "Зарегистрирован клиент: " + surname + " " + name + " (логин: " + login + ")");
	UI::UIManager::printSuccess("Регистрация прошла успешно! Теперь войдите в систему.");
	system("pause");
}