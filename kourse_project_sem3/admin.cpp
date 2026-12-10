#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <sstream>
#include <iomanip>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <mysql/jdbc.h>
#include "admin.h"
#include "bd.h"
#include "ui.h"
#include "authorization.h"
#include "exceptions.h"
#include "historyBuffer.h"

using namespace std;
using namespace UI;

// ====================== СТРУКТУРЫ ======================

struct AdminRestaurant {
    int id = 0;
    string name, address, cuisine;
    double rating = 0.0;
    bool active = true;
};

struct AdminDish {
    int id = 0;
    string name, type;
    double price = 0.0;
    bool active = true;
};

struct AdminOrder {
    int id = 0;
    int restaurantId = 0;
    string restaurantName, clientName, status, address, createdAt;
    double total = 0.0;
    string comment;
};

struct OrderItemInfo {
    int dishId = 0;
    string name;
    int qty = 0;
    double price = 0.0;
    string comment;
};

struct AdminUser {
    int id = 0;
    string login, name, surname, phone, role;
    bool blocked = false;
};

static const vector<string> ORDER_STATUSES = { "Новый", "В доставке", "Доставлен", "Отменен" };

static void dishesMenu(sql::Connection* con, const AdminRestaurant& r);

// ====================== ВВОД ======================

static string readLine(const string& prompt) {
    cout << prompt;
    string s;
    if (!getline(cin, s)) {
        // Поток ввода закрыт (например, Ctrl+Z и Enter): выходим, чтобы меню не зацикливались
        cout << "\nВвод завершен, программа закрывается.\n";
        exit(0);
    }
    while (!s.empty() && (s.back() == '\r' || s.back() == ' ')) s.pop_back();
    size_t start = s.find_first_not_of(' ');
    return start == string::npos ? "" : s.substr(start);
}

static bool parseDouble(string s, double& out) {
    for (char& c : s) if (c == ',') c = '.';
    try {
        size_t pos = 0;
        out = stod(s, &pos);
        return pos == s.size();
    }
    catch (const std::exception&) { return false; }
}

static bool readDouble(const string& prompt, double& out) {
    return parseDouble(readLine(prompt), out);
}

static bool readInt(const string& prompt, int& out) {
    string s = readLine(prompt);
    try {
        size_t pos = 0;
        out = stoi(s, &pos);
        return pos == s.size();
    }
    catch (const std::exception&) { return false; }
}

// Разбирает номер строки; возвращает 0, если номер неверный
static int parseIndex(const string& s, int maxIndex) {
    try {
        size_t pos = 0;
        int v = stoi(s, &pos);
        if (pos == s.size() && v >= 1 && v <= maxIndex) return v;
    }
    catch (const std::exception&) {}
    return 0;
}

// Команда вида "d3": первая буква - действие, дальше - номер строки
static bool splitCommand(const string& input, char& action, int maxIndex, int& idx) {
    if (input.size() < 2) return false;
    action = (char)tolower((unsigned char)input[0]);
    idx = parseIndex(input.substr(1), maxIndex);
    return idx != 0;
}

static bool confirm(const string& question) {
    return readLine(question + " (1 - Да, 0 - Нет): ") == "1";
}

static void waitKey() { system("pause"); }

// Выполняет действие меню. Ошибки из функций ловятся здесь,
// показываются пользователю, и меню продолжает работать
static void runAction(const function<void()>& action) {
    try {
        action();
    }
    catch (const StorageException& e) {
        UIManager::printError(string("Ошибка данных: ") + e.what());
        waitKey();
    }
    catch (const InputValidationException& e) {
        UIManager::printError(string("Ошибка ввода: ") + e.what());
        waitKey();
    }
    catch (const OrderException& e) {
        UIManager::printError(string("Ошибка заказа: ") + e.what());
        waitKey();
    }
    catch (const sql::SQLException& e) {
        UIManager::printError(string("Ошибка базы данных: ") + e.what());
        waitKey();
    }
}

static string toStr(double v, int prec) {
    stringstream ss;
    ss << fixed << setprecision(prec) << v;
    return ss.str();
}

static string typeRus(const string& t) {
    if (t == "dish") return "Блюдо";
    if (t == "cold_drink") return "Холодный напиток";
    if (t == "hot_drink") return "Горячий напиток";
    return t;
}

static string roleRus(const string& role) {
    if (role == "Client") return "Клиент";
    if (role == "Courier") return "Курьер";
    if (role == "Admin") return "Администратор";
    return role;
}

// ====================== ТАБЛИЦЫ ======================

static void printSeparator(const vector<int>& widths) {
    cout << "+";
    for (int w : widths) cout << string(w + 2, '-') << "+";
    cout << "\n";
}

static void printRow(const vector<int>& widths, const vector<string>& cells) {
    cout << "|";
    for (size_t i = 0; i < cells.size(); i++)
        cout << " " << UIManager::padRight(cells[i], widths[i]) << " |";
    cout << "\n";
}

// ====================== РЕСТОРАНЫ ======================

static vector<AdminRestaurant> loadRestaurants(sql::Connection* con) {
    vector<AdminRestaurant> list;
    try {
        unique_ptr<sql::Statement> st(con->createStatement());
        unique_ptr<sql::ResultSet> res(st->executeQuery(
            "SELECT restaurant_id, name, address, cuisine, rating, is_active FROM restaurants ORDER BY name"));
        while (res->next()) {
            AdminRestaurant r;
            r.id = res->getInt("restaurant_id");
            r.name = res->getString("name");
            r.address = res->getString("address");
            r.cuisine = res->getString("cuisine");
            r.rating = res->getDouble("rating");
            r.active = res->getBoolean("is_active");
            list.push_back(r);
        }
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка загрузки ресторанов: ") + e.what());
    }
    return list;
}

static void printRestaurantList(const vector<AdminRestaurant>& list) {
    vector<int> w = { 5, 25, 25, 14, 7, 10 };
    printSeparator(w);
    printRow(w, { "No", "Ресторан", "Адрес", "Кухня", "Рейтинг", "Статус" });
    printSeparator(w);
    for (size_t i = 0; i < list.size(); i++) {
        const AdminRestaurant& r = list[i];
        printRow(w, { "[" + to_string(i + 1) + "]", r.name, r.address, r.cuisine,
                      toStr(r.rating, 2), r.active ? "Активен" : "Удален" });
    }
    printSeparator(w);
}

static void addRestaurant(sql::Connection* con) {
    system("cls");
    UIManager::printMenuHeader("Добавление ресторана");
    string name = readLine("Название: ");
    string address = readLine("Адрес: ");
    string cuisine = readLine("Тип кухни: ");
    double rating = 0.0;
    bool ratingOk = readDouble("Рейтинг (от 0 до 5): ", rating);

    if (name.empty() || address.empty() || cuisine.empty()) {
        throw InputValidationException("Все поля должны быть заполнены!");
    }
    if (!ratingOk || rating < 0 || rating > 5) {
        throw InputValidationException("Некорректный рейтинг!");
    }
    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "INSERT INTO restaurants (name, address, cuisine, rating, is_active) VALUES (?, ?, ?, ?, 1)"));
        ps->setString(1, name);
        ps->setString(2, address);
        ps->setString(3, cuisine);
        ps->setDouble(4, rating);
        ps->executeUpdate();
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Не удалось добавить ресторан: ") + e.what());
    }
    recordAction("Ресторан", "Добавлен ресторан \"" + name + "\" (" + cuisine + ")");
    UIManager::printSuccess("Ресторан добавлен.");
    waitKey();
}

static void editRestaurant(sql::Connection* con, const AdminRestaurant& r) {
    system("cls");
    UIManager::printMenuHeader("Редактирование: " + r.name);
    cout << "(Нажмите Enter, чтобы оставить текущее значение)\n";
    string name = readLine("Название [" + r.name + "]: ");
    string address = readLine("Адрес [" + r.address + "]: ");
    string cuisine = readLine("Кухня [" + r.cuisine + "]: ");
    string ratingStr = readLine("Рейтинг [" + toStr(r.rating, 2) + "]: ");

    if (name.empty()) name = r.name;
    if (address.empty()) address = r.address;
    if (cuisine.empty()) cuisine = r.cuisine;

    double rating = r.rating;
    if (!ratingStr.empty() && (!parseDouble(ratingStr, rating) || rating < 0 || rating > 5)) {
        throw InputValidationException("Некорректный рейтинг!");
    }
    if (!confirm("Сохранить изменения?")) return;

    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "UPDATE restaurants SET name = ?, address = ?, cuisine = ?, rating = ? WHERE restaurant_id = ?"));
        ps->setString(1, name);
        ps->setString(2, address);
        ps->setString(3, cuisine);
        ps->setDouble(4, rating);
        ps->setInt(5, r.id);
        ps->executeUpdate();
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка сохранения: ") + e.what());
    }
    recordAction("Ресторан", "Изменён ресторан \"" + r.name + "\" -> \"" + name + "\"");
    UIManager::printSuccess("Изменения сохранены.");
    waitKey();
}

// Мягкое удаление: ресторан скрывается, его заказы в статусе 'Новый' отменяются
static void deleteRestaurant(sql::Connection* con, const AdminRestaurant& r) {
    if (!r.active) {
        throw InputValidationException("Ресторан уже удален.");
    }
    if (!confirm("Удалить ресторан \"" + r.name + "\"? Его заказы в статусе 'Новый' будут отменены")) return;

    int cancelled = 0;
    try {
        con->setAutoCommit(false);

        unique_ptr<sql::PreparedStatement> ps1(con->prepareStatement(
            "UPDATE restaurants SET is_active = 0 WHERE restaurant_id = ?"));
        ps1->setInt(1, r.id);
        ps1->executeUpdate();

        unique_ptr<sql::PreparedStatement> ps2(con->prepareStatement(
            "UPDATE orders SET status = 'Отменен' WHERE restaurant_id = ? AND status = 'Новый'"));
        ps2->setInt(1, r.id);
        cancelled = ps2->executeUpdate();

        con->commit();
        con->setAutoCommit(true);
    }
    catch (sql::SQLException& e) {
        con->rollback();
        con->setAutoCommit(true);
        throw StorageException(string("Ошибка удаления: ") + e.what());
    }
    recordAction("Ресторан", "Удалён ресторан \"" + r.name + "\"");
    if (cancelled > 0) {
        recordAction("Заказ", "Отменено новых заказов (" + to_string(cancelled) + ") из-за удаления ресторана \"" + r.name + "\"");
    }
    UIManager::printSuccess("Ресторан удален. Отменено заказов: " + to_string(cancelled));
    waitKey();
}

static void restaurantsMenu(sql::Connection* con) {
    while (true) {
        vector<AdminRestaurant> list = loadRestaurants(con);
        int n = (int)list.size();

        system("cls");
        UIManager::printMenuHeader("Управление ресторанами");
        if (list.empty()) cout << "Ресторанов пока нет.\n";
        else printRestaurantList(list);

        cout << "\n=== КОМАНДЫ ===\n";
        cout << "[a] - Добавить ресторан\n";
        if (n > 0) {
            cout << "[1-" << n << "] - Открыть меню блюд ресторана\n";
            cout << "[e+номер] (например e1) - Редактировать ресторан\n";
            cout << "[d+номер] (например d1) - Удалить ресторан\n";
        }
        cout << "[0] - Назад\n";

        string input = readLine("\nВаш выбор: ");
        if (input == "0") return;

        runAction([&]() {
            if (input == "a" || input == "A") { addRestaurant(con); return; }

            int idx = parseIndex(input, n);
            if (idx) { dishesMenu(con, list[idx - 1]); return; }

            char action = 0;
            if (!splitCommand(input, action, n, idx)) {
                throw InputValidationException("Неверная команда!");
            }
            if (action == 'e') editRestaurant(con, list[idx - 1]);
            else if (action == 'd') deleteRestaurant(con, list[idx - 1]);
            else throw InputValidationException("Неверная команда!");
            });
    }
}

// ====================== БЛЮДА ======================

static vector<AdminDish> loadDishes(sql::Connection* con, int restaurantId) {
    vector<AdminDish> list;
    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "SELECT dish_id, name, price, item_type, is_active FROM dishes WHERE restaurant_id = ? ORDER BY name"));
        ps->setInt(1, restaurantId);
        unique_ptr<sql::ResultSet> res(ps->executeQuery());
        while (res->next()) {
            AdminDish d;
            d.id = res->getInt("dish_id");
            d.name = res->getString("name");
            d.price = res->getDouble("price");
            d.type = res->getString("item_type");
            d.active = res->getBoolean("is_active");
            list.push_back(d);
        }
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка загрузки блюд: ") + e.what());
    }
    return list;
}

static void printDishList(const vector<AdminDish>& list) {
    vector<int> w = { 5, 30, 18, 12, 10 };
    printSeparator(w);
    printRow(w, { "No", "Название", "Тип", "Цена", "Статус" });
    printSeparator(w);
    for (size_t i = 0; i < list.size(); i++) {
        const AdminDish& d = list[i];
        printRow(w, { "[" + to_string(i + 1) + "]", d.name, typeRus(d.type),
                      toStr(d.price, 2) + " BYN", d.active ? "Активно" : "Скрыто" });
    }
    printSeparator(w);
}

static void addDish(sql::Connection* con, int restaurantId) {
    system("cls");
    UIManager::printMenuHeader("Добавление блюда");
    cout << "[1] Блюдо\n[2] Холодный напиток\n[3] Горячий напиток\n[0] Отмена\n";

    int typeChoice = -1;
    readInt("\nТип: ", typeChoice);
    if (typeChoice == 0) return;
    if (typeChoice < 1 || typeChoice > 3) {
        throw InputValidationException("Неверный тип!");
    }
    string type = typeChoice == 1 ? "dish" : (typeChoice == 2 ? "cold_drink" : "hot_drink");

    // Все поля читаем подряд, а проверяем в конце
    bool ok = true;
    string name = readLine("Название: ");
    string description = readLine("Описание (можно пустое): ");
    double price = 0, weight = 0, volume = 0, temperature = 0;
    int calories = 0, isVeg = 1, hasIce = 0;
    string ingredient;

    if (!readDouble("Цена (BYN): ", price) || price < 0) ok = false;
    if (!readInt("Калорийность (ккал): ", calories) || calories < 0) ok = false;

    if (type == "dish") {
        ingredient = readLine("Состав: ");
        if (!readDouble("Вес (г): ", weight) || weight < 0) ok = false;
        if (!readInt("Вегетарианское? (1 - да, 0 - нет): ", isVeg)) ok = false;
    }
    else {
        if (!readDouble("Объем (мл): ", volume) || volume < 0) ok = false;
        if (type == "cold_drink") {
            if (!readInt("Со льдом? (1 - да, 0 - нет): ", hasIce)) ok = false;
        }
        else {
            if (!readDouble("Температура (градусов): ", temperature)) ok = false;
        }
    }

    if (!ok || name.empty()) {
        throw InputValidationException("Проверьте введённые данные!");
    }

    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "INSERT INTO dishes (restaurant_id, item_type, name, price, description, calories, ingredient, "
            "weight, is_vegetarian, volume, temperature, has_ice, is_active) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 1)"));
        ps->setInt(1, restaurantId);
        ps->setString(2, type);
        ps->setString(3, name);
        ps->setDouble(4, price);
        ps->setString(5, description);
        ps->setInt(6, calories);
        ps->setString(7, ingredient);
        ps->setDouble(8, weight);
        ps->setBoolean(9, isVeg != 0);
        ps->setDouble(10, volume);
        ps->setDouble(11, temperature);
        ps->setBoolean(12, hasIce != 0);
        ps->executeUpdate();
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Не удалось добавить блюдо: ") + e.what());
    }
    recordAction("Меню", "Добавлена позиция \"" + name + "\" (" + toStr(price, 2) + " BYN)");
    UIManager::printSuccess("Блюдо добавлено.");
    waitKey();
}

static void changeDishPrice(sql::Connection* con, const AdminDish& d) {
    double price = -1;
    if (!readDouble("Новая цена для \"" + d.name + "\" (BYN): ", price) || price < 0) {
        throw InputValidationException("Некорректная цена!");
    }
    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "UPDATE dishes SET price = ? WHERE dish_id = ?"));
        ps->setDouble(1, price);
        ps->setInt(2, d.id);
        ps->executeUpdate();
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка обновления цены: ") + e.what());
    }
    recordAction("Меню", "Изменена цена \"" + d.name + "\": " + toStr(d.price, 2) + " -> " + toStr(price, 2) + " BYN");
    UIManager::printSuccess("Цена обновлена.");
    waitKey();
}

// Мягкое удаление: блюдо скрывается, его заказы в статусе 'Новый' отменяются
static void deleteDish(sql::Connection* con, const AdminDish& d) {
    if (!d.active) {
        throw InputValidationException("Блюдо уже удалено.");
    }
    if (!confirm("Удалить блюдо \"" + d.name + "\"? Его заказы в статусе 'Новый' будут отменены")) return;

    int cancelled = 0;
    try {
        con->setAutoCommit(false);

        unique_ptr<sql::PreparedStatement> ps1(con->prepareStatement(
            "UPDATE dishes SET is_active = 0 WHERE dish_id = ?"));
        ps1->setInt(1, d.id);
        ps1->executeUpdate();

        unique_ptr<sql::PreparedStatement> ps2(con->prepareStatement(
            "UPDATE orders SET status = 'Отменен' WHERE status = 'Новый' "
            "AND order_id IN (SELECT order_id FROM order_items WHERE dish_id = ?)"));
        ps2->setInt(1, d.id);
        cancelled = ps2->executeUpdate();

        con->commit();
        con->setAutoCommit(true);
    }
    catch (sql::SQLException& e) {
        con->rollback();
        con->setAutoCommit(true);
        throw StorageException(string("Ошибка удаления: ") + e.what());
    }
    recordAction("Меню", "Удалена позиция \"" + d.name + "\"");
    if (cancelled > 0) {
        recordAction("Заказ", "Отменено новых заказов (" + to_string(cancelled) + ") из-за удаления блюда \"" + d.name + "\"");
    }
    UIManager::printSuccess("Блюдо удалено. Отменено заказов: " + to_string(cancelled));
    waitKey();
}

static void dishesMenu(sql::Connection* con, const AdminRestaurant& r) {
    while (true) {
        vector<AdminDish> dishes = loadDishes(con, r.id);
        int n = (int)dishes.size();

        system("cls");
        UIManager::printMenuHeader("Блюда: " + r.name);
        if (dishes.empty()) cout << "В этом ресторане пока нет блюд.\n";
        else printDishList(dishes);

        cout << "\n=== КОМАНДЫ ===\n";
        cout << "[a] - Добавить блюдо\n";
        if (n > 0) {
            cout << "[p+номер] (например p1) - Изменить цену\n";
            cout << "[d+номер] (например d1) - Удалить блюдо\n";
        }
        cout << "[0] - Назад\n";

        string input = readLine("\nВаш выбор: ");
        if (input == "0") return;

        runAction([&]() {
            if (input == "a" || input == "A") { addDish(con, r.id); return; }

            char action = 0;
            int idx = 0;
            if (!splitCommand(input, action, n, idx)) {
                throw InputValidationException("Неверная команда!");
            }
            if (action == 'p') changeDishPrice(con, dishes[idx - 1]);
            else if (action == 'd') deleteDish(con, dishes[idx - 1]);
            else throw InputValidationException("Неверная команда!");
            });
    }
}

// ====================== ЗАКАЗЫ ======================

static vector<AdminOrder> loadOrders(sql::Connection* con, const string& status, int orderId) {
    vector<AdminOrder> list;
    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "SELECT o.order_id, o.restaurant_id, r.name AS rest_name, "
            "CONCAT(u.name, ' ', u.surname) AS client_name, o.status, o.delivery_address, "
            "o.total_price, o.created_at, o.comment "
            "FROM orders o "
            "JOIN restaurants r ON o.restaurant_id = r.restaurant_id "
            "JOIN users u ON o.client_id = u.id "
            "WHERE (? = '' OR o.status = ?) AND (? = 0 OR o.order_id = ?) "
            "ORDER BY o.created_at DESC"));
        ps->setString(1, status);
        ps->setString(2, status);
        ps->setInt(3, orderId);
        ps->setInt(4, orderId);
        unique_ptr<sql::ResultSet> res(ps->executeQuery());
        while (res->next()) {
            AdminOrder o;
            o.id = res->getInt("order_id");
            o.restaurantId = res->getInt("restaurant_id");
            o.restaurantName = res->getString("rest_name");
            o.clientName = res->getString("client_name");
            o.status = res->getString("status");
            o.address = res->getString("delivery_address");
            o.total = res->getDouble("total_price");
            o.createdAt = res->getString("created_at");
            o.comment = res->getString("comment");
            list.push_back(o);
        }
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка загрузки заказов: ") + e.what());
    }
    return list;
}

static vector<OrderItemInfo> loadOrderItems(sql::Connection* con, int orderId) {
    vector<OrderItemInfo> items;
    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "SELECT oi.dish_id, d.name, oi.quantity, d.price "
            "FROM order_items oi JOIN dishes d ON d.dish_id = oi.dish_id "
            "WHERE oi.order_id = ?"));
        ps->setInt(1, orderId);
        unique_ptr<sql::ResultSet> res(ps->executeQuery());
        while (res->next()) {
            OrderItemInfo it;
            it.dishId = res->getInt("dish_id");
            it.name = res->getString("name");
            it.qty = res->getInt("quantity");
            it.price = res->getDouble("price");
            items.push_back(it);
        }
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка загрузки состава: ") + e.what());
    }
    return items;
}

static void printOrderList(const vector<AdminOrder>& list) {
    vector<int> w = { 5, 9, 18, 20, 12, 12, 16 };
    printSeparator(w);
    printRow(w, { "No", "ID", "Ресторан", "Клиент", "Статус", "Сумма", "Дата" });
    printSeparator(w);
    for (size_t i = 0; i < list.size(); i++) {
        const AdminOrder& o = list[i];
        printRow(w, { "[" + to_string(i + 1) + "]", "#" + to_string(o.id), o.restaurantName,
                      o.clientName, o.status, toStr(o.total, 2) + " BYN", o.createdAt.substr(0, 16) });
    }
    printSeparator(w);
}

static void printItems(const vector<OrderItemInfo>& items) {
    vector<int> w = { 5, 30, 10, 12, 12 };
    printSeparator(w);
    printRow(w, { "No", "Блюдо", "Кол-во", "Цена", "Сумма" });
    printSeparator(w);
    for (size_t i = 0; i < items.size(); i++) {
        const OrderItemInfo& it = items[i];
        printRow(w, { "[" + to_string(i + 1) + "]", it.name, to_string(it.qty) + " шт.",
                      toStr(it.price, 2), toStr(it.price * it.qty, 2) });
    }
    printSeparator(w);
}

// Пересчёт суммы заказа по текущим ценам блюд
static void recalcTotal(sql::Connection* con, int orderId) {
    unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
        "UPDATE orders SET total_price = (SELECT COALESCE(SUM(d.price * oi.quantity), 0) "
        "FROM order_items oi JOIN dishes d ON d.dish_id = oi.dish_id WHERE oi.order_id = ?) "
        "WHERE order_id = ?"));
    ps->setInt(1, orderId);
    ps->setInt(2, orderId);
    ps->executeUpdate();
}

static void addDishToOrder(sql::Connection* con, int orderId, int restaurantId) {
    vector<AdminDish> all = loadDishes(con, restaurantId);
    vector<AdminDish> active;
    for (const auto& d : all) if (d.active) active.push_back(d);

    system("cls");
    UIManager::printMenuHeader("Добавление блюда в заказ");
    if (active.empty()) {
        throw OrderException("В ресторане нет активных блюд.");
    }
    printDishList(active);

    string numInput = readLine("\nНомер блюда (0 - отмена): ");
    if (numInput == "0") return;
    int idx = parseIndex(numInput, (int)active.size());
    if (!idx) {
        throw InputValidationException("Неверный номер блюда!");
    }
    int qty = 0;
    if (!readInt("Количество: ", qty) || qty <= 0) {
        throw InputValidationException("Некорректное количество!");
    }

    try {
        unique_ptr<sql::PreparedStatement> upd(con->prepareStatement(
            "UPDATE order_items SET quantity = quantity + ? WHERE order_id = ? AND dish_id = ?"));
        upd->setInt(1, qty);
        upd->setInt(2, orderId);
        upd->setInt(3, active[idx - 1].id);

        if (upd->executeUpdate() == 0) {
            unique_ptr<sql::PreparedStatement> ins(con->prepareStatement(
                "INSERT INTO order_items (order_id, dish_id, quantity) VALUES (?, ?, ?)"));
            ins->setInt(1, orderId);
            ins->setInt(2, active[idx - 1].id);
            ins->setInt(3, qty);
            ins->executeUpdate();
        }
        recalcTotal(con, orderId);
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка добавления: ") + e.what());
    }
    syncFilesAfterWrite();
    UIManager::printSuccess("Блюдо добавлено, сумма пересчитана.");
    waitKey();
}

// Изменение состава заказа (только для статуса 'Новый')
static void editOrderItems(sql::Connection* con, int orderId, int restaurantId) {
    while (true) {
        vector<OrderItemInfo> items = loadOrderItems(con, orderId);
        int n = (int)items.size();

        system("cls");
        UIManager::printMenuHeader("Состав заказа #" + to_string(orderId));
        printItems(items);

        cout << "\n=== КОМАНДЫ ===\n";
        if (n > 0) cout << "[1-" << n << "] - Изменить количество (0 - удалить позицию)\n";
        cout << "[a] - Добавить блюдо\n";
        cout << "[0] - Назад\n";

        string input = readLine("\nВаш выбор: ");
        if (input == "0") return;

        runAction([&]() {
            if (input == "a" || input == "A") { addDishToOrder(con, orderId, restaurantId); return; }

            int idx = parseIndex(input, n);
            if (!idx) {
                throw InputValidationException("Неверная команда!");
            }
            const OrderItemInfo item = items[idx - 1];

            int qty = -1;
            if (!readInt("Новое количество (0 - удалить): ", qty) || qty < 0) {
                throw InputValidationException("Некорректное количество!");
            }
            if (qty == 0 && n == 1) {
                throw OrderException("В заказе должна остаться хотя бы одна позиция. Чтобы убрать заказ, отмените его.");
            }

            try {
                if (qty == 0) {
                    unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
                        "DELETE FROM order_items WHERE order_id = ? AND dish_id = ?"));
                    ps->setInt(1, orderId);
                    ps->setInt(2, item.dishId);
                    ps->executeUpdate();
                }
                else {
                    unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
                        "UPDATE order_items SET quantity = ? WHERE order_id = ? AND dish_id = ?"));
                    ps->setInt(1, qty);
                    ps->setInt(2, orderId);
                    ps->setInt(3, item.dishId);
                    ps->executeUpdate();
                }
                recalcTotal(con, orderId);
            }
            catch (sql::SQLException& e) {
                throw StorageException(string("Ошибка изменения состава: ") + e.what());
            }
            syncFilesAfterWrite();
            UIManager::printSuccess("Состав обновлен, сумма пересчитана.");
            waitKey();
            });
    }
}

static void changeAddress(sql::Connection* con, int orderId) {
    string addr = readLine("Новый адрес доставки: ");
    if (addr.empty()) {
        throw InputValidationException("Адрес не может быть пустым!");
    }
    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "UPDATE orders SET delivery_address = ? WHERE order_id = ? AND status = 'Новый'"));
        ps->setString(1, addr);
        ps->setInt(2, orderId);
        if (ps->executeUpdate() == 0) throw OrderException("Заказ уже не в статусе 'Новый'.");
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка изменения адреса: ") + e.what());
    }
    syncFilesAfterWrite();
    UIManager::printSuccess("Адрес изменен.");
    waitKey();
}

static void cancelOrder(sql::Connection* con, int orderId) {
    if (!confirm("Отменить заказ #" + to_string(orderId) + "?")) return;
    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "UPDATE orders SET status = 'Отменен' WHERE order_id = ? AND status IN ('Новый', 'В доставке')"));
        ps->setInt(1, orderId);
        if (ps->executeUpdate() == 0) throw OrderException("Заказ нельзя отменить в текущем статусе.");
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка отмены: ") + e.what());
    }
    recordAction("Заказ", "Администратор отменил заказ #" + to_string(orderId) + " (статус: Отменен)");
    UIManager::printSuccess("Заказ #" + to_string(orderId) + " отменен.");
    waitKey();
}

static void orderDetails(sql::Connection* con, int orderId) {
    while (true) {
        vector<AdminOrder> found = loadOrders(con, "", orderId);
        if (found.empty()) {
            throw OrderException("Заказ не найден.");
        }
        const AdminOrder o = found[0];
        vector<OrderItemInfo> items = loadOrderItems(con, orderId);
        bool isNew = o.status == "Новый";
        bool canCancel = o.status == "Новый" || o.status == "В доставке";

        system("cls");
        UIManager::printMenuHeader("Заказ #" + to_string(o.id));
        cout << "Ресторан: " << o.restaurantName << "\n";
        cout << "Клиент:   " << o.clientName << "\n";
        cout << "Статус:   " << o.status << "\n";
        cout << "Адрес:    " << o.address << "\n";
        cout << "Комментарий: " << (o.comment.empty() ? "нет" : o.comment) << "\n";
        cout << "Сумма:    " << toStr(o.total, 2) << " BYN\n";
        cout << "Создан:   " << o.createdAt.substr(0, 16) << "\n\n";
        printItems(items);

        cout << "\n=== КОМАНДЫ ===\n";
        if (isNew) {
            cout << "[1] - Изменить состав заказа\n";
            cout << "[2] - Изменить адрес доставки\n";
        }
        if (canCancel) cout << "[3] - Отменить заказ\n";
        cout << "[0] - Назад\n";

        string input = readLine("\nВаш выбор: ");
        if (input == "0") return;

        runAction([&]() {
            if (input == "1" && isNew) editOrderItems(con, o.id, o.restaurantId);
            else if (input == "2" && isNew) changeAddress(con, o.id);
            else if (input == "3" && canCancel) cancelOrder(con, o.id);
            else throw OrderException("Эта команда недоступна для статуса заказа.");
            });
    }
}

static void ordersMenu(sql::Connection* con) {
    string statusFilter;
    while (true) {
        vector<AdminOrder> orders = loadOrders(con, statusFilter, 0);
        int n = (int)orders.size();

        system("cls");
        UIManager::printMenuHeader("Управление заказами");
        cout << "Фильтр по статусу: " << (statusFilter.empty() ? "все заказы" : statusFilter) << "\n\n";
        if (orders.empty()) cout << "Заказов нет.\n";
        else printOrderList(orders);

        cout << "\n=== КОМАНДЫ ===\n";
        if (n > 0) cout << "[1-" << n << "] - Открыть заказ\n";
        cout << "[f] - Сменить фильтр по статусу\n";
        cout << "[0] - Назад\n";

        string input = readLine("\nВаш выбор: ");
        if (input == "0") return;

        runAction([&]() {
            if (input == "f" || input == "F") {
                system("cls");
                UIManager::printMenuHeader("Фильтр по статусу");
                cout << "[0] Все заказы\n[1] Новый\n[2] В доставке\n[3] Доставлен\n[4] Отменен\n";
                int choice = -1;
                if (!readInt("\nВаш выбор: ", choice) || choice < 0 || choice > 4) {
                    throw InputValidationException("Неверный выбор!");
                }
                statusFilter = (choice == 0) ? "" : ORDER_STATUSES[choice - 1];
                return;
            }

            int idx = parseIndex(input, n);
            if (!idx) {
                throw InputValidationException("Неверная команда!");
            }
            orderDetails(con, orders[idx - 1].id);
            });
    }
}

// ====================== ПОЛЬЗОВАТЕЛИ ======================

static vector<AdminUser> loadUsers(sql::Connection* con, const string& surnameFilter) {
    vector<AdminUser> list;
    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "SELECT id, login, name, surname, phone, user_rights, is_blocked "
            "FROM users WHERE surname LIKE ? ORDER BY surname, name"));
        ps->setString(1, "%" + surnameFilter + "%");
        unique_ptr<sql::ResultSet> res(ps->executeQuery());
        while (res->next()) {
            AdminUser u;
            u.id = res->getInt("id");
            u.login = res->getString("login");
            u.name = res->getString("name");
            u.surname = res->getString("surname");
            u.phone = res->getString("phone");
            u.role = res->getString("user_rights");
            u.blocked = res->getBoolean("is_blocked");
            list.push_back(u);
        }
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка загрузки пользователей: ") + e.what());
    }
    return list;
}

static void printUserList(const vector<AdminUser>& list) {
    vector<int> w = { 5, 30, 15, 15, 15, 12 };
    printSeparator(w);
    printRow(w, { "No", "ФИ", "Логин", "Телефон", "Роль", "Статус" });
    printSeparator(w);
    for (size_t i = 0; i < list.size(); i++) {
        const AdminUser& u = list[i];
        printRow(w, { "[" + to_string(i + 1) + "]", u.surname + " " + u.name, u.login, u.phone,
                      roleRus(u.role), u.blocked ? "Заблокирован" : "Активен" });
    }
    printSeparator(w);
}

// Есть ли у курьера заказ в статусе 'В доставке'
static bool hasDeliveringOrders(sql::Connection* con, int courierId) {
    unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
        "SELECT COUNT(*) FROM orders WHERE courier_id = ? AND status = 'В доставке'"));
    ps->setInt(1, courierId);
    unique_ptr<sql::ResultSet> res(ps->executeQuery());
    return res->next() && res->getInt(1) > 0;
}

static void addUser(sql::Connection* con) {
    system("cls");
    UIManager::printMenuHeader("Добавление пользователя");
    string login = readLine("Логин: ");
    cout << "Пароль: ";
    string password = getPasswordWindows();
    string surname = readLine("Фамилия: ");
    string name = readLine("Имя: ");
    string phone = readLine("Телефон: ");
    cout << "[1] Клиент\n[2] Курьер\n[3] Администратор\n";
    int roleChoice = 0;
    readInt("Роль: ", roleChoice);

    if (login.empty() || password.empty() || surname.empty() || name.empty() || phone.empty()
        || roleChoice < 1 || roleChoice > 3) {
        throw InputValidationException("Заполните все поля и выберите роль!");
    }
    string role = roleChoice == 1 ? "Client" : (roleChoice == 2 ? "Courier" : "Admin");
    string salt = generateSalt();

    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "INSERT INTO users (login, password_hash, password_salt, user_rights, name, surname, phone, is_blocked, created_at) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, 0, CURDATE())"));
        ps->setString(1, login);
        ps->setString(2, Hash(password, salt));
        ps->setString(3, salt);
        ps->setString(4, role);
        ps->setString(5, name);
        ps->setString(6, surname);
        ps->setString(7, phone);
        ps->executeUpdate();
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Не удалось добавить пользователя (возможно, логин или телефон уже заняты): ") + e.what());
    }
    recordAction("Пользователь", "Создан пользователь " + surname + " " + name + " (" + roleRus(role) + ", логин: " + login + ")");
    UIManager::printSuccess("Пользователь добавлен.");
    waitKey();
}

static void toggleBlock(sql::Connection* con, const AdminUser& u) {
    if (u.role == "Admin") {
        throw InputValidationException("Администраторов нельзя блокировать.");
    }
    bool newState = !u.blocked;
    if (!confirm(string(newState ? "Заблокировать" : "Разблокировать") + " пользователя "
        + u.surname + " " + u.name + "?")) return;
    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "UPDATE users SET is_blocked = ? WHERE id = ?"));
        ps->setBoolean(1, newState);
        ps->setInt(2, u.id);
        ps->executeUpdate();
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка блокировки: ") + e.what());
    }
    recordAction("Пользователь", string(newState ? "Заблокирован" : "Разблокирован") + " пользователь " + u.surname + " " + u.name + " (ID #" + to_string(u.id) + ")");
    UIManager::printSuccess(newState ? "Пользователь заблокирован." : "Пользователь разблокирован.");
    waitKey();
}

static void changeRole(sql::Connection* con, const AdminUser& u) {
    if (u.role == "Admin") {
        throw InputValidationException("Роль администратора менять нельзя.");
    }
    system("cls");
    UIManager::printMenuHeader("Смена роли: " + u.surname + " " + u.name);
    cout << "Текущая роль: " << roleRus(u.role) << "\n\n";
    cout << "[1] Клиент\n[2] Курьер\n[3] Администратор\n[0] Отмена\n";

    int choice = -1;
    readInt("\nНовая роль: ", choice);
    if (choice == 0) return;
    string newRole = choice == 1 ? "Client" : (choice == 2 ? "Courier" : (choice == 3 ? "Admin" : ""));
    if (newRole.empty() || newRole == u.role) {
        throw InputValidationException("Неверный выбор роли!");
    }
    try {
        if (u.role == "Courier" && hasDeliveringOrders(con, u.id)) {
            throw OrderException("Нельзя сменить роль: у курьера есть заказ в статусе 'В доставке'.");
        }
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement(
            "UPDATE users SET user_rights = ? WHERE id = ?"));
        ps->setString(1, newRole);
        ps->setInt(2, u.id);
        ps->executeUpdate();
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка смены роли: ") + e.what());
    }
    recordAction("Пользователь", "Изменена роль пользователя " + u.surname + " " + u.name + ": " + roleRus(u.role) + " -> " + roleRus(newRole));
    UIManager::printSuccess("Роль изменена на: " + roleRus(newRole));
    waitKey();
}

// Удаление пользователя вместе с его заказами (как клиента)
static void deleteUser(sql::Connection* con, const AdminUser& u) {
    if (u.role == "Admin") {
        throw InputValidationException("Администраторов нельзя удалять.");
    }
    if (!confirm("Удалить пользователя " + u.surname + " " + u.name + " и все его заказы?")) return;

    try {
        if (u.role == "Courier" && hasDeliveringOrders(con, u.id)) {
            throw OrderException("Нельзя удалить курьера, у которого есть заказ в статусе 'В доставке'.");
        }

        con->setAutoCommit(false);

        unique_ptr<sql::PreparedStatement> ps1(con->prepareStatement(
            "DELETE oi FROM order_items oi JOIN orders o ON o.order_id = oi.order_id WHERE o.client_id = ?"));
        ps1->setInt(1, u.id);
        ps1->executeUpdate();

        unique_ptr<sql::PreparedStatement> ps2(con->prepareStatement(
            "DELETE FROM orders WHERE client_id = ?"));
        ps2->setInt(1, u.id);
        ps2->executeUpdate();

        // Если пользователь был курьером, его доставленные заказы остаются в истории без курьера
        unique_ptr<sql::PreparedStatement> ps3(con->prepareStatement(
            "UPDATE orders SET courier_id = NULL WHERE courier_id = ?"));
        ps3->setInt(1, u.id);
        ps3->executeUpdate();

        unique_ptr<sql::PreparedStatement> ps4(con->prepareStatement(
            "DELETE FROM users WHERE id = ?"));
        ps4->setInt(1, u.id);
        ps4->executeUpdate();

        con->commit();
        con->setAutoCommit(true);
    }
    catch (sql::SQLException& e) {
        con->rollback();
        con->setAutoCommit(true);
        throw StorageException(string("Ошибка удаления: ") + e.what());
    }
    recordAction("Пользователь", "Удалён пользователь " + u.surname + " " + u.name + " (ID #" + to_string(u.id) + ")");
    UIManager::printSuccess("Пользователь и его заказы удалены.");
    waitKey();
}

static void usersMenu(sql::Connection* con) {
    string surnameFilter;
    while (true) {
        vector<AdminUser> users = loadUsers(con, surnameFilter);
        int n = (int)users.size();

        system("cls");
        UIManager::printMenuHeader("Управление пользователями");
        cout << "Поиск по фамилии: " << (surnameFilter.empty() ? "нет" : surnameFilter) << "\n\n";
        if (users.empty()) cout << "Пользователи не найдены.\n";
        else printUserList(users);

        cout << "\n=== КОМАНДЫ ===\n";
        cout << "[a] - Добавить пользователя\n";
        cout << "[s] - Поиск по фамилии (пустой ввод - сбросить)\n";
        if (n > 0) {
            cout << "[b+номер] (например b1) - Заблокировать / разблокировать\n";
            cout << "[r+номер] (например r1) - Сменить роль\n";
            cout << "[d+номер] (например d1) - Удалить пользователя вместе с заказами\n";
        }
        cout << "[0] - Назад\n";

        string input = readLine("\nВаш выбор: ");
        if (input == "0") return;

        runAction([&]() {
            if (input == "a" || input == "A") { addUser(con); return; }
            if (input == "s" || input == "S") { surnameFilter = readLine("Фамилия: "); return; }

            char action = 0;
            int idx = 0;
            if (!splitCommand(input, action, n, idx)) {
                throw InputValidationException("Неверная команда!");
            }
            if (action == 'b') toggleBlock(con, users[idx - 1]);
            else if (action == 'r') changeRole(con, users[idx - 1]);
            else if (action == 'd') deleteUser(con, users[idx - 1]);
            else throw InputValidationException("Неверная команда!");
            });
    }
}

// Смена пароля администратора: сначала старый, затем новый дважды
static void changePassword(sql::Connection* con, int adminId) {
    system("cls");
    UIManager::printMenuHeader("Смена пароля");
    try {
        unique_ptr<sql::PreparedStatement> ps(con->prepareStatement("SELECT password_hash, password_salt FROM users WHERE id = ?"));
        ps->setInt(1, adminId);
        unique_ptr<sql::ResultSet> res(ps->executeQuery());
        if (!res->next()) {
            throw StorageException("Пользователь не найден.");
        }
        string storedHash = res->getString("password_hash").c_str();
        string storedSalt = res->getString("password_salt").c_str();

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
        unique_ptr<sql::PreparedStatement> up(con->prepareStatement("UPDATE users SET password_hash = ?, password_salt = ? WHERE id = ?"));
        up->setString(1, Hash(p1, newSalt));
        up->setString(2, newSalt);
        up->setInt(3, adminId);
        up->executeUpdate();
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка смены пароля: ") + e.what());
    }
    recordAction("Пользователь", "Администратор ID #" + to_string(adminId) + " сменил пароль");
    UIManager::printSuccess("Пароль изменен.");
    waitKey();
}

// Просмотр буфера истории действий: читает весь файл action_history.txt в HistoryBuffer<HistoryRecord>
static void historyBufferMenu() {
    while (true) {
        bool corrupted = false;
        HistoryBuffer<HistoryRecord> history = loadHistoryFromFile(corrupted);
        getActionHistory() = history;

        system("cls");
        UIManager::printMenuHeader("История действий (динамический буфер)");
        cout << "Записей: " << history.size() << " | Вместимость: " << history.capacity() << "\n";

        if (corrupted) {
            UIManager::printError("Обнаружены повреждённые строки или ошибка чтения файла истории. Рекомендуется очистить буфер.");
        }
        cout << "\n";

        if (history.empty()) {
            cout << "Записей в истории пока нет.\n\n";
        }
        else {
            vector<int> w = { 5, 19, 14, 72 };
            printSeparator(w);
            printRow(w, { "No", "Время", "Раздел", "Событие" });
            printSeparator(w);
            for (size_t i = 0; i < history.size(); ++i) {
                const HistoryRecord& rec = history[i];
                printRow(w, { "[" + to_string(i + 1) + "]", rec.timestamp, rec.category, rec.description });
            }
            printSeparator(w);
            cout << "\n";
        }

        cout << "[c] - Очистить буфер и файл истории\n";
        cout << "[0] - Назад\n";

        string input = readLine("\nВаш выбор: ");
        if (input == "0") return;
        if (input == "c" || input == "C") {
            if (confirm("Очистить историю действий?")) {
                getActionHistory().clear();
                clearHistoryFile();
                UIManager::printSuccess("История очищена.");
                waitKey();
            }
        }
        else {
            runAction([&]() { throw InputValidationException("Неверная команда!"); });
        }
    }
}

// ====================== ГЛАВНОЕ МЕНЮ АДМИНИСТРАТОРА ======================

void menuAdmin(int adminId) {
    auto con = connectToDatabase();
    if (!con) {
        UIManager::printError("Не удалось подключиться к базе данных!");
        waitKey();
        return;
    }

    while (true) {
        system("cls");
        UIManager::printMenuHeader("Меню администратора");
        UIManager::printMenuItem(1, "Рестораны и блюда");
        UIManager::printMenuItem(2, "Заказы");
        UIManager::printMenuItem(3, "Пользователи");
        UIManager::printMenuItem(4, "Сменить пароль");
        UIManager::printMenuItem(5, "История действий");
        UIManager::printMenuItem(0, "Выход");

        string input = readLine("\nВаш выбор: ");
        if (input == "0") return;

        runAction([&]() {
            if (input == "1") restaurantsMenu(con.get());
            else if (input == "2") ordersMenu(con.get());
            else if (input == "3") usersMenu(con.get());
            else if (input == "4") changePassword(con.get(), adminId);
            else if (input == "5") historyBufferMenu();
            else throw InputValidationException("Неверный выбор!");
            });
    }
}