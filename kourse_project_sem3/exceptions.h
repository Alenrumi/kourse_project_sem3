#pragma once
#include <stdexcept>
#include <string>

// Базовый класс всех ошибок приложения
class AppException : public std::runtime_error {
public:
    explicit AppException(const std::string& message) : std::runtime_error(message) {}
};

// Ошибка хранилища данных (сейчас база, потом бинарные файлы)
class StorageException : public AppException {
public:
    explicit StorageException(const std::string& message) : AppException(message) {}
};

// Неверный ввод пользователя
class InputValidationException : public AppException {
public:
    explicit InputValidationException(const std::string& message) : AppException(message) {}
};

// Ошибки заказа: пустая корзина, недоступное блюдо, неверный статус
class OrderException : public AppException {
public:
    explicit OrderException(const std::string& message) : AppException(message) {}
};