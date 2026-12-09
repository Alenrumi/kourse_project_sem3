#include "menuItem.h"
#include <iostream>
#include <iomanip>

// --- MenuItem ---
MenuItem::MenuItem(int id, int restId, string n, double p, string desc, int cal)
    : id(id), id_restaurant(restId), name(n), price(p), description(desc), calories(cal) {}

// --- Dish ---
Dish::Dish(int id, int restId, string n, double p, string desc, int cal, string ing, double w, bool veg)
    : MenuItem(id, restId, n, p, desc, cal), ingredient(ing), weight(w), isVegetarian(veg) {}

void Dish::displayFullInfo() const {
    cout << "========================================\n";
    cout << " [БЛЮДO] " << name << "\n";
    cout << "----------------------------------------\n";
    cout << " Цена:          " << price << " BYN\n";
    cout << " Вес:           " << weight << " г\n";
    cout << " Калорийность:  " << calories << " ккал\n";
    cout << " Вегетарианское:" << (isVegetarian ? " Да" : " Нет") << "\n";
    cout << " Состав:        " << ingredient << "\n";
    cout << " Описание:      " << description << "\n";
    cout << "========================================\n";
}

// --- Drink ---
Drink::Drink(int id, int restId, string n, double p, string desc, int cal, double vol)
    : MenuItem(id, restId, n, p, desc, cal), volume(vol) {}

// --- ColdBeverage ---
ColdBeverage::ColdBeverage(int id, int restId, string n, double p, string desc, int cal, double vol, bool ice)
    : Drink(id, restId, n, p, desc, cal, vol), hasIce(ice) {}

void ColdBeverage::displayFullInfo() const {
    cout << "========================================\n";
    cout << " [ХОЛОДНЫЙ НАПИТОК] " << name << "\n";
    cout << "----------------------------------------\n";
    cout << " Цена:          " << price << " BYN\n";
    cout << " Объем:         " << volume << " мл\n";
    cout << " Калорийность:  " << calories << " ккал\n";
    cout << " Наличие льда:  " << (hasIce ? "Со льдом" : "Без льда") << "\n";
    cout << " Описание:      " << description << "\n";
    cout << "========================================\n";
}

// --- HotBeverage ---
HotBeverage::HotBeverage(int id, int restId, string n, double p, string desc, int cal, double vol, double temp)
    : Drink(id, restId, n, p, desc, cal, vol), temperature(temp) {}

void HotBeverage::displayFullInfo() const {
    cout << "========================================\n";
    cout << " [ГОРЯЧИЙ НАПИТОК] " << name << "\n";
    cout << "----------------------------------------\n";
    cout << " Цена:          " << price << " BYN\n";
    cout << " Объем:         " << volume << " мл\n";
    cout << " Калорийность:  " << calories << " ккал\n";
    cout << " Температура:   " << temperature << " °C\n";
    cout << " Описание:      " << description << "\n";
    cout << "========================================\n";
}

// --- MenuItemFactory (дружественный класс: вызывает закрытые конструкторы) ---
// Важно: make_unique здесь не используем, потому что он вызывает конструктор из пространства std,
// а доступ к закрытому конструктору есть только у MenuItemFactory. Поэтому используем new напрямую.
unique_ptr<MenuItem> MenuItemFactory::createFromResultSet(sql::ResultSet* res) {
    int id = res->getInt("dish_id");
    int restId = res->getInt("restaurant_id");
    string type = res->getString("item_type");
    string name = res->getString("name");
    double price = res->getDouble("price");
    string desc = res->getString("description");
    int cal = res->getInt("calories");

    if (type == "dish") {
        string ing = res->getString("ingredient");
        double weight = res->getDouble("weight");
        bool veg = res->getBoolean("is_vegetarian");
        return unique_ptr<MenuItem>(new Dish(id, restId, name, price, desc, cal, ing, weight, veg));
    }
    else if (type == "cold_drink") {
        double vol = res->getDouble("volume");
        bool ice = res->getBoolean("has_ice");
        return unique_ptr<MenuItem>(new ColdBeverage(id, restId, name, price, desc, cal, vol, ice));
    }
    else if (type == "hot_drink") {
        double vol = res->getDouble("volume");
        double temp = res->getDouble("temperature");
        return unique_ptr<MenuItem>(new HotBeverage(id, restId, name, price, desc, cal, vol, temp));
    }
    return nullptr;
}

// --- Операторы блюд ---
ostream& operator<<(ostream& os, const MenuItem& item) {
    // Сохраняем формат и точность потока, чтобы не испортить вывод дальше
    ios::fmtflags savedFlags = os.flags();
    streamsize savedPrecision = os.precision();
    os << item.getName() << " — " << fixed << setprecision(2) << item.getPrice() << " BYN";
    os.flags(savedFlags);
    os.precision(savedPrecision);
    return os;
}

bool operator<(const MenuItem& a, const MenuItem& b) {
    return a.getPrice() < b.getPrice();
}