#pragma once
#include <array>
#include <string>

using namespace std;

class User {
	int id;
	array<char, 45> login;
	array<char, 255> password_hash;
	array<char, 33> password_salt;
	array<char, 25> user_rights;
	array<char, 25> name;
	array<char, 25> surname;
	array<char, 25> phone;
	bool is_blocked;
	array<char, 12> created_at;
public:
	User(int);
	User(int, const char*, const char*, const char*, const char*, const char*, const char*, const char*, const char*);
	int getId();
	string getFullName();
	string getPhone();
	string getDate();
	string getSalt() const;
	void blockUser();
	string getRights();
	~User();
};