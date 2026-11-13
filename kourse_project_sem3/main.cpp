#include <mysql/jdbc.h>
#include <iostream>
#include <windows.h>
#include <string>
#include <cmath>
#include <map>
#include <memory>
#include <vector>
#include <algorithm>
#include "menuItem.h"
#include "user.h"
#include "authorization.h"
#include "restaurant.h"
#include "bd.h"
#include "ui.h"

void menuClient(User);
void menuCourier();
void menuAdmin();
void handleRestaurantMenu(Restaurant* restaurant, sql::Connection* con);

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
			else break;
		}
		else {
			registerUser(connectToDatabase().get());
		}
	}
	string rights = user.getRights();
	if (rights == "Admin") menuAdmin();
	else if (rights == "Client") menuClient(user);
	else if (rights == "Courier") menuCourier();
	return 0;
}

void menuClient(User user) {
	system("cls");
	cout << "Добро пожаловать в систему, " << user.getFullName() << "!\n";
	UIManager::printMenuHeader("Меню клиента");

	vector<Restaurant> restaurants = getRestaurants(connectToDatabase().get());
	vector<Restaurant*> restaurantPtrs;
	for (auto& r : restaurants) {
		restaurantPtrs.push_back(&r);
	}

	while (1) {
		UIManager::printRestaurantsTable(restaurantPtrs);
		cout << "\n=== КОМАНДЫ ===\n";
		cout << "[1-" << restaurantPtrs.size() << "] - Выбрать ресторан по номеру\n";
		cout << "[s10] - Сортировать по имени (возр)\n";
		cout << "[s11] - Сортировать по имени (убыв)\n";
		cout << "[s20] - Сортировать по рейтингу (возр)\n";
		cout << "[s21] - Сортировать по рейтингу (убыв)\n";
		cout << "[0] - Выход\n";
		cout << "\nВаш выбор: ";

		string input;
		cin >> input;

		if (input == "0") {
			break;
		}
		else if (input.length() == 3 && input[0] == 's') {
			if (input == "s10") {
				sort(restaurantPtrs.begin(), restaurantPtrs.end(), [](Restaurant* a, Restaurant* b) { return a->cmp10(*b); });
			}
			else if (input == "s11") {
				sort(restaurantPtrs.begin(), restaurantPtrs.end(), [](Restaurant* a, Restaurant* b) { return a->cmp11(*b); });
			}
			else if (input == "s20") {
				sort(restaurantPtrs.begin(), restaurantPtrs.end(), [](Restaurant* a, Restaurant* b) { return a->cmp20(*b); });
			}
			else if (input == "s21") {
				sort(restaurantPtrs.begin(), restaurantPtrs.end(), [](Restaurant* a, Restaurant* b) { return a->cmp21(*b); });
			}
		}
		else {
			try {
				int choice = stoi(input);
				if (choice > 0 && choice <= (int)restaurantPtrs.size()) {
					handleRestaurantMenu(restaurantPtrs[choice - 1], connectToDatabase().get());
				}
				else {
					cout << "\n[!] Неверный номер ресторана!\n";
					system("pause");
				}
			}
			catch (...) {
				cout << "\n[!] Ошибка при вводе!\n";
				system("pause");
			}
		}
		system("cls");
		UIManager::printMenuHeader("Меню клиента");
	}
}

void menuAdmin() {
	system("cls");
	UIManager::printMenuHeader("Меню администратора");

	while (1) {
		UIManager::printMenuItem(1, "Управление ресторанами");
		UIManager::printMenuItem(2, "Управление пользователями");
		UIManager::printMenuItem(3, "Статистика");
		UIManager::printMenuItem(0, "Выход");
		cout << "\nВаш выбор: ";
		int choice;
		cin >> choice;

		if (choice == 0) break;
	}
}

void menuCourier() {
	system("cls");
	UIManager::printMenuHeader("Меню курьера");

	while (1) {
		UIManager::printMenuItem(1, "Текущие доставки");
		UIManager::printMenuItem(2, "История доставок");
		UIManager::printMenuItem(3, "Профиль");
		UIManager::printMenuItem(0, "Выход");
		cout << "\nВаш выбор: ";
		int choice;
		cin >> choice;

		if (choice == 0) break;
	}
}

// Функция работы с меню ресторана и корзиной
// Функция работы с меню ресторана и корзиной
void handleRestaurantMenu(Restaurant* restaurant, sql::Connection* con) {
	vector<unique_ptr<MenuItem>> menuItems;
	try {
		con->setSchema("logins");
		unique_ptr<sql::PreparedStatement> pstmt(
			con->prepareStatement("SELECT * FROM dishes WHERE restaurant_id = ?")
		);
		pstmt->setInt(1, restaurant->getId());
		unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

		while (res->next()) {
			auto item = MenuItemFactory::createFromResultSet(res.get());
			if (item) {
				menuItems.push_back(move(item));
			}
		}
	}
	catch (sql::SQLException& e) {
		UIManager::printError(string("Ошибка загрузки меню: ") + e.what());
		system("pause");
		return;
	}

	// Корзина: ключ = dish_id, значение = количество
	map<int, int> cart;

	while (true) {
		system("cls");
		UIManager::printMenuHeader("Меню: " + restaurant->getName());

		if (menuItems.empty()) {
			cout << "В этом ресторане пока нет блюд.\n";
		}
		else {
			UIManager::printDishesTable(menuItems);
		}

		cout << "\n=== КОМАНДЫ ===\n";
		if (!menuItems.empty()) {
			cout << "[1-" << menuItems.size() << "] - Посмотреть полную информацию и добавить в заказ\n";
			cout << "[s] - Открыть меню сортировки\n";
		}
		cout << "[c] - Просмотреть и редактировать мой заказ (в корзине позиций: " << cart.size() << ")\n";
		cout << "[0] - Назад к выбору ресторана\n";
		cout << "\nВаш выбор: ";

		string input;
		cin >> input;

		if (input == "0") {
			break;
		}
		else if (input == "c" || input == "C") {
			// Подменю просмотра и редактирования корзины
			while (true) {
				system("cls");
				UIManager::printMenuHeader("Ваш текущий заказ");

				if (cart.empty()) {
					cout << "Корзина пуста.\n\n";
					system("pause");
					break;
				}

				double totalSum = 0.0;
				vector<int> cartDishIds;
				int index = 1;

				for (const auto& pair : cart) {
					int dishId = pair.first;
					int qty = pair.second;

					for (const auto& item : menuItems) {
						if (item->getId() == dishId) {
							double itemTotal = item->getPrice() * qty;
							totalSum += itemTotal;
							cartDishIds.push_back(dishId);
							cout << "[" << index++ << "] " << item->getName()
								<< " — " << qty << " шт. x " << item->getPrice()
								<< " BYN = " << itemTotal << " BYN\n";
							break;
						}
					}
				}
				cout << "----------------------------------------\n";
				cout << "ИТОГО: " << totalSum << " BYN\n\n";

				cout << "=== ДЕЙСТВИЯ С ЗАКАЗОМ ===\n";
				cout << "[1-" << cartDishIds.size() << "] - Изменить количество / Удалить позицию\n";
				cout << "[clear] - Очистить весь заказ\n";
				cout << "[0] - Вернуться в меню ресторана\n";
				cout << "\nВаш выбор: ";

				string cartInput;
				cin >> cartInput;

				if (cartInput == "0") {
					break;
				}
				else if (cartInput == "clear") {
					cart.clear();
					UIManager::printSuccess("Корзина полностью очищена!");
					system("pause");
					break;
				}
				else {
					try {
						int itemIdx = stoi(cartInput);
						if (itemIdx > 0 && itemIdx <= (int)cartDishIds.size()) {
							int targetDishId = cartDishIds[itemIdx - 1];
							cout << "Введите новое количество (введите 0, чтобы удалить позицию): ";
							int newQty;
							cin >> newQty;

							if (cin.fail()) {
								cin.clear();
								cin.ignore(1000, '\n');
								UIManager::printError("Некорректный ввод числа!");
							}
							else if (newQty <= 0) {
								cart.erase(targetDishId);
								UIManager::printSuccess("Позиция удалена из заказа.");
							}
							else {
								cart[targetDishId] = newQty;
								UIManager::printSuccess("Количество обновлено.");
							}
						}
						else {
							UIManager::printError("Неверный номер позиции!");
						}
					}
					catch (...) {
						UIManager::printError("Неверная команда!");
					}
					system("pause");
				}
			}
		}
		else if (input == "s" || input == "S") {
			// Отдельное подменю сортировки
			while (true) {
				system("cls");
				UIManager::printMenuHeader("Сортировка меню");
				cout << "[1] По названию (А-Я)\n";
				cout << "[2] По названию (Я-А)\n";
				cout << "[3] По цене (сначала дешевле)\n";
				cout << "[4] По цене (сначала дороже)\n";
				cout << "[5] По весу/объему (возрастание)\n";
				cout << "[6] По весу/объему (убывание)\n";
				cout << "[7] По типу блюда (А-Я)\n";
				cout << "[8] По типу блюда (Я-А)\n";
				cout << "[0] Назад в меню\n";
				cout << "\nВаш выбор сортировки: ";

				string sortInput;
				cin >> sortInput;

				if (sortInput == "0") {
					break;
				}
				else if (sortInput == "1") {
					sort(menuItems.begin(), menuItems.end(), [](const unique_ptr<MenuItem>& a, const unique_ptr<MenuItem>& b) {
						return a->getName() < b->getName();
						});
					UIManager::printSuccess("Меню отсортировано по названию (А-Я)");
					system("pause");
					break;
				}
				else if (sortInput == "2") {
					sort(menuItems.begin(), menuItems.end(), [](const unique_ptr<MenuItem>& a, const unique_ptr<MenuItem>& b) {
						return a->getName() > b->getName();
						});
					UIManager::printSuccess("Меню отсортировано по названию (Я-А)");
					system("pause");
					break;
				}
				else if (sortInput == "3") {
					sort(menuItems.begin(), menuItems.end(), [](const unique_ptr<MenuItem>& a, const unique_ptr<MenuItem>& b) {
						return a->getPrice() < b->getPrice();
						});
					UIManager::printSuccess("Меню отсортировано по цене (возрастание)");
					system("pause");
					break;
				}
				else if (sortInput == "4") {
					sort(menuItems.begin(), menuItems.end(), [](const unique_ptr<MenuItem>& a, const unique_ptr<MenuItem>& b) {
						return a->getPrice() > b->getPrice();
						});
					UIManager::printSuccess("Меню отсортировано по цене (убывание)");
					system("pause");
					break;
				}
				else if (sortInput == "5") {
					sort(menuItems.begin(), menuItems.end(), [](const unique_ptr<MenuItem>& a, const unique_ptr<MenuItem>& b) {
						return a->getWeightOrVolume() < b->getWeightOrVolume();
						});
					UIManager::printSuccess("Меню отсортировано по весу/объему (возрастание)");
					system("pause");
					break;
				}
				else if (sortInput == "6") {
					sort(menuItems.begin(), menuItems.end(), [](const unique_ptr<MenuItem>& a, const unique_ptr<MenuItem>& b) {
						return a->getWeightOrVolume() > b->getWeightOrVolume();
						});
					UIManager::printSuccess("Меню отсортировано по весу/объему (убывание)");
					system("pause");
					break;
				}
				else if (sortInput == "7") {
					sort(menuItems.begin(), menuItems.end(), [](const unique_ptr<MenuItem>& a, const unique_ptr<MenuItem>& b) {
						return a->getItemTypeRus() < b->getItemTypeRus();
						});
					UIManager::printSuccess("Меню отсортировано по типу (А-Я)");
					system("pause");
					break;
				}
				else if (sortInput == "8") {
					sort(menuItems.begin(), menuItems.end(), [](const unique_ptr<MenuItem>& a, const unique_ptr<MenuItem>& b) {
						return a->getItemTypeRus() > b->getItemTypeRus();
						});
					UIManager::printSuccess("Меню отсортировано по типу (Я-А)");
					system("pause");
					break;
				}
				else {
					UIManager::printError("Неверный выбор сортировки!");
					system("pause");
				}
			}
		}
		else {
			// Пользователь выбрал блюдо по номеру из таблицы
			try {
				int choice = stoi(input);
				if (choice > 0 && choice <= (int)menuItems.size()) {
					system("cls");
					menuItems[choice - 1]->displayFullInfo();

					cout << "\nСколько штук добавить в заказ? (0 - отмена): ";
					int qty;
					cin >> qty;

					if (cin.fail()) {
						cin.clear();
						cin.ignore(1000, '\n');
						UIManager::printError("Ошибка ввода количества!");
					}
					else if (qty > 0) {
						int dishId = menuItems[choice - 1]->getId();
						cart[dishId] += qty;
						UIManager::printSuccess("Добавлено в заказ (" + to_string(qty) + " шт.)!");
					}
					else {
						cout << "\nДобавление отменено.\n";
					}
				}
				else {
					UIManager::printError("Неверный номер блюда!");
				}
			}
			catch (...) {
				UIManager::printError("Ошибка при вводе команды!");
			}
			system("pause");
		}
	}
}