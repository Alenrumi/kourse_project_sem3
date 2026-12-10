#pragma once
#include <string>
#include <vector>
#include <mysql/jdbc.h>
#include "menuItem.h"

using namespace std;

class Restaurant {
private:
    int restaurant_id;
    string name;
    string address;
    double rating;
    string cuisine; // тип кухни

public:
    Restaurant();
	Restaurant(int, string, string, double, string);
    ~Restaurant();

    void displayInfo();
    double getAverageCheck();

    void setName(string n);
    void setAddress(string addr);
    void setPhone(string p);
    void setRating(double r);

    string getName() const;
    string getAddress() const;
    double getRating() const;
    string getCuisine() const;
    int getId() const;

	bool cmp10(const Restaurant& other) const {
		return this->name < other.name;
	}

	bool cmp11(const Restaurant& other) const {
		return this->name > other.name;
	}

	bool cmp20(const Restaurant& other) const {
		return this->rating < other.rating;
	}

	bool cmp21(const Restaurant& other) const {
		return this->rating > other.rating;
	}
};

vector <Restaurant> getRestaurants(sql::Connection*);