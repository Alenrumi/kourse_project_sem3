#pragma once
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include "menuItem.h"
#include "exceptions.h"

// Паттерн СТРАТЕГИЯ: каждый способ сортировки меню - отдельный класс с общим интерфейсом
class SortStrategy {
public:
    virtual ~SortStrategy() = default;
    virtual void sort(std::vector<std::unique_ptr<MenuItem>>& items) const = 0;
    virtual std::string description() const = 0;
};

// Шаблон: сортирует блюда по любому полю. getKey возвращает значение поля
template <typename Key>
void sortMenuBy(std::vector<std::unique_ptr<MenuItem>>& items, Key getKey, bool ascending) {
    std::sort(items.begin(), items.end(), [&](const std::unique_ptr<MenuItem>& a, const std::unique_ptr<MenuItem>& b) {
        return ascending ? getKey(*a) < getKey(*b) : getKey(*a) > getKey(*b);
        });
}

// Поле сортировки задает класс, направление (по возрастанию или убыванию) - параметр
class SortByName : public SortStrategy {
    bool ascending;
public:
    explicit SortByName(bool asc) : ascending(asc) {}
    void sort(std::vector<std::unique_ptr<MenuItem>>& items) const override {
        sortMenuBy(items, [](const MenuItem& m) { return m.getName(); }, ascending);
    }
    std::string description() const override {
        return ascending ? "Меню отсортировано по названию (А-Я)" : "Меню отсортировано по названию (Я-А)";
    }
};

class SortByPrice : public SortStrategy {
    bool ascending;
public:
    explicit SortByPrice(bool asc) : ascending(asc) {}
    void sort(std::vector<std::unique_ptr<MenuItem>>& items) const override {
        // Используем оператор < для блюд: сравнение по цене
        std::sort(items.begin(), items.end(), [this](const std::unique_ptr<MenuItem>& a, const std::unique_ptr<MenuItem>& b) {
            return ascending ? (*a < *b) : (*b < *a);
            });
    }
    std::string description() const override {
        return ascending ? "Меню отсортировано по цене (возрастание)" : "Меню отсортировано по цене (убывание)";
    }
};

class SortByWeight : public SortStrategy {
    bool ascending;
public:
    explicit SortByWeight(bool asc) : ascending(asc) {}
    void sort(std::vector<std::unique_ptr<MenuItem>>& items) const override {
        sortMenuBy(items, [](const MenuItem& m) { return m.getWeightOrVolume(); }, ascending);
    }
    std::string description() const override {
        return ascending ? "Меню отсортировано по весу/объему (возрастание)" : "Меню отсортировано по весу/объему (убывание)";
    }
};

class SortByType : public SortStrategy {
    bool ascending;
public:
    explicit SortByType(bool asc) : ascending(asc) {}
    void sort(std::vector<std::unique_ptr<MenuItem>>& items) const override {
        sortMenuBy(items, [](const MenuItem& m) { return m.getItemTypeRus(); }, ascending);
    }
    std::string description() const override {
        return ascending ? "Меню отсортировано по типу (А-Я)" : "Меню отсортировано по типу (Я-А)";
    }
};

// Выбирает стратегию по пункту меню; неизвестный пункт бросает InputValidationException
inline std::unique_ptr<SortStrategy> makeSortStrategy(const std::string& input) {
    if (input == "1") return std::make_unique<SortByName>(true);
    if (input == "2") return std::make_unique<SortByName>(false);
    if (input == "3") return std::make_unique<SortByPrice>(true);
    if (input == "4") return std::make_unique<SortByPrice>(false);
    if (input == "5") return std::make_unique<SortByWeight>(true);
    if (input == "6") return std::make_unique<SortByWeight>(false);
    if (input == "7") return std::make_unique<SortByType>(true);
    if (input == "8") return std::make_unique<SortByType>(false);
    throw InputValidationException("Неверный выбор сортировки!");
}