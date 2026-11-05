#include <mysql/jdbc.h>
#include <memory>
#include <iostream>

std::unique_ptr<sql::Connection> connectToDatabase() {
    try {
        sql::Driver* driver = get_driver_instance();
        if (!driver) {
            std::cerr << "Не удалось получить драйвер MySQL!\n";
            return nullptr;
        }

        // Передаем параметры через sql::SQLString, чтобы C++ корректно выделил память под строки
        std::unique_ptr<sql::Connection> con(
            driver->connect(
                sql::SQLString("tcp://127.0.0.1:3306"),
                sql::SQLString("root"),
                sql::SQLString("12345")
            )
        );

        con->setSchema("logins");
        return con;
    }
    catch (sql::SQLException& e) {
        std::cerr << "Ошибка SQL: " << e.what() << std::endl;
        return nullptr;
    }
}