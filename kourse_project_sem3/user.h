#pragma once

class User {
	int id;
	char login[45];
	char password_hash[255];
	char user_rigths[25];
	char name[25];
	char surname[25];
	char phone[25];
	bool is_blocked;
	char created_at[12];
public:
	User(int, char[], char[]);
	User(int, char[], char[], char[], char[], char[], char[], bool, char[]);
	~User();
};