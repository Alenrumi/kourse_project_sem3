#pragma once
#include <stdexcept>
#include <string>

// Базовый класс всех ошибок программы
class AppException : public std::runtime_error {
public:
    explicit AppException(const std::string& message) : std::runtime_error(message) {}
};

// Сбой при работе с данными (база данных)
class StorageException : public AppException {
public:
    explicit StorageException(const std::string& message) : AppException(message) {}
};

// Неверный ввод пользователя (пустое поле, неверный формат, неверный пункт меню)
class InputValidationException : public AppException {
public:
    explicit InputValidationException(const std::string& message) : AppException(message) {}
};

// Нарушение правил заказа или его статуса
class OrderException : public AppException {
public:
    explicit OrderException(const std::string& message) : AppException(message) {}
};

// Доступ запрещен (например, аккаунт заблокирован)
class AccessDeniedException : public AppException {
public:
    explicit AccessDeniedException(const std::string& message) : AppException(message) {}
};