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
#include "order.h" // Подключаем наш новый класс заказов

// Структура для отображения информации о заказе в таблице
struct OrderBrief {
	int orderId;
	string restaurantName;
	string status;
	double totalPrice;
	string createdAt;
	string deliveryAddress;
};

struct CourierOrderInfo {
	int orderId;
	string restaurantName;
	string restaurantAddress;
	string clientFullName;
	string clientPhone;
	string deliveryAddress;
	double totalPrice;
	string createdAt;
	string status;
};

void menuClient(User user);
void menuCourier(User user);
void menuAdmin();
void handleRestaurantMenu(Restaurant* restaurant, sql::Connection* con, int clientId);
void showOrderDetails(sql::Connection* con, int orderId);
void handleClientOrders(sql::Connection* con, int clientId, bool isActiveView);
double getOrderWeight(sql::Connection* con, int orderId);
void showCourierOrderDetails(sql::Connection* con, int orderId);
void handleWaitingOrders(sql::Connection* con, int courierId);
void handleCourierHistory(sql::Connection* con, int courierId);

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
	else if (rights == "Courier") menuCourier(user);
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
		cout << "[a] - Активные заказы\n";
		cout << "[h] - История заказов\n";
		cout << "[s10] - Сортировать рестораны по имени (возр)\n";
		cout << "[s11] - Сортировать рестораны по имени (убыв)\n";
		cout << "[s20] - Сортировать рестораны по рейтингу (возр)\n";
		cout << "[s21] - Сортировать рестораны по рейтингу (убыв)\n";
		cout << "[0] - Выход\n";
		cout << "\nВаш выбор: ";

		string input;
		cin >> input;

		if (input == "0") {
			break;
		}
		else if (input == "a" || input == "A") {
			handleClientOrders(connectToDatabase().get(), user.getId(), true);
		}
		else if (input == "h" || input == "H") {
			handleClientOrders(connectToDatabase().get(), user.getId(), false);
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
					// Передаем id текущего пользователя (user.getId())
					handleRestaurantMenu(restaurantPtrs[choice - 1], connectToDatabase().get(), user.getId());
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

// Функция работы с меню ресторана и корзиной
void handleRestaurantMenu(Restaurant* restaurant, sql::Connection* con, int clientId) {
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
			bool exitToMenu = false;
			while (!exitToMenu) {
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
				cout << "[o] - Подтвердить и оформить заказ\n";
				cout << "[clear] - Очистить весь заказ\n";
				cout << "[0] - Вернуться в меню ресторана\n";
				cout << "\nВаш выбор: ";

				string cartInput;
				cin >> cartInput;

				if (cartInput == "0") {
					break;
				}
				else if (cartInput == "o" || cartInput == "O") {
					// Финальное оформление заказа
					cin.ignore(1000, '\n');
					string address;
					cout << "\nВведите адрес доставки: ";
					getline(cin, address);

					if (address.empty()) {
						UIManager::printError("Адрес доставки не может быть пустым!");
						system("pause");
						continue;
					}

					// Создаем объект заказа и сохраняем в базу
					Order newOrder(clientId, restaurant->getId(), address, totalSum, cart);
					if (newOrder.saveToDatabase(con)) {
						UIManager::printSuccess("Заказ успешно оформлен! Номер заказа: #" + to_string(newOrder.getOrderId()));
						cart.clear(); // Очищаем корзину
						system("pause");
						return; // Сразу выходим из меню ресторана обратно к списку ресторанов!
					}
					else {
						UIManager::printError("Не удалось сохранить заказ в базу данных.");
						system("pause");
					}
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

void showOrderDetails(sql::Connection* con, int orderId) {
	try {
		unique_ptr<sql::PreparedStatement> pstmt(
			con->prepareStatement(
				"SELECT d.name, oi.quantity, d.price "
				"FROM order_items oi "
				"JOIN dishes d ON oi.dish_id = d.dish_id "
				"WHERE oi.order_id = ?"
			)
		);
		pstmt->setInt(1, orderId);
		unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

		system("cls");
		UIManager::printMenuHeader("Состав заказа #" + to_string(orderId));
		// Скорректируем шапку таблицы для красоты:
		cout << "+-----------------------------------+----------+------------+------------+\n";
		cout << "| Название блюда                    | Кол-во   | Цена       | Сумма      |\n";
		cout << "+-----------------------------------+----------+------------+------------+\n";

		while (res->next()) {
			string name = res->getString("name");
			int qty = res->getInt("quantity");
			double price = res->getDouble("price");
			double sum = qty * price;

			string qtyStr = to_string(qty) + " шт.";

			stringstream ssPrice, ssSum;
			ssPrice << fixed << setprecision(2) << price << " BYN";
			ssSum << fixed << setprecision(2) << sum << " BYN";

			cout << "| " << UIManager::padRight(name, 33)
				<< " | " << UIManager::padRight(qtyStr, 8)
				<< " | " << UIManager::padRight(ssPrice.str(), 10)
				<< " | " << UIManager::padRight(ssSum.str(), 10) << " |\n";
		}
		cout << "+-----------------------------------+----------+------------+------------+\n\n";
	}
	catch (sql::SQLException& e) {
		UIManager::printError(string("Ошибка при загрузке состава заказа: ") + e.what());
	}
	system("pause");
}

// Универсальная функция для просмотра активных или завершенных заказов
void handleClientOrders(sql::Connection* con, int clientId, bool isActiveView) {
	while (true) {
		vector<OrderBrief> orders;
		try {
			string query = "";
			if (isActiveView) {
				// Активные: Новый, В доставке
				query = "SELECT o.order_id, r.name as rest_name, o.status, o.total_price, o.created_at, o.delivery_address "
					"FROM orders o JOIN restaurants r ON o.restaurant_id = r.restaurant_id "
					"WHERE o.client_id = ? AND o.status IN ('Новый', 'В доставке') ORDER BY o.created_at DESC";
			}
			else {
				// Завершенные: Доставлен, Отменен
				query = "SELECT o.order_id, r.name as rest_name, o.status, o.total_price, o.created_at, o.delivery_address "
					"FROM orders o JOIN restaurants r ON o.restaurant_id = r.restaurant_id "
					"WHERE o.client_id = ? AND o.status IN ('Доставлен', 'Отменен') ORDER BY o.created_at DESC";
			}

			unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(query));
			pstmt->setInt(1, clientId);
			unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

			while (res->next()) {
				OrderBrief ob;
				ob.orderId = res->getInt("order_id");
				ob.restaurantName = res->getString("rest_name");
				ob.status = res->getString("status");
				ob.totalPrice = res->getDouble("total_price");
				ob.createdAt = res->getString("created_at");
				ob.deliveryAddress = res->getString("delivery_address");
				orders.push_back(ob);
			}
		}
		catch (sql::SQLException& e) {
			UIManager::printError(string("Ошибка загрузки заказов: ") + e.what());
			system("pause");
			return;
		}

		system("cls");
		UIManager::printMenuHeader(isActiveView ? "Активные заказы" : "История заказов");

		if (orders.empty()) {
			cout << "У вас пока нет заказов в этом разделе.\n\n";
			system("pause");
			break;
		}

		// Вывод таблицы заказов
		cout << "+-----+----------+---------------------------+------------+------------+----------------+\n";
		cout << "| No  | ID Зак.  | Ресторан                  | Статус     | Сумма      | Дата           |\n";
		cout << "+-----+----------+---------------------------+------------+------------+----------------+\n";

		for (size_t i = 0; i < orders.size(); i++) {
			string noStr = "[" + to_string(i + 1) + "]";
			string idStr = "#" + to_string(orders[i].orderId);

			// Красивое форматирование суммы с 2 знаками после запятой
			stringstream ssPrice;
			ssPrice << fixed << setprecision(2) << orders[i].totalPrice << " BYN";
			string priceStr = ssPrice.str();

			string dateStr = orders[i].createdAt.substr(0, 10);

			cout << "| " << UIManager::padRight(noStr, 3)
				<< " | " << UIManager::padRight(idStr, 8)
				<< " | " << UIManager::padRight(orders[i].restaurantName, 25)
				<< " | " << UIManager::padRight(orders[i].status, 10)
				<< " | " << UIManager::padRight(priceStr, 10) 
				<< " | " << UIManager::padRight(dateStr, 14) << " |\n";
		}
		cout << "+-----+----------+---------------------------+------------+------------+----------------+\n";

		cout << "\n=== КОМАНДЫ ===\n";
		cout << "[1-" << orders.size() << "] - Посмотреть состав заказа\n";
		if (isActiveView) {
			cout << "[c+номер] (например: c1) - Отменить активный заказ (если статус 'Новый')\n";
		}
		cout << "[0] - Назад в меню\n";
		cout << "\nВаш выбор: ";

		string input;
		cin >> input;

		if (input == "0") {
			break;
		}
		else if (isActiveView && input.length() > 1 && (input[0] == 'c' || input[0] == 'C')) {
			// Логика отмены заказа
			try {
				int idx = stoi(input.substr(1));
				if (idx > 0 && idx <= (int)orders.size()) {
					int targetOrderId = orders[idx - 1].orderId;
					string currentStatus = orders[idx - 1].status;

					if (currentStatus == "Новый") {
						// Меняем статус на 'Отменен'
						unique_ptr<sql::PreparedStatement> updateStmt(
							con->prepareStatement("UPDATE orders SET status = 'Отменен' WHERE order_id = ?")
						);
						updateStmt->setInt(1, targetOrderId);
						updateStmt->executeUpdate();
						UIManager::printSuccess("Заказ #" + to_string(targetOrderId) + " успешно отменен.");
					}
					else {
						UIManager::printError("Невозможно отменить заказ: он уже передан в доставку!");
					}
				}
				else {
					UIManager::printError("Неверный номер заказа!");
				}
			}
			catch (...) {
				UIManager::printError("Неверный формат команды отмены!");
			}
			system("pause");
		}
		else {
			try {
				int choice = stoi(input);
				if (choice > 0 && choice <= (int)orders.size()) {
					showOrderDetails(con, orders[choice - 1].orderId);
				}
				else {
					UIManager::printError("Неверный номер!");
					system("pause");
				}
			}
			catch (...) {
				UIManager::printError("Неверная команда!");
				system("pause");
			}
		}
	}
}

double getOrderWeight(sql::Connection* con, int orderId) {
	if (!con) return 0.0;
	try {
		unique_ptr<sql::PreparedStatement> pstmt(
			con->prepareStatement(
				"SELECT SUM(COALESCE(d.weight, d.volume, 0) * oi.quantity) as total_weight "
				"FROM order_items oi "
				"JOIN dishes d ON oi.dish_id = d.dish_id "
				"WHERE oi.order_id = ?"
			)
		);
		pstmt->setInt(1, orderId);
		unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
		if (res && res->next()) {
			if (!res->isNull("total_weight")) {
				return res->getDouble("total_weight");
			}
		}
	}
	catch (sql::SQLException& e) {
		std::cerr << "SQL Error in getOrderWeight: " << e.what() << endl;
	}
	catch (...) {}
	return 0.0;
}

// Детальный просмотр заказа для курьера (состав + контакты клиента)
void showCourierOrderDetails(sql::Connection* con, int orderId) {
	try {
		// Получаем общую информацию о клиенте и адресах
		unique_ptr<sql::PreparedStatement> pstmtOrder(
			con->prepareStatement(
				"SELECT r.name as rest_name, r.address as rest_address, "
				"u.name, u.surname, u.phone, o.delivery_address "
				"FROM orders o "
				"JOIN restaurants r ON o.restaurant_id = r.restaurant_id "
				"JOIN users u ON o.client_id = u.id "
				"WHERE o.order_id = ?"
			)
		);
		pstmtOrder->setInt(1, orderId);
		unique_ptr<sql::ResultSet> resOrder(pstmtOrder->executeQuery());

		system("cls");
		UIManager::printMenuHeader("Детали заказа #" + to_string(orderId));

		if (resOrder->next()) {
			cout << "Ресторан: " << resOrder->getString("rest_name") << " (" << resOrder->getString("rest_address") << ")\n";
			cout << "Клиент:   " << resOrder->getString("name") << " " << resOrder->getString("surname") << "\n";
			cout << "Телефон:  " << resOrder->getString("phone") << "\n";
			cout << "Адрес:    " << resOrder->getString("delivery_address") << "\n\n";
		}

		// Выводим состав блюд
		unique_ptr<sql::PreparedStatement> pstmtItems(
			con->prepareStatement(
				"SELECT d.name, oi.quantity, d.price "
				"FROM order_items oi "
				"JOIN dishes d ON oi.dish_id = d.dish_id "
				"WHERE oi.order_id = ?"
			)
		);
		pstmtItems->setInt(1, orderId);
		unique_ptr<sql::ResultSet> resItems(pstmtItems->executeQuery());

		cout << "+-----------------------------------+----------+------------+------------+\n";
		cout << "| Название блюда                    | Кол-во   | Цена       | Сумма      |\n";
		cout << "+-----------------------------------+----------+------------+------------+\n";

		while (resItems->next()) {
			string name = resItems->getString("name");
			int qty = resItems->getInt("quantity");
			double price = resItems->getDouble("price");
			double sum = qty * price;

			string qtyStr = to_string(qty) + " шт.";
			stringstream ssPrice, ssSum;
			ssPrice << fixed << setprecision(2) << price << " BYN";
			ssSum << fixed << setprecision(2) << sum << " BYN";

			cout << "| " << UIManager::padRight(name, 33)
				<< " | " << UIManager::padRight(qtyStr, 8)
				<< " | " << UIManager::padRight(ssPrice.str(), 10)
				<< " | " << UIManager::padRight(ssSum.str(), 10) << " |\n";
		}
		cout << "+-----------------------------------+----------+------------+------------+\n\n";
	}
	catch (sql::SQLException& e) {
		UIManager::printError(string("Ошибка при загрузке деталей: ") + e.what());
	}
	system("pause");
}

// Просмотр и взятие заказов в ожидании (статус 'Новый')
void handleWaitingOrders(sql::Connection* con, int courierId) {
	while (true) {
		vector<CourierOrderInfo> waitingOrders;
		try {
			unique_ptr<sql::PreparedStatement> pstmt(
				con->prepareStatement(
					"SELECT o.order_id, r.name as rest_name, r.address as rest_address, "
					"u.name, u.surname, u.phone, o.delivery_address, o.total_price, o.created_at "
					"FROM orders o "
					"JOIN restaurants r ON o.restaurant_id = r.restaurant_id "
					"JOIN users u ON o.client_id = u.id "
					"WHERE o.status = 'Новый' ORDER BY o.created_at ASC"
				)
			);
			unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

			while (res->next()) {
				CourierOrderInfo co;
				co.orderId = res->getInt("order_id");
				co.restaurantName = res->getString("rest_name");
				co.restaurantAddress = res->getString("rest_address");
				co.clientFullName = res->getString("name") + " " + res->getString("surname");
				co.clientPhone = res->getString("phone");
				co.deliveryAddress = res->getString("delivery_address");
				co.totalPrice = res->getDouble("total_price");
				co.createdAt = res->getString("created_at");
				waitingOrders.push_back(co);
			}
		}
		catch (sql::SQLException& e) {
			UIManager::printError(string("Ошибка загрузки заказов: ") + e.what());
			system("pause");
			return;
		}

		system("cls");
		UIManager::printMenuHeader("Доступные заказы в ожидании");

		if (waitingOrders.empty()) {
			cout << "В данный момент нет новых заказов для доставки.\n\n";
			system("pause");
			break;
		}

		cout << "+-----+----------+----------------------+----------------------+---------------------+\n";
		cout << "| No  | ID Зак.  | Ресторан             | Адрес доставки       | Вес / Сумма         |\n";
		cout << "+-----+----------+----------------------+----------------------+---------------------+\n";

		for (size_t i = 0; i < waitingOrders.size(); i++) {
			string noStr = "[" + to_string(i + 1) + "]";
			string idStr = "#" + to_string(waitingOrders[i].orderId);
			double weight = getOrderWeight(con, waitingOrders[i].orderId);

			stringstream ssInfo;
			ssInfo << fixed << setprecision(0) << weight << "г / " << setprecision(2) << waitingOrders[i].totalPrice << " BYN";

			cout << "| " << UIManager::padRight(noStr, 3)
				<< " | " << UIManager::padRight(idStr, 8)
				<< " | " << UIManager::padRight(waitingOrders[i].restaurantName, 20)
				<< " | " << UIManager::padRight(waitingOrders[i].deliveryAddress, 20)
				<< " | " << UIManager::padRight(ssInfo.str(), 19) << " |\n";
		}
		cout << "+-----+----------+----------------------+----------------------+---------------------+\n";

		cout << "\n=== КОМАНДЫ ===\n";
		cout << "[1-" << waitingOrders.size() << "] - Посмотреть полный состав и взять заказ\n";
		cout << "[0] - Назад\n";
		cout << "\nВаш выбор: ";

		string input;
		cin >> input;

		if (input == "0") {
			break;
		}
		else {
			try {
				int choice = stoi(input);
				if (choice > 0 && choice <= (int)waitingOrders.size()) {
					int targetOrderId = waitingOrders[choice - 1].orderId;
					showCourierOrderDetails(con, targetOrderId);

					cout << "Хотите взять этот заказ в доставку? (1 - Да, 0 - Нет): ";
					int confirm;
					cin >> confirm;

					if (confirm == 1) {
						// Закрепляем заказ за курьером и меняем статус
						unique_ptr<sql::PreparedStatement> updateStmt(
							con->prepareStatement("UPDATE orders SET status = 'В доставке', courier_id = ? WHERE order_id = ? AND status = 'Новый'")
						);
						updateStmt->setInt(1, courierId);
						updateStmt->setInt(2, targetOrderId);
						int affected = updateStmt->executeUpdate();

						if (affected > 0) {
							UIManager::printSuccess("Заказ #" + to_string(targetOrderId) + " успешно взят в доставку!");
							system("pause");
							return; // Возвращаемся в главное меню курьера, где теперь будет активный заказ
						}
						else {
							UIManager::printError("Не удалось взять заказ (возможно, его уже взял другой курьер).");
							system("pause");
						}
					}
				}
				else {
					UIManager::printError("Неверный номер заказа!");
					system("pause");
				}
			}
			catch (...) {
				UIManager::printError("Неверная команда!");
				system("pause");
			}
		}
	}
}

// История выполненных доставок и статистика
void handleCourierHistory(sql::Connection* con, int courierId) {
	vector<CourierOrderInfo> history;
	int totalDelivered = 0;
	double totalEarnings = 0.0;

	try {
		unique_ptr<sql::PreparedStatement> pstmt(
			con->prepareStatement(
				"SELECT o.order_id, r.name as rest_name, o.total_price, o.created_at, o.delivery_address "
				"FROM orders o "
				"JOIN restaurants r ON o.restaurant_id = r.restaurant_id "
				"WHERE o.courier_id = ? AND o.status = 'Доставлен' ORDER BY o.created_at DESC"
			)
		);
		pstmt->setInt(1, courierId);
		unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

		while (res->next()) {
			CourierOrderInfo co;
			co.orderId = res->getInt("order_id");
			co.restaurantName = res->getString("rest_name");
			co.deliveryAddress = res->getString("delivery_address");
			co.totalPrice = res->getDouble("total_price");
			co.createdAt = res->getString("created_at");
			history.push_back(co);

			totalDelivered++;
			totalEarnings += 5.0; // 5 BYN за каждый доставленный заказ
		}
	}
	catch (sql::SQLException& e) {
		UIManager::printError(string("Ошибка загрузки истории: ") + e.what());
		system("pause");
		return;
	}

	system("cls");
	UIManager::printMenuHeader("История доставок и статистика");

	cout << "=== СТАТИСТИКА ===\n";
	cout << "Успешно доставлено заказов: " << totalDelivered << "\n";
	cout << "Общий заработок (по 5 BYN):   " << fixed << setprecision(2) << totalEarnings << " BYN\n";
	cout << "------------------------------------------------------------\n\n";

	if (history.empty()) {
		cout << "У вас пока нет завершенных доставок.\n\n";
		system("pause");
		return;
	}

	cout << "+----------+----------------------+----------------------+-------------------+\n";
	cout << "| ID Зак.  | Ресторан             | Адрес доставки       | Дата оформления   |\n";
	cout << "+----------+----------------------+----------------------+-------------------+\n";

	for (const auto& item : history) {
		string idStr = "#" + to_string(item.orderId);
		string dateStr = item.createdAt.length() >= 16 ? item.createdAt.substr(0, 16) : item.createdAt;

		cout << "| " << UIManager::padRight(idStr, 8)
			<< " | " << UIManager::padRight(item.restaurantName, 20)
			<< " | " << UIManager::padRight(item.deliveryAddress, 20)
			<< " | " << UIManager::padRight(dateStr, 17) << " |\n";
	}
	cout << "+----------+----------------------+----------------------+-------------------+\n\n";
	system("pause");
}

// Главное меню курьера
void menuCourier(User courier) {
	while (true) {
		system("cls");
		UIManager::printMenuHeader("Меню курьера: " + courier.getFullName());

		// Получаем соединение с БД для этой итерации цикла
		auto con = connectToDatabase();
		if (!con) {
			UIManager::printError("Не удалось подключиться к базе данных!");
			system("pause");
			return;
		}

		// Проверяем, есть ли у курьера активный заказ в статусе 'В доставке'
		CourierOrderInfo activeOrder;
		bool hasActiveOrder = false;

		try {
			con->setSchema("logins"); // На всякий случай устанавливаем схему
			unique_ptr<sql::PreparedStatement> pstmt(
				con->prepareStatement(
					"SELECT o.order_id, r.name as rest_name, r.address as rest_address, "
					"u.name, u.surname, u.phone, o.delivery_address, o.total_price, o.created_at "
					"FROM orders o "
					"JOIN restaurants r ON o.restaurant_id = r.restaurant_id "
					"JOIN users u ON o.client_id = u.id "
					"WHERE o.courier_id = ? AND o.status = 'В доставке' LIMIT 1"
				)
			);
			pstmt->setInt(1, courier.getId());
			unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

			if (res->next()) {
				activeOrder.orderId = res->getInt("order_id");
				activeOrder.restaurantName = res->getString("rest_name");
				activeOrder.restaurantAddress = res->getString("rest_address");
				activeOrder.clientFullName = res->getString("name") + " " + res->getString("surname");
				activeOrder.clientPhone = res->getString("phone");
				activeOrder.deliveryAddress = res->getString("delivery_address");
				activeOrder.totalPrice = res->getDouble("total_price");
				activeOrder.createdAt = res->getString("created_at");
				hasActiveOrder = true;
			}
		}
		catch (sql::SQLException& e) {
			UIManager::printError(string("Ошибка проверки активного заказа: ") + e.what());
		}

		// Вывод интерфейса в зависимости от наличия активного заказа
		if (hasActiveOrder) {
			cout << "╔══════════════════════════════════════════════════════════╗\n";
			cout << "║               🔥 У ВАС ЕСТЬ АКТИВНЫЙ ЗАКАЗ 🔥            ║\n";
			cout << "╚══════════════════════════════════════════════════════════╝\n";
			cout << " Номер заказа:  #" << activeOrder.orderId << "\n";
			cout << " Ресторан:      " << activeOrder.restaurantName << " (" << activeOrder.restaurantAddress << ")\n";
			cout << " Клиент:        " << activeOrder.clientFullName << " (Тел: " << activeOrder.clientPhone << ")\n";
			cout << " Адрес отгрузки:" << activeOrder.deliveryAddress << "\n";
			cout << " Время создания:" << activeOrder.createdAt << "\n";
			cout << "------------------------------------------------------------\n";
			cout << "[1] - Посмотреть полный состав заказа\n";
			cout << "[2] - ЗАКАЗ ДОСТАВЛЕН (Завершить доставку)\n";
			cout << "[3] - История доставок и статистика\n";
			cout << "[0] - Выход из системы\n";
		}
		else {
			cout << "У вас нет активных заказов в работе.\n\n=== КОМАНДЫ ===\n";
			cout << "[1] - Посмотреть доступные заказы в ожидании\n";
			cout << "[2] - История доставок и статистика\n";
			cout << "[0] - Выход из системы\n";
		}

		cout << "\nВаш выбор: ";
		int choice;
		cin >> choice;

		if (cin.fail()) {
			cin.clear();
			cin.ignore(1000, '\n');
			UIManager::printError("Неверный ввод!");
			system("pause");
			continue;
		}

		if (choice == 0) {
			break;
		}
		else if (hasActiveOrder) {
			if (choice == 1) {
				// Используем con.get() вместо создания временного подключения!
				showCourierOrderDetails(con.get(), activeOrder.orderId);
			}
			else if (choice == 2) {
				cout << "Подтвердите, что заказ #" << activeOrder.orderId << " доставлен клиенту? (1 - Да, 0 - Отмена): ";
				int confirm;
				cin >> confirm;
				if (confirm == 1) {
					try {
						// Здесь con уже есть, используем его же или обновляем статус
						unique_ptr<sql::PreparedStatement> updateStmt(
							con->prepareStatement("UPDATE orders SET status = 'Доставлен' WHERE order_id = ? AND courier_id = ?")
						);
						updateStmt->setInt(1, activeOrder.orderId);
						updateStmt->setInt(2, courier.getId());
						updateStmt->executeUpdate();

						UIManager::printSuccess("Доставка успешно завершена! Заказ переведен в статус 'Доставлен'.");
					}
					catch (sql::SQLException& e) {
						UIManager::printError(string("Ошибка при завершении заказа: ") + e.what());
					}
					system("pause");
				}
			}
			else if (choice == 3) {
				// Передаем con.get()
				handleCourierHistory(con.get(), courier.getId());
			}
		}
		else {
			if (choice == 1) {
				// Передаем con.get()
				handleWaitingOrders(con.get(), courier.getId());
			}
			else if (choice == 2) {
				// Передаем con.get()
				handleCourierHistory(con.get(), courier.getId());
			}
		}
	}
}