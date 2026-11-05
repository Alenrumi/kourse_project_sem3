#include <mysql/jdbc.h>
#include <iostream>
#include <windows.h>
#include <string>
#include "user.h"
#include "authorization.h"
#include "bd.h"

int main() {
	SetConsoleCP(60051);
	SetConsoleOutputCP(60051);

	registerу(connectToDatabase().get());
	return 0;
}