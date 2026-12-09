#pragma once
#include <string>
#include <memory>
#include <ostream>
#include <mysql/jdbc.h>

using namespace std;

// УРОВЕНЬ 1: Абстрактный базовый класс
class MenuItem {
protected:
    int id;
    int id_restaurant;
    string name;
    double price;
    string description;
    int calories;

public:
    MenuItem(int id, int restId, string n, double p, string desc, int cal);
    virtual ~MenuItem() = default;

    // Чисто виртуальная функция для вывода полной карточки объекта
    virtual void displayFullInfo() const = 0;

    // Виртуальные геттеры для красивого вывода в общую таблицу меню
    virtual double getWeightOrVolume() const = 0;
    virtual string getItemTypeRus() const = 0;
    virtual string getVegetarianStatus() const = 0;

    // Базовые геттеры
    int getId() const { return id; }
    string getName() const { return name; }
    double getPrice() const { return price; }
};

// УРОВЕНЬ 2А: Обычные блюда
class Dish : public MenuItem {
private:
    string ingredient;
    double weight;
    bool isVegetarian;

    // Конструктор закрыт: блюдо создает только фабрика
    Dish(int id, int restId, string n, double p, string desc, int cal, string ing, double w, bool veg);
    friend class MenuItemFactory;

public:
    void displayFullInfo() const override;

    double getWeightOrVolume() const override { return weight; }
    string getItemTypeRus() const override { return "Блюдо"; }
    string getVegetarianStatus() const override { return isVegetarian ? "Да" : "Нет"; }
};

// УРОВЕНЬ 2Б: Промежуточный класс для напитков
class Drink : public MenuItem {
protected:
    double volume;

public:
    Drink(int id, int restId, string n, double p, string desc, int cal, double vol);
    double getWeightOrVolume() const override { return volume; }
    string getVegetarianStatus() const override { return "Да"; } // Напитки по умолчанию подходят вегетарианцам
};

// УРОВЕНЬ 3А: Холодные напитки
class ColdBeverage : public Drink {
private:
    bool hasIce;

    // Конструктор закрыт: напиток создает только фабрика
    ColdBeverage(int id, int restId, string n, double p, string desc, int cal, double vol, bool ice);
    friend class MenuItemFactory;

public:
    void displayFullInfo() const override;
    string getItemTypeRus() const override { return "Холодн. напиток"; }
};

// УРОВЕНЬ 3Б: Горячие напитки
class HotBeverage : public Drink {
private:
    double temperature;

    // Конструктор закрыт: напиток создает только фабрика
    HotBeverage(int id, int restId, string n, double p, string desc, int cal, double vol, double temp);
    friend class MenuItemFactory;

public:
    void displayFullInfo() const override;
    string getItemTypeRus() const override { return "Горячий напиток"; }
};

// ПАТТЕРН ФАБРИКА (Factory Method)
// Дружественный класс: единственный, кто может создавать блюда и напитки
class MenuItemFactory {
public:
    static unique_ptr<MenuItem> createFromResultSet(sql::ResultSet* res);
};

// Вывод блюда в поток: строка "Название — цена BYN"
ostream& operator<<(ostream& os, const MenuItem& item);

// Сравнение блюд по цене: дешевле — меньше
bool operator<(const MenuItem& a, const MenuItem& b);