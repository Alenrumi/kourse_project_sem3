#include <mysql/jdbc.h>
#include <iostream>
#include <windows.h>
#include <string>
#include <cmath>
#include <map>
#include <memory>
#include <vector>
#include <algorithm>
#include <cctype>
#include <sstream>
#include <iomanip>
#include "menuItem.h"
#include "user.h"
#include "authorization.h"
#include "restaurant.h"
#include "bd.h"
#include "admin.h"
#include "ui.h"
#include "order.h"
#include "exceptions.h"
#include "sorting.h"
#include "historyBuffer.h"
#include "exporter.h"

using namespace UI;

// Структура для отображения информации о заказе в таблице
struct OrderBrief {
	int restaurantId;
	int orderId;
	string restaurantName;
	string status;
	double totalPrice;
	string createdAt;
	string comment;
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
void handleRestaurantMenu(Restaurant* restaurant, sql::Connection* con, int clientId, const map<int, int>& initialCart = {});
void showOrderDetails(sql::Connection* con, int orderId, string);
void handleClientOrders(sql::Connection* con, int clientId, bool isActiveView);
double getOrderWeight(sql::Connection* con, int orderId);
void showCourierOrderDetails(sql::Connection* con, int orderId);
void handleWaitingOrders(sql::Connection* con, int courierId);
void handleCourierHistory(sql::Connection* con, int courierId);

// ====================== ВВОД И ОШИБКИ ======================

// Разбор целого числа из строки меню: при неверном вводе бросает InputValidationException
static int parseNumber(const string& text, const string& error = "Неверная команда!") {
	size_t pos = 0;
	int value = 0;
	try {
		value = stoi(text, &pos);
	}
	catch (const std::exception&) {
		throw InputValidationException(error);
	}
	if (pos != text.size()) {
		throw InputValidationException(error);
	}
	return value;
}

// Показ ошибки меню: заголовок зависит от типа исключения, затем пауза
static void reportError(const std::exception& e) {
	string title = "Ошибка: ";
	if (dynamic_cast<const StorageException*>(&e)) title = "Ошибка данных: ";
	else if (dynamic_cast<const InputValidationException*>(&e)) title = "Ошибка ввода: ";
	else if (dynamic_cast<const OrderException*>(&e)) title = "Ошибка заказа: ";
	else if (dynamic_cast<const AccessDeniedException*>(&e)) title = "Доступ запрещен: ";
	UIManager::printError(title + e.what());
	system("pause");
}

// Ошибка самой базы данных, которая не была переведена в StorageException
static void reportError(const sql::SQLException& e) {
	UIManager::printError(string("Ошибка базы данных: ") + e.what());
	system("pause");
}

// Смена пароля: сначала проверяем старый, затем новый вводим дважды
static void changePassword(sql::Connection* con, int userId) {
	system("cls");
	UIManager::printMenuHeader("Смена пароля");

	string storedHash;
	string storedSalt;
	try {
		unique_ptr<sql::PreparedStatement> ps(con->prepareStatement("SELECT password_hash, password_salt FROM users WHERE id = ?"));
		ps->setInt(1, userId);
		unique_ptr<sql::ResultSet> res(ps->executeQuery());
		if (!res->next()) {
			throw StorageException("Пользователь не найден.");
		}
		storedHash = res->getString("password_hash").c_str();
		storedSalt = res->getString("password_salt").c_str();
	}
	catch (sql::SQLException& e) {
		throw StorageException(string("Ошибка загрузки пароля: ") + e.what());
	}

	cout << "Текущий пароль: ";
	string current = getPasswordWindows();
	if (Hash(current, storedSalt) != storedHash) {
		throw InputValidationException("Неверный текущий пароль!");
	}

	cout << "\nНовый пароль: ";
	string p1 = getPasswordWindows();
	cout << "\nПовторите новый пароль: ";
	string p2 = getPasswordWindows();

	if (p1.empty()) {
		throw InputValidationException("Пароль не может быть пустым!");
	}
	if (p1 != p2) {
		throw InputValidationException("Пароли не совпадают!");
	}
	if (p1 == current) {
		throw InputValidationException("Новый пароль совпадает со старым!");
	}

	string newSalt = generateSalt();
	try {
		unique_ptr<sql::PreparedStatement> up(con->prepareStatement("UPDATE users SET password_hash = ?, password_salt = ? WHERE id = ?"));
		up->setString(1, Hash(p1, newSalt));
		up->setString(2, newSalt);
		up->setInt(3, userId);
		up->executeUpdate();
	}
	catch (sql::SQLException& e) {
		throw StorageException(string("Ошибка смены пароля: ") + e.what());
	}
	recordAction("Пользователь", "Пользователь ID #" + to_string(userId) + " сменил пароль");
	UIManager::printSuccess("Пароль изменен.");
	system("pause");
}

// Профиль клиента: ФИ, телефон и пароль
static void profileMenu(sql::Connection* con, int userId) {
	while (true) {
		string name, surname, phone, createdAt;
		try {
			unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
				"SELECT name, surname, phone, created_at FROM users WHERE id = ?"));
			ps->setInt(1, userId);
			unique_ptr<sql::ResultSet> res(ps->executeQuery());
			if (res->next()) {
				name = res->getString("name");
				surname = res->getString("surname");
				phone = res->getString("phone");
				createdAt = res->getString("created_at");
			}
		}
		catch (sql::SQLException& e) {
			throw StorageException(string("Ошибка загрузки профиля: ") + e.what());
		}

		system("cls");
		UIManager::printMenuHeader("Профиль");
		cout << "ФИ:                " << surname << " " << name << "\n";
		cout << "Телефон:           " << phone << "\n";
		cout << "Дата регистрации:  " << createdAt.substr(0, 10) << "\n";

		cout << "\n=== КОМАНДЫ ===\n";
		cout << "[1] - Изменить ФИ\n";
		cout << "[2] - Изменить телефон\n";
		cout << "[3] - Сменить пароль\n";
		cout << "[0] - Назад\n";

		string input = readLineRaw("\nВаш выбор: ");
		if (input == "0") {
			return;
		}

		try {
			if (input == "1") {
				string newName = readLineRaw("Новое имя: ");
				string newSurname = readLineRaw("Новая фамилия: ");
				if (!isValidPersonName(newName) || !isValidPersonName(newSurname)) {
					throw InputValidationException("Имя и фамилия могут содержать только буквы и пробелы!");
				}
				try {
					unique_ptr<sql::PreparedStatement> up(con->prepareStatement(
						"UPDATE users SET name = ?, surname = ? WHERE id = ?"));
					up->setString(1, newName);
					up->setString(2, newSurname);
					up->setInt(3, userId);
					up->executeUpdate();
				}
				catch (sql::SQLException& e) {
					throw StorageException(string("Ошибка сохранения: ") + e.what());
				}
				recordAction("Пользователь", "Клиент ID #" + to_string(userId) + " изменил ФИ на " + newSurname + " " + newName);
				UIManager::printSuccess("Имя и фамилия изменены.");
				system("pause");
			}
			else if (input == "2") {
				string newPhone = readLineRaw("Новый телефон (+375 и 9 цифр): ");
				if (!isValidPhone(newPhone)) {
					throw InputValidationException("Телефон должен быть в формате +375 и 9 цифр!");
				}
				try {
					unique_ptr<sql::PreparedStatement> chk(con->prepareStatement(
						"SELECT COUNT(*) FROM users WHERE phone = ? AND id <> ?"));
					chk->setString(1, newPhone);
					chk->setInt(2, userId);
					unique_ptr<sql::ResultSet> res(chk->executeQuery());
					if (res->next() && res->getInt(1) > 0) {
						throw InputValidationException("Этот телефон уже используется другим пользователем!");
					}
					unique_ptr<sql::PreparedStatement> up(con->prepareStatement(
						"UPDATE users SET phone = ? WHERE id = ?"));
					up->setString(1, newPhone);
					up->setInt(2, userId);
					up->executeUpdate();
				}
				catch (sql::SQLException& e) {
					throw StorageException(string("Ошибка сохранения: ") + e.what());
				}
				recordAction("Пользователь", "Клиент ID #" + to_string(userId) + " изменил телефон на " + newPhone);
				UIManager::printSuccess("Телефон изменен.");
				system("pause");
			}
			else if (input == "3") {
				changePassword(con, userId);
			}
			else {
				throw InputValidationException("Неверная команда!");
			}
		}
		catch (sql::SQLException& e) { reportError(e); }
		catch (const std::exception& e) { reportError(e); }
	}
}

int main() {
	SetConsoleCP(65001);
	SetConsoleOutputCP(65001);
	afterWriteHook() = []() {
		logExportError("Выгрузка запущена");
		try {
			auto con = connectToDatabase();
			if (!con) {
				logExportError("Выгрузка: нет подключения к БД");
				return;
			}
			exportAllToFiles(con.get());
		}
		catch (const std::exception& e) {
			logExportError(string("Выгрузка: ") + e.what());
		}
		catch (...) {
			logExportError("Выгрузка: неизвестная ошибка");
		}
		};
	User user(1);
	bool loggedIn = false;
	while (!loggedIn) {
		system("cls");
		cout << "ДОБРО ПОЖАЛОВАТЬ В СИСТЕМУ АВТОРИЗАЦИИ!\n";
		cout << "1. Войти в систему\n";
		cout << "2. Регистрация в системе\n";
		try {
			int choice = parseNumber(readLineRaw(""), "Неверный выбор!");
			if (choice == 1) {
				// Три попытки ввода логина и пароля
				for (int attempt = 1; attempt <= 3 && !loggedIn; ++attempt) {
					try {
						user = authorization(connectToDatabase().get());
						loggedIn = true;
					}
					catch (const AccessDeniedException& e) { reportError(e); break; }
					catch (const InputValidationException& e) { reportError(e); }
					catch (const std::exception& e) { reportError(e); break; }
				}
				if (!loggedIn) {
					cout << "У вас не получилось войти в систему, досвидания!!";
					return 0;
				}
			}
			else if (choice == 2) {
				registerUser(connectToDatabase().get());
			}
			else {
				throw InputValidationException("Неверный выбор!");
			}
		}
		catch (sql::SQLException& e) { reportError(e); }
		catch (const std::exception& e) { reportError(e); }
	}

	// Счетчик номеров заказов стартует после уже существующих заказов
	try {
		Order::initIdCounter(connectToDatabase().get());
	}
	catch (sql::SQLException& e) { reportError(e); }
	catch (const std::exception& e) { reportError(e); }

	syncFilesAfterWrite(); // первичная выгрузка файлов после входа
	string rights = user.getRights();
	if (rights == "Admin") menuAdmin(user.getId());
	else if (rights == "Client") menuClient(user);
	else if (rights == "Courier") menuCourier(user);
	return 0;
}

// ====================== ОЦЕНКА ЗАКАЗОВ ======================

// Доставленные, но ещё не оценённые заказы клиента
static vector<OrderBrief> loadRatableOrders(sql::Connection* con, int clientId) {
	vector<OrderBrief> orders;
	try {
		unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
			"SELECT o.order_id, o.restaurant_id, r.name AS rest_name, o.total_price, o.created_at "
			"FROM orders o JOIN restaurants r ON o.restaurant_id = r.restaurant_id "
			"WHERE o.client_id = ? AND o.status = 'Доставлен' AND o.is_rated = 0 AND r.is_active = 1 "
			"ORDER BY o.created_at DESC"));
		pstmt->setInt(1, clientId);
		unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
		while (res->next()) {
			OrderBrief ob;
			ob.orderId = res->getInt("order_id");
			ob.restaurantId = res->getInt("restaurant_id");
			ob.restaurantName = res->getString("rest_name");
			ob.totalPrice = res->getDouble("total_price");
			ob.createdAt = res->getString("created_at");
			orders.push_back(ob);
		}
	}
	catch (sql::SQLException& e) {
		throw StorageException(string("Ошибка загрузки заказов: ") + e.what());
	}
	return orders;
}

// Оценка доставленных заказов: клиент выбирает неоценённый заказ и ставит от 1 до 5 звёзд
void rateOrders(sql::Connection* con, int clientId) {
	while (true) {
		vector<OrderBrief> orders = loadRatableOrders(con, clientId);

		system("cls");
		UIManager::printMenuHeader("Оценка заказов");

		if (orders.empty()) {
			cout << "Нет доставленных заказов, которые можно оценить.\n\n";
			system("pause");
			return;
		}

		cout << "+------+----------+---------------------------+------------+----------------+\n";
		cout << "| No   | ID Зак.  | Ресторан                  | Сумма      | Дата           |\n";
		cout << "+------+----------+---------------------------+------------+----------------+\n";
		for (size_t i = 0; i < orders.size(); i++) {
			string noStr = "[" + to_string(i + 1) + "]";
			string idStr = "#" + to_string(orders[i].orderId);
			stringstream ssPrice;
			ssPrice << fixed << setprecision(2) << orders[i].totalPrice << " BYN";
			string dateStr = orders[i].createdAt.substr(0, 10);
			cout << "| " << UIManager::padRight(noStr, 4)
				<< " | " << UIManager::padRight(idStr, 8)
				<< " | " << UIManager::padRight(orders[i].restaurantName, 25)
				<< " | " << UIManager::padRight(ssPrice.str(), 10)
				<< " | " << UIManager::padRight(dateStr, 14) << " |\n";
		}
		cout << "+------+----------+---------------------------+------------+----------------+\n";

		cout << "\n=== КОМАНДЫ ===\n";
		cout << "[1-" << orders.size() << "] - Оценить заказ\n";
		cout << "[0] - Назад\n";

		string input = readLineRaw("\nВаш выбор: ");
		if (input == "0") return;

		try {
			int idx = parseNumber(input, "Неверный номер заказа!");
			if (idx < 1 || idx >(int)orders.size()) {
				throw InputValidationException("Неверный номер заказа!");
			}
			const OrderBrief target = orders[idx - 1];

			int stars = parseNumber(readLineRaw("Оценка ресторану от 1 до 5 звёзд: "), "Введите число от 1 до 5!");
			if (stars < 1 || stars > 5) {
				throw InputValidationException("Оценка должна быть от 1 до 5!");
			}

			try {
				con->setAutoCommit(false);

				// Отмечаем заказ как оцененный; если уже оценён, ничего не считаем
				unique_ptr<sql::PreparedStatement> upOrder(con->prepareStatement(
					"UPDATE orders SET is_rated = 1 WHERE order_id = ? AND client_id = ? "
					"AND status = 'Доставлен' AND is_rated = 0"));
				upOrder->setInt(1, target.orderId);
				upOrder->setInt(2, clientId);
				if (upOrder->executeUpdate() == 0) {
					con->rollback();
					con->setAutoCommit(true);
					throw OrderException("Заказ уже оценен или недоступен.");
				}

				// Пересчёт среднего рейтинга ресторана
				unique_ptr<sql::PreparedStatement> upRest(con->prepareStatement(
					"UPDATE restaurants SET rating = (rating * rating_counts + ?) / (rating_counts + 1), "
					"rating_counts = rating_counts + 1 WHERE restaurant_id = ?"));
				upRest->setDouble(1, stars);
				upRest->setInt(2, target.restaurantId);
				upRest->executeUpdate();

				con->commit();
				con->setAutoCommit(true);
			}
			catch (sql::SQLException& e) {
				con->rollback();
				con->setAutoCommit(true);
				throw StorageException(string("Ошибка сохранения оценки: ") + e.what());
			}
			recordAction("Оценка", "Заказ #" + to_string(target.orderId) + " оценён на " + to_string(stars) + " из 5 (ресторан: " + target.restaurantName + ")");
			UIManager::printSuccess("Спасибо! Ресторану выставлено " + to_string(stars) + " из 5.");
			system("pause");
		}
		catch (sql::SQLException& e) { reportError(e); }
		catch (const std::exception& e) { reportError(e); }
	}
}

// ====================== МЕНЮ КЛИЕНТА ======================

void menuClient(User user) {
	system("cls");
	cout << "Добро пожаловать в систему, " << user.getFullName() << "!\n";
	UIManager::printMenuHeader("Меню клиента");

	vector<Restaurant> restaurants;
	try {
		restaurants = getRestaurants(connectToDatabase().get());
	}
	catch (sql::SQLException& e) { reportError(e); return; }
	catch (const std::exception& e) { reportError(e); return; }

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
		cout << "[r] - Оценить доставленные заказы\n";
		cout << "[p] - Профиль\n";
		cout << "[s10] - Сортировать рестораны по имени (возр)\n";
		cout << "[s11] - Сортировать рестораны по имени (убыв)\n";
		cout << "[s20] - Сортировать рестораны по рейтингу (возр)\n";
		cout << "[s21] - Сортировать рестораны по рейтингу (убыв)\n";
		cout << "[0] - Выход\n";

		string input = readLineRaw("\nВаш выбор: ");
		if (input == "0") {
			break;
		}

		try {
			if (input == "a" || input == "A") {
				handleClientOrders(connectToDatabase().get(), user.getId(), true);
			}
			else if (input == "h" || input == "H") {
				handleClientOrders(connectToDatabase().get(), user.getId(), false);
			}
			else if (input == "r" || input == "R") {
				rateOrders(connectToDatabase().get(), user.getId());
			}
			else if (input == "p" || input == "P") {
				profileMenu(connectToDatabase().get(), user.getId());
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
				else {
					throw InputValidationException("Неверная команда сортировки!");
				}
			}
			else {
				int choice = parseNumber(input);
				if (choice < 1 || choice >(int)restaurantPtrs.size()) {
					throw InputValidationException("Неверный номер ресторана!");
				}
				// Передаем id текущего пользователя (user.getId())
				handleRestaurantMenu(restaurantPtrs[choice - 1], connectToDatabase().get(), user.getId());
			}
		}
		catch (sql::SQLException& e) { reportError(e); }
		catch (const std::exception& e) { reportError(e); }

		system("cls");
		UIManager::printMenuHeader("Меню клиента");
	}
}

// ====================== МЕНЮ РЕСТОРАНА, ПОИСК, СОРТИРОВКА, КОРЗИНА ======================

// Приведение строки к нижнему регистру: латиница через tolower, кириллица в UTF-8 вручную
static string toLowerRu(const string& s) {
	string r;
	for (size_t i = 0; i < s.size(); i++) {
		unsigned char c = s[i];
		if (c < 0x80) {
			r += (char)tolower(c);
		}
		else if (c == 0xD0 && i + 1 < s.size()) {
			unsigned char n = s[i + 1];
			if (n >= 0x90 && n <= 0x9F) {          // А-П -> а-п
				r += (char)0xD0; r += (char)(n + 0x20);
			}
			else if (n >= 0xA0 && n <= 0xAF) {     // Р-Я -> р-я
				r += (char)0xD1; r += (char)(n - 0x20);
			}
			else if (n == 0x81) {                  // Ё -> ё
				r += (char)0xD1; r += (char)0x91;
			}
			else {
				r += (char)c; r += (char)n;
			}
			i++;
		}
		else {
			r += (char)c;
		}
	}
	return r;
}

// Проверка, содержится ли query в text без учёта регистра
static bool containsIgnoreCase(const string& text, const string& query) {
	return toLowerRu(text).find(toLowerRu(query)) != string::npos;
}

// Показывает полную информацию о блюде и добавляет его в корзину
static void addDishToCart(const MenuItem* item, map<int, int>& cart) {
	system("cls");
	item->displayFullInfo();

	int qty = parseNumber(readLineRaw("\nСколько штук добавить в заказ? (0 - отмена): "), "Ошибка ввода количества!");

	if (qty > 0) {
		cart[item->getId()] += qty;
		UIManager::printSuccess("Добавлено в заказ (" + to_string(qty) + " шт.)!");
	}
	else {
		cout << "\nДобавление отменено.\n";
	}
}

// Поиск блюд по части названия: список найденных, выбранное открывается и добавляется в корзину
static void searchDishes(const vector<unique_ptr<MenuItem>>& menuItems, map<int, int>& cart) {
	system("cls");
	UIManager::printMenuHeader("Поиск блюда");
	string query = readLineRaw("Введите часть названия (пустой ввод - отмена): ");
	if (query.empty()) return;

	vector<int> found;
	for (size_t i = 0; i < menuItems.size(); i++) {
		if (containsIgnoreCase(menuItems[i]->getName(), query)) {
			found.push_back((int)i);
		}
	}

	system("cls");
	UIManager::printMenuHeader("Результаты поиска: " + query);
	if (found.empty()) {
		UIManager::printError("Блюда не найдены.");
		system("pause");
		return;
	}

	for (size_t k = 0; k < found.size(); k++) {
		cout << "[" << (k + 1) << "] " << *menuItems[found[k]] << "\n";
	}

	cout << "\n=== КОМАНДЫ ===\n";
	cout << "[1-" << found.size() << "] - Открыть блюдо и добавить в заказ\n";
	cout << "[0] - Назад к меню ресторана\n";

	string input = readLineRaw("\nВаш выбор: ");
	if (input == "0") return;

	int choice = parseNumber(input, "Неверный номер блюда!");
	if (choice < 1 || choice >(int)found.size()) {
		throw InputValidationException("Неверный номер блюда!");
	}

	addDishToCart(menuItems[found[choice - 1]].get(), cart);
	system("pause");
}

// Подменю сортировки меню ресторана
static void handleSortMenu(vector<unique_ptr<MenuItem>>& menuItems) {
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

		string sortInput = readLineRaw("\nВаш выбор сортировки: ");
		if (sortInput == "0") return;

		try {
			auto strategy = makeSortStrategy(sortInput);
			strategy->sort(menuItems);
			UIManager::printSuccess(strategy->description());
			system("pause");
			return;
		}
		catch (const std::exception& e) { reportError(e); }
	}
}

// Корзина: просмотр, изменение, очистка и оформление заказа.
// Возвращает true, если заказ оформлен (тогда меню ресторана закрывается)
static bool handleCart(const vector<unique_ptr<MenuItem>>& menuItems, map<int, int>& cart,
	sql::Connection* con, Restaurant* restaurant, int clientId) {
	while (true) {
		system("cls");
		UIManager::printMenuHeader("Ваш текущий заказ");

		if (cart.empty()) {
			cout << "Корзина пуста.\n\n";
			system("pause");
			return false;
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

		string cartInput = readLineRaw("\nВаш выбор: ");
		if (cartInput == "0") {
			return false;
		}

		try {
			if (cartInput == "o" || cartInput == "O") {
				// Финальное оформление заказа
				string address = readLineRaw("\nВведите адрес доставки: ");
				string comm = readLineRaw("Введите комментарий к заказу('-' - без комментария): ");
				if (comm == "-") comm = "";

				if (address.empty()) {
					throw InputValidationException("Адрес доставки не может быть пустым!");
				}

				// Создаем объект заказа и сохраняем в базу
				Order newOrder(clientId, restaurant->getId(), address, totalSum, cart, comm);
				if (!newOrder.saveToDatabase(con)) {
					throw OrderException("Не удалось сохранить заказ в базу данных.");
				}
				stringstream ssSum;
				ssSum << fixed << setprecision(2) << totalSum;
				recordAction("Заказ", "Создан заказ #" + to_string(newOrder.getOrderId()) + " в ресторане \"" + restaurant->getName() + "\" на сумму " + ssSum.str() + " BYN");
				UIManager::printSuccess("Заказ успешно оформлен! Номер заказа: #" + to_string(newOrder.getOrderId()));
				cart.clear();
				system("pause");
				return true;
			}
			else if (cartInput == "clear") {
				cart.clear();
				UIManager::printSuccess("Корзина полностью очищена!");
				system("pause");
				return false;
			}
			else {
				int itemIdx = parseNumber(cartInput);
				if (itemIdx < 1 || itemIdx >(int)cartDishIds.size()) {
					throw InputValidationException("Неверный номер позиции!");
				}
				int targetDishId = cartDishIds[itemIdx - 1];
				int newQty = parseNumber(
					readLineRaw("Введите новое количество (введите 0, чтобы удалить позицию): "),
					"Некорректный ввод числа!");

				if (newQty <= 0) {
					cart.erase(targetDishId);
					UIManager::printSuccess("Позиция удалена из заказа.");
				}
				else {
					cart[targetDishId] = newQty;
					UIManager::printSuccess("Количество обновлено.");
				}
				system("pause");
			}
		}
		catch (sql::SQLException& e) { reportError(e); }
		catch (const std::exception& e) { reportError(e); }
	}
}

// Функция работы с меню ресторана и корзиной
void handleRestaurantMenu(Restaurant* restaurant, sql::Connection* con, int clientId, const map<int, int>& initialCart) {
	vector<unique_ptr<MenuItem>> menuItems;
	try {
		con->setSchema("logins");
		unique_ptr<sql::PreparedStatement> pstmt(
			con->prepareStatement("SELECT * FROM dishes WHERE restaurant_id = ? AND is_active = 1")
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
		throw StorageException(string("Ошибка загрузки меню: ") + e.what());
	}

	// Корзина: ключ = dish_id, значение = количество
	map<int, int> cart;
	if (!initialCart.empty()) {
		int added = 0, skipped = 0;
		for (const auto& pair : initialCart) {
			bool found = false;
			for (const auto& item : menuItems) {
				if (item->getId() == pair.first) { found = true; break; }
			}
			if (found) {
				cart[pair.first] = pair.second;
				added++;
			}
			else {
				skipped++;
			}
		}
		string msg = "Позиций добавлено в корзину: " + to_string(added);
		if (skipped > 0) msg += ", недоступно сейчас: " + to_string(skipped);
		UIManager::printSuccess(msg);
		system("pause");
	}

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
			cout << "[f] - Поиск блюда по названию\n";
		}
		cout << "[c] - Просмотреть и редактировать мой заказ (в корзине позиций: " << cart.size() << ")\n";
		cout << "[0] - Назад к выбору ресторана\n";

		string input = readLineRaw("\nВаш выбор: ");
		if (input == "0") {
			break;
		}

		try {
			if (input == "c" || input == "C") {
				if (handleCart(menuItems, cart, con, restaurant, clientId)) {
					return; // Заказ оформлен: сразу выходим к списку ресторанов
				}
			}
			else if (input == "f" || input == "F") {
				searchDishes(menuItems, cart);
			}
			else if (input == "s" || input == "S") {
				handleSortMenu(menuItems);
			}
			else {
				// Пользователь выбрал блюдо по номеру из таблицы
				int choice = parseNumber(input);
				if (choice < 1 || choice >(int)menuItems.size()) {
					throw InputValidationException("Неверный номер блюда!");
				}
				addDishToCart(menuItems[choice - 1].get(), cart);
				system("pause");
			}
		}
		catch (sql::SQLException& e) { reportError(e); }
		catch (const std::exception& e) { reportError(e); }
	}
}

void showOrderDetails(sql::Connection* con, int orderId, string comment) {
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
		cout << "Комментарий: " << (comment.empty() ? "нет" : comment) << "\n\n";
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
		throw StorageException(string("Ошибка при загрузке состава заказа: ") + e.what());
	}
	system("pause");
}

// Повтор заказа: позиции старого заказа открывают меню его ресторана с этой корзиной
void repeatOrder(sql::Connection* con, int clientId, int orderId, int restaurantId) {
	map<int, int> oldItems;
	vector<Restaurant> restaurants;
	try {
		unique_ptr<sql::PreparedStatement> stRest(
			con->prepareStatement("SELECT is_active FROM restaurants WHERE restaurant_id = ?"));
		stRest->setInt(1, restaurantId);
		unique_ptr<sql::ResultSet> resRest(stRest->executeQuery());
		if (!resRest->next() || !resRest->getBoolean("is_active")) {
			throw OrderException("Ресторан этого заказа сейчас недоступен.");
		}

		unique_ptr<sql::PreparedStatement> stItems(
			con->prepareStatement("SELECT dish_id, quantity FROM order_items WHERE order_id = ?"));
		stItems->setInt(1, orderId);
		unique_ptr<sql::ResultSet> resItems(stItems->executeQuery());
		while (resItems->next()) {
			oldItems[resItems->getInt("dish_id")] = resItems->getInt("quantity");
		}

		restaurants = getRestaurants(con);
	}
	catch (sql::SQLException& e) {
		throw StorageException(string("Ошибка повтора заказа: ") + e.what());
	}

	Restaurant* target = nullptr;
	for (auto& r : restaurants) {
		if (r.getId() == restaurantId) { target = &r; break; }
	}
	if (!target) {
		throw OrderException("Ресторан этого заказа не найден.");
	}

	handleRestaurantMenu(target, con, clientId, oldItems);
}

// ====================== ЗАКАЗЫ КЛИЕНТА ======================

static vector<OrderBrief> loadClientOrders(sql::Connection* con, int clientId, bool isActiveView) {
	vector<OrderBrief> orders;
	try {
		string query = "";
		if (isActiveView) {
			// Активные: Новый, В доставке
			query = "SELECT o.order_id, o.restaurant_id, r.name as rest_name, o.status, o.total_price, o.created_at, o.delivery_address, o.comment "
				"FROM orders o JOIN restaurants r ON o.restaurant_id = r.restaurant_id "
				"WHERE o.client_id = ? AND o.status IN ('Новый', 'В доставке') ORDER BY o.created_at DESC";
		}
		else {
			// Завершенные: Доставлен, Отменен
			query = "SELECT o.order_id, o.restaurant_id, r.name as rest_name, o.status, o.total_price, o.created_at, o.delivery_address, o.comment "
				"FROM orders o JOIN restaurants r ON o.restaurant_id = r.restaurant_id "
				"WHERE o.client_id = ? AND o.status IN ('Доставлен', 'Отменен') ORDER BY o.created_at DESC";
		}

		unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(query));
		pstmt->setInt(1, clientId);
		unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

		while (res->next()) {
			OrderBrief ob;
			ob.orderId = res->getInt("order_id");
			ob.restaurantId = res->getInt("restaurant_id");
			ob.restaurantName = res->getString("rest_name");
			ob.status = res->getString("status");
			ob.totalPrice = res->getDouble("total_price");
			ob.createdAt = res->getString("created_at");
			ob.deliveryAddress = res->getString("delivery_address");
			ob.comment = res->getString("comment");
			orders.push_back(ob);
		}
	}
	catch (sql::SQLException& e) {
		throw StorageException(string("Ошибка загрузки заказов: ") + e.what());
	}
	return orders;
}

// Универсальная функция для просмотра активных или завершенных заказов
void handleClientOrders(sql::Connection* con, int clientId, bool isActiveView) {
	while (true) {
		vector<OrderBrief> orders = loadClientOrders(con, clientId, isActiveView);

		system("cls");
		UIManager::printMenuHeader(isActiveView ? "Активные заказы" : "История заказов");

		if (orders.empty()) {
			cout << "У вас пока нет заказов в этом разделе.\n\n";
			system("pause");
			break;
		}

		// Вывод таблицы заказов
		cout << "+------+----------+---------------------------+------------+------------+----------------+\n";
		cout << "| No   | ID Зак.  | Ресторан                  | Статус     | Сумма      | Дата           |\n";
		cout << "+------+----------+---------------------------+------------+------------+----------------+\n";

		for (size_t i = 0; i < orders.size(); i++) {
			string noStr = "[" + to_string(i + 1) + "]";
			string idStr = "#" + to_string(orders[i].orderId);

			// Красивое форматирование суммы с 2 знаками после запятой
			stringstream ssPrice;
			ssPrice << fixed << setprecision(2) << orders[i].totalPrice << " BYN";
			string priceStr = ssPrice.str();

			string dateStr = orders[i].createdAt.substr(0, 10);

			cout << "| " << UIManager::padRight(noStr, 4)
				<< " | " << UIManager::padRight(idStr, 8)
				<< " | " << UIManager::padRight(orders[i].restaurantName, 25)
				<< " | " << UIManager::padRight(orders[i].status, 10)
				<< " | " << UIManager::padRight(priceStr, 10)
				<< " | " << UIManager::padRight(dateStr, 14) << " |\n";
		}
		cout << "+------+----------+---------------------------+------------+------------+----------------+\n";

		cout << "\n=== КОМАНДЫ ===\n";
		cout << "[1-" << orders.size() << "] - Посмотреть состав и комментарий к заказу\n";
		if (isActiveView) {
			cout << "[c+номер] (например: c1) - Отменить активный заказ (если статус 'Новый')\n";
			cout << "[r+номер] (например: r1) - Изменить адрес доставки или комментарий\n";
		}
		else {
			cout << "[r+номер] (например: r1) - Повторить заказ\n";
		}
		cout << "[0] - Назад в меню\n";

		string input = readLineRaw("\nВаш выбор: ");
		if (input == "0") {
			break;
		}

		try {
			if (isActiveView && input.length() > 1 && (input[0] == 'c' || input[0] == 'C')) {
				// Логика отмены заказа
				int idx = parseNumber(input.substr(1), "Неверный формат команды отмены!");
				if (idx < 1 || idx >(int)orders.size()) {
					throw InputValidationException("Неверный номер заказа!");
				}
				int targetOrderId = orders[idx - 1].orderId;
				if (orders[idx - 1].status != "Новый") {
					throw OrderException("Невозможно отменить заказ: он уже передан в доставку!");
				}

				// Меняем статус на 'Отменен'
				try {
					unique_ptr<sql::PreparedStatement> updateStmt(
						con->prepareStatement("UPDATE orders SET status = 'Отменен' WHERE order_id = ?")
					);
					updateStmt->setInt(1, targetOrderId);
					updateStmt->executeUpdate();
				}
				catch (sql::SQLException& e) {
					throw StorageException(string("Ошибка отмены заказа: ") + e.what());
				}
				recordAction("Заказ", "Клиент отменил заказ #" + to_string(targetOrderId) + " (статус: Отменен)");
				UIManager::printSuccess("Заказ #" + to_string(targetOrderId) + " успешно отменен.");
				system("pause");
			}
			else if (isActiveView && input.length() > 1 && (input[0] == 'r' || input[0] == 'R')) {
				// Логика изменения адреса и комментария
				int idx = parseNumber(input.substr(1), "Неверный формат команды изменения!");
				if (idx < 1 || idx >(int)orders.size()) {
					throw InputValidationException("Неверный номер заказа!");
				}
				int targetOrderId = orders[idx - 1].orderId;
				string currentAddress = orders[idx - 1].deliveryAddress;
				string currentComment = orders[idx - 1].comment;

				cout << "\nТекущий адрес доставки: " << currentAddress << "\n";
				cout << "Текущий комментарий: " << currentComment << "\n";

				string newAddress = readLineRaw("Введите новый адрес доставки (или '-' чтобы оставить без изменений): ");
				string newComment = readLineRaw("Введите новый комментарий (или '-' чтобы оставить без изменений): ");

				if (newAddress == "-") newAddress = currentAddress;
				if (newComment == "-") newComment = currentComment;
				if (newAddress.empty()) {
					throw InputValidationException("Адрес доставки не может быть пустым!");
				}

				// Обновление адреса и комментария в БД
				try {
					unique_ptr<sql::PreparedStatement> updateStmt(con->prepareStatement(
						"UPDATE orders SET delivery_address = ?, comment = ? WHERE order_id = ?"
					));
					updateStmt->setString(1, newAddress);
					updateStmt->setString(2, newComment);
					updateStmt->setInt(3, targetOrderId);
					updateStmt->executeUpdate();
				}
				catch (sql::SQLException& e) {
					throw StorageException(string("Ошибка при обновлении заказа: ") + e.what());
				}
				syncFilesAfterWrite();
				UIManager::printSuccess("Адрес доставки и комментарий заказа #" + to_string(targetOrderId) + " успешно обновлены.");
				system("pause");
			}
			else if (!isActiveView && input.length() > 1 && (input[0] == 'r' || input[0] == 'R')) {
				int idx = parseNumber(input.substr(1), "Неверный формат команды повтора!");
				if (idx < 1 || idx >(int)orders.size()) {
					throw InputValidationException("Неверный номер заказа!");
				}
				repeatOrder(con, clientId, orders[idx - 1].orderId, orders[idx - 1].restaurantId);
			}
			else {
				int choice = parseNumber(input);
				if (choice < 1 || choice >(int)orders.size()) {
					throw InputValidationException("Неверный номер!");
				}
				showOrderDetails(con, orders[choice - 1].orderId, orders[choice - 1].comment);
			}
		}
		catch (sql::SQLException& e) { reportError(e); }
		catch (const std::exception& e) { reportError(e); }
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
	catch (const std::exception&) {}
	return 0.0;
}

// ====================== МЕНЮ КУРЬЕРА ======================

// Детальный просмотр заказа для курьера (состав + контакты клиента)
void showCourierOrderDetails(sql::Connection* con, int orderId) {
	try {
		// Получаем общую информацию о клиенте и адресах
		unique_ptr<sql::PreparedStatement> pstmtOrder(
			con->prepareStatement(
				"SELECT r.name as rest_name, r.address as rest_address, "
				"u.name, u.surname, u.phone, o.delivery_address, o.comment "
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
			cout << "Адрес:    " << resOrder->getString("delivery_address") << "\n";
			string cmt = resOrder->getString("comment");
			cout << "Комментарий: " << (cmt.empty() ? "нет" : cmt) << "\n\n";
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
		// Ошибку показывает меню курьера
		throw StorageException(string("Ошибка при загрузке деталей заказа: ") + e.what());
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
				co.clientFullName = string(res->getString("name")) + " " + string(res->getString("surname"));
				co.clientPhone = res->getString("phone");
				co.deliveryAddress = res->getString("delivery_address");
				co.totalPrice = res->getDouble("total_price");
				co.createdAt = res->getString("created_at");
				waitingOrders.push_back(co);
			}
		}
		catch (sql::SQLException& e) {
			throw StorageException(string("Ошибка загрузки заказов: ") + e.what());
		}

		system("cls");
		UIManager::printMenuHeader("Доступные заказы в ожидании");

		if (waitingOrders.empty()) {
			cout << "В данный момент нет новых заказов для доставки.\n\n";
			system("pause");
			break;
		}

		cout << "+------+----------+----------------------+----------------------+---------------------+\n";
		cout << "| No   | ID Зак.  | Ресторан             | Адрес доставки       | Вес / Сумма         |\n";
		cout << "+------+----------+----------------------+----------------------+---------------------+\n";

		for (size_t i = 0; i < waitingOrders.size(); i++) {
			string noStr = "[" + to_string(i + 1) + "]";
			string idStr = "#" + to_string(waitingOrders[i].orderId);
			double weight = getOrderWeight(con, waitingOrders[i].orderId);

			stringstream ssInfo;
			ssInfo << fixed << setprecision(0) << weight << "г / " << setprecision(2) << waitingOrders[i].totalPrice << " BYN";

			cout << "| " << UIManager::padRight(noStr, 4)
				<< " | " << UIManager::padRight(idStr, 8)
				<< " | " << UIManager::padRight(waitingOrders[i].restaurantName, 20)
				<< " | " << UIManager::padRight(waitingOrders[i].deliveryAddress, 20)
				<< " | " << UIManager::padRight(ssInfo.str(), 19) << " |\n";
		}
		cout << "+------+----------+----------------------+----------------------+---------------------+\n";

		cout << "\n=== КОМАНДЫ ===\n";
		cout << "[1-" << waitingOrders.size() << "] - Посмотреть полный состав и взять заказ\n";
		cout << "[0] - Назад\n";

		string input = readLineRaw("\nВаш выбор: ");
		if (input == "0") {
			break;
		}

		try {
			int choice = parseNumber(input, "Неверная команда!");
			if (choice < 1 || choice >(int)waitingOrders.size()) {
				throw InputValidationException("Неверный номер заказа!");
			}

			int targetOrderId = waitingOrders[choice - 1].orderId;
			showCourierOrderDetails(con, targetOrderId);

			int confirm = parseNumber(
				readLineRaw("Хотите взять этот заказ в доставку? (1 - Да, 0 - Нет): "),
				"Ответ должен быть 1 (да) или 0 (нет).");
			if (confirm != 1) {
				continue;
			}

			// Закрепляем заказ за курьером и меняем статус
			int affected = 0;
			try {
				unique_ptr<sql::PreparedStatement> updateStmt(
					con->prepareStatement("UPDATE orders SET status = 'В доставке', courier_id = ? WHERE order_id = ? AND status = 'Новый'")
				);
				updateStmt->setInt(1, courierId);
				updateStmt->setInt(2, targetOrderId);
				affected = updateStmt->executeUpdate();
			}
			catch (sql::SQLException& e) {
				throw StorageException(string("Ошибка при взятии заказа: ") + e.what());
			}

			if (affected == 0) {
				throw OrderException("Не удалось взять заказ (возможно, его уже взял другой курьер).");
			}

			recordAction("Заказ", "Курьер #" + to_string(courierId) + " взял заказ #" + to_string(targetOrderId) + " (статус: В доставке)");
			UIManager::printSuccess("Заказ #" + to_string(targetOrderId) + " успешно взят в доставку!");
			system("pause");
			return; // Возвращаемся в главное меню курьера, где теперь будет активный заказ
		}
		catch (sql::SQLException& e) { reportError(e); }
		catch (const std::exception& e) { reportError(e); }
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
		throw StorageException(string("Ошибка загрузки истории: ") + e.what());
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
				activeOrder.clientFullName = string(res->getString("name")) + " " + string(res->getString("surname"));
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
			cout << "[9] - Сменить пароль\n";
			cout << "[0] - Выход из системы\n";
		}
		else {
			cout << "У вас нет активных заказов в работе.\n\n=== КОМАНДЫ ===\n";
			cout << "[1] - Посмотреть доступные заказы в ожидании\n";
			cout << "[2] - История доставок и статистика\n";
			cout << "[9] - Сменить пароль\n";
			cout << "[0] - Выход из системы\n";
		}

		string input = readLineRaw("\nВаш выбор: ");
		if (input == "0") {
			break;
		}

		// Все действия курьера выполняются здесь: ошибки из функций ловятся ниже
		try {
			int choice = parseNumber(input, "Неверный ввод!");

			if (choice == 9) {
				changePassword(con.get(), courier.getId());
				continue;
			}

			bool validChoice = hasActiveOrder ? (choice >= 1 && choice <= 3) : (choice == 1 || choice == 2);
			if (!validChoice) {
				throw InputValidationException("Такого пункта нет в меню! Выберите номер из списка.");
			}

			if (hasActiveOrder) {
				if (choice == 1) {
					showCourierOrderDetails(con.get(), activeOrder.orderId);
				}
				else if (choice == 2) {
					int confirm = parseNumber(
						readLineRaw("Подтвердите, что заказ #" + to_string(activeOrder.orderId) + " доставлен клиенту? (1 - Да, 0 - Отмена): "),
						"Ответ должен быть 1 (да) или 0 (отмена).");
					if (confirm == 1) {
						int affected = 0;
						try {
							unique_ptr<sql::PreparedStatement> updateStmt(
								con->prepareStatement("UPDATE orders SET status = 'Доставлен' WHERE order_id = ? AND courier_id = ?")
							);
							updateStmt->setInt(1, activeOrder.orderId);
							updateStmt->setInt(2, courier.getId());
							affected = updateStmt->executeUpdate();
						}
						catch (sql::SQLException& e) {
							throw StorageException(string("Ошибка при завершении заказа: ") + e.what());
						}

						if (affected == 0) {
							throw OrderException("Заказ #" + to_string(activeOrder.orderId) + " уже не числится в доставке за вами.");
						}

						recordAction("Заказ", "Курьер #" + to_string(courier.getId()) + " завершил заказ #" + to_string(activeOrder.orderId) + " (статус: Доставлен)");
						UIManager::printSuccess("Доставка успешно завершена! Заказ переведен в статус 'Доставлен'.");
						system("pause");
					}
				}
				else if (choice == 3) {
					handleCourierHistory(con.get(), courier.getId());
				}
			}
			else {
				if (choice == 1) {
					handleWaitingOrders(con.get(), courier.getId());
				}
				else if (choice == 2) {
					handleCourierHistory(con.get(), courier.getId());
				}
			}
		}
		catch (sql::SQLException& e) { reportError(e); }
		catch (const std::exception& e) { reportError(e); }
	}
}