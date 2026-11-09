#include <mysql/jdbc.h>
#include <iostream>
#include <windows.h>
#include <string>
#include "user.h"
#include "authorization.h"
#include "bd.h"

int main() {
	SetConsoleCP(65001);
	SetConsoleOutputCP(65001);
	User user(1);
	while (1) {
		cout << "ДОБРО ПОЖАЛОВАТЬ В СИСТЕМУ АВТОРИЗАЦИИ!\n";
		cout << "1. Войти в систему\n";
		cout << "2. Регистрация в системе\n";
		int choice;
		cin >> choice;
		if (choice == 1) {
			for (int i = 0; i < 3; ++i) {
				user = authorization(connectToDatabase().get());
				if (user.getId() != -1) break;
			}
			if (user.getId() == -1) {
				cout << "У вас не получилось войти в систему, досвидания!!";
				return 0;
			}
				
		}
		else {
			registerUser(connectToDatabase().get());
		}

	}
	//registerUser(connectToDatabase().get());
	//authorization(connectToDatabase().get());
	return 0;
}