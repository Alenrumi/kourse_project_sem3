#pragma once
#include <string>
#include <memory>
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

public:
    Dish(int id, int restId, string n, double p, string desc, int cal, string ing, double w, bool veg);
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

public:
    ColdBeverage(int id, int restId, string n, double p, string desc, int cal, double vol, bool ice);
    void displayFullInfo() const override;
    string getItemTypeRus() const override { return "Холодн. напиток"; }
};

// УРОВЕНЬ 3Б: Горячие напитки
class HotBeverage : public Drink {
private:
    double temperature;

public:
    HotBeverage(int id, int restId, string n, double p, string desc, int cal, double vol, double temp);
    void displayFullInfo() const override;
    string getItemTypeRus() const override { return "Горячий напиток"; }
};

// ПАТТЕРН ФАБРИКА (Factory Method)
class MenuItemFactory {
public:
    static unique_ptr<MenuItem> createFromResultSet(sql::ResultSet* res);
};