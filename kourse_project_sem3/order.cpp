#include "order.h"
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
Order::Order(int clientId, int restaurantId, string deliveryAddress, double totalPrice, const map<int, int>& cart, string comment)
    : orderId(-1), clientId(clientId), restaurantId(restaurantId),
    status("Новый"), deliveryAddress(deliveryAddress), totalPrice(totalPrice), comment(comment) {

    // Превращаем нашу std::map<dish_id, quantity> в вектор объектов OrderItem
    for (const auto& pair : cart) {
        items.push_back(OrderItem(pair.first, pair.second));
    }
}

bool Order::saveToDatabase(sql::Connection* con) {
    try {
        con->setSchema("logins");

        // 1. Сохраняем шапку заказа в таблицу orders
        unique_ptr<sql::PreparedStatement> pstmtOrder(
            con->prepareStatement("INSERT INTO orders (client_id, restaurant_id, status, delivery_address, total_price, comment) VALUES (?, ?, ?, ?, ?, ?)")
        );
        pstmtOrder->setInt(1, clientId);
        pstmtOrder->setInt(2, restaurantId);
        pstmtOrder->setString(3, status);
        pstmtOrder->setString(4, deliveryAddress);
        pstmtOrder->setDouble(5, totalPrice);
        pstmtOrder->setString(6, comment);
        pstmtOrder->executeUpdate();

        // 2. Получаем сгенерированный базой данных order_id для только что созданного заказа
        unique_ptr<sql::Statement> stmtId(con->createStatement());
        unique_ptr<sql::ResultSet> resId(stmtId->executeQuery("SELECT LAST_INSERT_ID()"));
        if (resId->next()) {
            orderId = resId->getInt(1);
        }
        else {
            return false;
        }

        // 3. Сохраняем каждую позицию из корзины в таблицу order_items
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
        std::cerr << "Ошибка при сохранении заказа в БД: " << e.what() << std::endl;
        return false;
    }
}