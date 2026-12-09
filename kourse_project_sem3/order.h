#pragma once
#include <string>
#include <vector>
#include <map>
#include <mysql/jdbc.h>

using namespace std;

// Класс для отдельной позиции в заказе (соответствует таблице order_items)
class OrderItem {
private:
    int dishId;
    int quantity;

public:
    OrderItem(int dishId, int quantity);

    int getDishId() const;
    int getQuantity() const;
};

// Класс для заказа (соответствует таблице orders)
class Order {
private:
    // Статический счетчик номеров заказов: общий для всех объектов Order
    static int nextOrderId;

    int orderId;
    int clientId;
    int restaurantId;
    string status;
    string deliveryAddress;
    double totalPrice;
    vector<OrderItem> items;
    string comment;

public:
    // Конструктор принимает данные клиента, ресторана, адрес, сумму и текущую корзину (std::map).
    // Номер заказа выдается счетчиком в момент создания
    Order(int clientId, int restaurantId, string deliveryAddress, double totalPrice, const map<int, int>& cart, string comment);

    ~Order() = default;

    // Главный метод: сохраняет шапку заказа в orders и все позиции в order_items
    bool saveToDatabase(sql::Connection* con);

    // Выдает следующий свободный номер заказа и увеличивает счетчик
    static int takeNextOrderId();

    // Выставляет счетчик так, чтобы новые номера шли после уже существующих заказов
    static void initIdCounter(sql::Connection* con);

    int getOrderId() const { return orderId; }
    string getStatus() const { return status; }
    string getComment() const { return comment; }
};