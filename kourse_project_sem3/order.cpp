#include "order.h"
#include <memory>
#include "exceptions.h"
#include <iostream>

// --- Реализация OrderItem ---
OrderItem::OrderItem(int dishId, int quantity)
    : dishId(dishId), quantity(quantity) {}

int OrderItem::getDishId() const {
    return dishId;
}

int OrderItem::getQuantity() const {
    return quantity;
}


// --- Реализация Order ---
int Order::nextOrderId = 1;

int Order::takeNextOrderId() {
    return nextOrderId++;
}

void Order::initIdCounter(sql::Connection* con) {
    try {
        con->setSchema("logins");
        unique_ptr<sql::Statement> st(con->createStatement());
        unique_ptr<sql::ResultSet> res(st->executeQuery("SELECT COALESCE(MAX(order_id), 0) FROM orders"));
        if (res->next()) {
            nextOrderId = res->getInt(1) + 1;
        }
    }
    catch (sql::SQLException& e) {
        throw StorageException(string("Ошибка чтения номеров заказов: ") + e.what());
    }
}

Order::Order(int clientId, int restaurantId, string deliveryAddress, double totalPrice, const map<int, int>& cart, string comment)
    : orderId(takeNextOrderId()), clientId(clientId), restaurantId(restaurantId),
    status("Новый"), deliveryAddress(deliveryAddress), totalPrice(totalPrice), comment(comment) {

    // Превращаем нашу std::map<dish_id, quantity> в вектор объектов OrderItem
    for (const auto& pair : cart) {
        items.push_back(OrderItem(pair.first, pair.second));
    }
}

bool Order::saveToDatabase(sql::Connection* con) {
    try {
        con->setSchema("logins");

        // 1. Сохраняем шапку заказа; номер уже выдан счетчиком
        unique_ptr<sql::PreparedStatement> pstmtOrder(
            con->prepareStatement("INSERT INTO orders (order_id, client_id, restaurant_id, status, delivery_address, total_price, comment) VALUES (?, ?, ?, ?, ?, ?, ?)")
        );
        pstmtOrder->setInt(1, orderId);
        pstmtOrder->setInt(2, clientId);
        pstmtOrder->setInt(3, restaurantId);
        pstmtOrder->setString(4, status);
        pstmtOrder->setString(5, deliveryAddress);
        pstmtOrder->setDouble(6, totalPrice);
        pstmtOrder->setString(7, comment);
        pstmtOrder->executeUpdate();

        // 2. Сохраняем каждую позицию из корзины в таблицу order_items
        for (const auto& item : items) {
            unique_ptr<sql::PreparedStatement> pstmtItem(
                con->prepareStatement("INSERT INTO order_items (order_id, dish_id, quantity) VALUES (?, ?, ?)")
            );
            pstmtItem->setInt(1, orderId);
            pstmtItem->setInt(2, item.getDishId());
            pstmtItem->setInt(3, item.getQuantity());
            pstmtItem->executeUpdate();
        }

        return true;
    }
    catch (sql::SQLException& e) {
        // Ошибку показывает меню клиента, а не общее «не удалось сохранить»
        throw StorageException(string("Ошибка при сохранении заказа: ") + e.what());
    }
}