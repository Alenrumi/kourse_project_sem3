#pragma once
#include <mysql/jdbc.h>
#include <memory>

std::unique_ptr<sql::Connection> connectToDatabase();