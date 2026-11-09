#include <iostream>
#include <fstream>
#include <mysql/jdbc.h>
#include <windows.h>
#include <string>
#include <chrono>
#include <format>
#include "authorization.h"
#include "user.h"
#include <conio.h>

using namespace std;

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

User authorization(sql::Connection* con) {
    SetConsoleCP(65001);
    SetConsoleOutputCP(65001);
    system("cls");
    try {
        con->setSchema("logins");
        unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT id, user_rights, name, surname, phone, is_blocked, created_at FROM users WHERE login = ? AND password_hash = ?")
        );
        string login, password;
        cout << "---АВТОРИЗАЦИЯ---\n";
        cout << "Логин: ";
        cin >> login;
        cin.ignore(1000, '\n');
        cout << "Пароль: ";
        password = getPasswordWindows();
        pstmt->setString(1, login);
        pstmt->setString(2, Hash(password));
        unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        if (res->next()) {
			if (res->getBoolean("is_blocked")) {
				cout << "Ваш аккаунт заблокирован. Обратитесь к администратору.\n";
				return User(-1);
			}
			cout << "Добро пожаловать, " << res->getString("name") << " " << res->getString("surname") << "!\n";
			return User(res->getInt("id"), login.c_str(), Hash(password).c_str(), res->getString("user_rights").c_str(), res->getString("name").c_str(), res->getString("surname").c_str(), res->getString("phone").c_str(), res->getString("created_at").c_str());
        }
        else {
            return User(-1);
        }
    }
    catch (sql::SQLException& e) {
        cerr << " Ошибка MySQL: " << e.what() << std::endl;
        cerr << " Код ошибки: " << e.getErrorCode() << std::endl;
        return User(-1);
    }
}

void registerUser(sql::Connection* con) {  // ✓ Исправлено имя функции
    SetConsoleCP(65001);
    SetConsoleOutputCP(65001);
    try {
        con->setSchema("logins");
        unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT INTO users (login, password_hash, user_rights, name, surname, phone, is_blocked, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?)")
        );
        string name, surname, login, password, password_hash, phone;
        system("cls");
        cout << "---РЕГИСТРАЦИЯ НОВОГО ПОЛЬЗОВАТЕЛЯ---\n";
        cout << "Фамилия: ";
        cin >> surname;
        cout << "Имя: ";
        cin >> name;
        cout << "Логин: ";
        cin >> login;
        cin.ignore(10000, '\n');
        cout << "Пароль: ";
        password = getPasswordWindows();
        cout << "Номер телефона: ";
        cin >> phone;
        password_hash = Hash(password);
        string date = getSqlDateTime();

        pstmt->setString(1, login);
        pstmt->setString(2, password_hash);
        pstmt->setString(3, string("Client"));
        pstmt->setString(4, name);
        pstmt->setString(5, surname);
        pstmt->setString(6, phone);
        pstmt->setBoolean(7, false);
        pstmt->setString(8, date);
        pstmt->executeUpdate();
    }
    catch (sql::SQLException& e) {
        std::cerr << " Ошибка MySQL: " << e.what() << std::endl;
        std::cerr << " Код ошибки: " << e.getErrorCode() << std::endl;
    }
}

string Hash(string password) {
	hash<string> hasher;
	return to_string(hasher(password));
}