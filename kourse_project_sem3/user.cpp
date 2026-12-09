#include "user.h"
#include <iostream>
#include <string>
#include <cstring>

using namespace std;

User::User(int id) {
	this->id = id;
	this->login.fill('\0');
	this->password_hash.fill('\0');
	this->password_salt.fill('\0');
	this->user_rights.fill('\0');
	this->name.fill('\0');
	this->surname.fill('\0');
	this->phone.fill('\0');
	this->is_blocked = true;
	this->created_at.fill('\0');
}

User::User(int id, const char* login_str, const char* password_hash_str,
	const char* password_salt_str, const char* user_rights_str, const char* name_str,
	const char* surname_str, const char* phone_str, const char* created_at_str) {
	this->id = id;
	strcpy_s(this->login.data(), 45, login_str);
	strcpy_s(this->password_hash.data(), 255, password_hash_str);
	strcpy_s(this->password_salt.data(), 33, password_salt_str);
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
	return this->id;
}

string User::getFullName() {
	string fullname, name(this->name.data()), surname(this->surname.data());
	fullname = name + " " + surname;
	return fullname;
}

string User::getPhone() {
	return string(this->phone.data());
}

string User::getDate() {
	return string(this->created_at.data());
}

string User::getSalt() const {
	return string(this->password_salt.data());
}

void User::blockUser() {
	this->is_blocked = 1;
}

string User::getRights() {
	return string(this->user_rights.data());
}