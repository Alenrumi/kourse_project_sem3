#include <iostream>
#include <fstream>
#include <mysql/jdbc.h>
#include <windows.h>
#include <string>
#include "authorization.h"
#include "user.h"
#include <conio.h>

using namespace std;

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

User authorisation(sql::Connection* con) {
    try {
        con->setSchema("logins");
        unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT id, user_rights, name, surname, phone, is_blocked, created_at FROM logins WHERE login = ? AND password_hash = ?")
        );
        string login, password, password_hash;
        cout << "---АВТОРИЗАЦИЯ---\n";

    }
    catch (sql::SQLException& e) {
        cerr << " Ошибка MySQL: " << e.what() << std::endl;
        cerr << " Код ошибки: " << e.getErrorCode() << std::endl;
    }
}

void registerу(sql::Connection* con) {
	SetConsoleCP(65001);
	SetConsoleOutputCP(65001);
    try {
		con->setSchema("logins");
        unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT INTO users (login, password_hash, user_rights, name, surname, phone, is_blocked) VALUES (?, ?, ?, ?, ?, ?, ?)")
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
		pstmt->setString(1, login);
		pstmt->setString(2, password_hash);
        pstmt->setString(3, string("Client"));
        pstmt->setString(4, name);
        pstmt->setString(5, surname);
        pstmt->setString(6, phone);
        pstmt->setBoolean(7, false);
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