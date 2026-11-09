#include "user.h"
#include <iostream>
#include <string>
#include <cstring>

using namespace std;

User::User(int id) {
	this->id = id;
	login.fill('\0');
	password_hash.fill('\0');
	user_rights.fill('\0');
	name.fill('\0');
	surname.fill('\0');
	phone.fill('\0');
	is_blocked = true;
	created_at.fill('\0');
}

User::User(int id, const char* login_str, const char* password_hash_str,
	const char* user_rights_str, const char* name_str, const char* surname_str,
	const char* phone_str, const char* created_at_str) {
	this->id = id;
	strcpy_s(this->login.data(), 45, login_str);
	strcpy_s(this->password_hash.data(), 255, password_hash_str);
	strcpy_s(this->user_rights.data(), 25, user_rights_str);
	strcpy_s(this->name.data(), 25, name_str);
	strcpy_s(this->surname.data(), 25, surname_str);
	strcpy_s(this->phone.data(), 25, phone_str);
	is_blocked = false;
	strcpy_s(this->created_at.data(), 12, created_at_str);
}

User::~User() {
	// std::array автоматически очищается при удалении объекта
}

int User::getId() {
	return id;
}