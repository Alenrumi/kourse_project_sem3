#pragma once
// Выгрузка таблиц БД в текстовые файлы: users.txt, restaurants.txt, dishes.txt,
// orders.txt, order_items.txt. Поля разделяются символом '|'.
// Файлы пишутся в ту же папку, что и action_history.txt (текущая рабочая папка),
// ошибки записываются в export_error.txt там же.
// Все функции inline, поэтому отдельный .cpp в проект добавлять не нужно.
#include <mysql/jdbc.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include "exceptions.h"

using namespace std;
namespace fs = std::filesystem;

// Записывает текст ошибки в export_error.txt
inline void logExportError(const string& message) {
    //ofstream log("export_error.txt", ios::app);
    //if (log) log << message << "\n";
}

// Символы '|' и переводы строк внутри поля заменяются, чтобы не сломать формат строки
inline string escapeField(const string& s) {
    string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '|') out += '/';
        else if (c == '\r' || c == '\n') out += ' ';
        else out += c;
    }
    return out;
}

// Записывает все строки запроса в файл: сначала во временный, затем он заменяет основной
inline void dumpQuery(sql::Connection* con, const string& query, const string& fileName) {
    unique_ptr<sql::Statement> st(con->createStatement());
    unique_ptr<sql::ResultSet> res(st->executeQuery(query));

    const string tmp = fileName + ".tmp";
    {
        ofstream out(tmp, ios::trunc);
        if (!out) {
            throw StorageException("Не удалось создать файл: " + tmp);
        }
        const int columns = (int)res->getMetaData()->getColumnCount();
        while (res->next()) {
            for (int i = 1; i <= columns; i++) {
                if (i > 1) out << '|';
                if (!res->isNull(i)) {
                    out << escapeField(string(res->getString(i).c_str()));
                }
            }
            out << '\n';
        }
        out.flush();
        if (!out) {
            throw StorageException("Ошибка записи в файл: " + tmp);
        }
    }

    error_code ec;
    fs::rename(tmp, fileName, ec); // заменяет существующий файл
    if (ec) {
        throw StorageException("Не удалось сохранить файл " + fileName + ": " + ec.message());
    }
}

inline void exportAllToFiles(sql::Connection* con) {
    if (!con) return;
    try {
        dumpQuery(con, "SELECT * FROM users ORDER BY id", "users.txt");
        dumpQuery(con, "SELECT * FROM restaurants ORDER BY restaurant_id", "restaurants.txt");
        dumpQuery(con, "SELECT * FROM dishes ORDER BY dish_id", "dishes.txt");
        dumpQuery(con, "SELECT * FROM orders ORDER BY order_id", "orders.txt");
        dumpQuery(con, "SELECT * FROM order_items ORDER BY order_id, dish_id", "order_items.txt");
        logExportError("Выгрузка выполнена");
    }
    catch (sql::SQLException& e) {
        logExportError(string("Ошибка выгрузки в файлы: ") + e.what());
        throw StorageException(string("Ошибка выгрузки в файлы: ") + e.what());
    }
    catch (const std::exception& e) {
        logExportError(string("Ошибка выгрузки в файлы: ") + e.what());
        throw;
    }
}