#pragma once
#include <mysql/jdbc.h>
#include "user.h"

using namespace std;

User authorization(sql::Connection*);

void registerUser(sql::Connection*);

string Hash(string);

string getSqlDateTime();

string getPasswordWindows();