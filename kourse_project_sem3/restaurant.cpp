#include "restaurant.h"
#include "exceptions.h"

Restaurant::Restaurant()
	: restaurant_id(0), name(""), address(""), rating(0.0), cuisine("") {}

Restaurant::Restaurant(int restaurant_id, string name, string address, double rating, string cuisine)
	: restaurant_id(restaurant_id), name(name), address(address), rating(rating), cuisine(cuisine) {}

Restaurant::~Restaurant() {}

void Restaurant::setName(string n) {
	name = n;
}

void Restaurant::setAddress(string addr) {
	address = addr;
}

void Restaurant::setPhone(string p) {
	// Можно добавить отдельное поле для телефона
}

void Restaurant::setRating(double r) {
	rating = r;
}

string Restaurant::getName() const {
	return name;
}

string Restaurant::getAddress() const {
	return address;
}

double Restaurant::getRating() const {
	return rating;
}

string Restaurant::getCuisine() const {
	return cuisine;
}

int Restaurant::getId() const {
	return restaurant_id;
}

void Restaurant::displayInfo() {
	cout << "Ресторан: " << name << endl;
	cout << "Адрес: " << address << endl;
	cout << "Рейтинг: " << rating << endl;
	cout << "Кухня: " << cuisine << endl;
}

vector <Restaurant> getRestaurants(sql::Connection* con) {
	vector <Restaurant> restaurants;
	try {
		std::unique_ptr<sql::Statement> stmt(con->createStatement());
		std::unique_ptr<sql::ResultSet> res(stmt->executeQuery("SELECT * FROM restaurants WHERE is_active = 1"));
		while (res->next()) {
			int id = res->getInt("restaurant_id");
			string name = res->getString("name");
			string address = res->getString("address");
			double rating = res->getDouble("rating");
			string cuisine = res->getString("cuisine");
			restaurants.push_back(Restaurant(id, name, address, rating, cuisine));
		}
	}
	catch (sql::SQLException& e) {
		// Ошибку показывает меню клиента, а не пустой список
		throw StorageException(string("Ошибка загрузки ресторанов: ") + e.what());
	}
	return restaurants;
}