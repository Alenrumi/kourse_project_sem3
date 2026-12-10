#pragma once
#include <iostream>
#include <string>
#include <vector>
#include <iomanip>
#include <sstream>
#include "restaurant.h"

using namespace std;

namespace UI {

	class UIManager {
	public:
		// Красивое меню с рамкой
		static void printMenuHeader(string title) {
			cout << "\n";
			cout << "============================================================\n";
			cout << "                                                            \n";
			cout << "  " << centerText(title, 56) << "  \n";
			cout << "                                                            \n";
			cout << "============================================================\n";
			cout << "\n";
		}

		// Вывод меню с пронумерованными опциями
		static void printMenuItem(int number, string text) {
			cout << "    [" << number << "] " << text << "\n";
		}

		// Таблица ресторанов
		static void printRestaurantsTable(vector<Restaurant*>& restaurants) {
			cout << "\n";
			cout << "+-----+---------------------------+----------------------------------+---------------+----------+\n";
			cout << "| No  | Ресторан                  | Адрес                            | Тип кухни     | Рейтинг  |\n";
			cout << "+-----+---------------------------+----------------------------------+---------------+----------+\n";

			for (int i = 0; i < restaurants.size(); i++) {
				string name = restaurants[i]->getName();
				string address = restaurants[i]->getAddress();
				string rating = formatRating(restaurants[i]->getRating());
				string cuisine = restaurants[i]->getCuisine();

				int nameVisualLen = visualLength(name);
				int addrVisualLen = visualLength(address);
				int cuisVisualLen = visualLength(cuisine);

				cout << "| [" << (i + 1) << "]" << (i + 1 < 10 ? " " : "") << "| " << name;
				for (int j = 0; j < 25 - nameVisualLen; j++) cout << " ";
				cout << " | " << address;
				for (int j = 0; j < 32 - addrVisualLen; j++) cout << " ";
				cout << " | " << cuisine;
				for (int j = 0; j < 13 - cuisVisualLen; j++) cout << " ";
				cout << " | " << rating;
				for (int j = 0; j < 8 - rating.length(); j++) cout << " ";
				cout << " |\n";
			}

			cout << "+-----+---------------------------+----------------------------------+---------------+----------+\n";
		}

		// Разделитель
		static void printSeparator() {
			cout << "\n==================================================\n\n";
		}

		// Сообщение об ошибке
		static void printError(string message) {
			cout << "\n[!] ОШИБКА: " << message << "\n\n";
		}

		// Сообщение об успехе
		static void printSuccess(string message) {
			cout << "\n[+] " << message << "\n\n";
		}

		// Таблица меню ресторана (добавить в public класса UIManager в ui.h)
		static void printDishesTable(const vector<unique_ptr<MenuItem>>& items) {
			cout << "\n";
			cout << "+-----+---------------------------+----------+-----------+-----------------+--------+\n";
			cout << "| No  | Название                  | Цена     | Вес/Объем | Тип             | Вегет. |\n";
			cout << "+-----+---------------------------+----------+-----------+-----------------+--------+\n";

			for (size_t i = 0; i < items.size(); i++) {
				string name = items[i]->getName();

				stringstream ssPrice;
				ssPrice << fixed << setprecision(2) << items[i]->getPrice();
				string priceStr = ssPrice.str();

				stringstream ssWeight;
				ssWeight << fixed << setprecision(0) << items[i]->getWeightOrVolume();
				string weightStr = ssWeight.str();

				string typeStr = items[i]->getItemTypeRus();
				string vegStr = items[i]->getVegetarianStatus();

				cout << "| [" << (i + 1) << "]" << (i + 1 < 10 ? " " : "") << "| " << name;
				for (int j = 0; j < 25 - visualLength(name); j++) cout << " ";

				cout << " | " << priceStr;
				for (int j = 0; j < 8 - (int)priceStr.length(); j++) cout << " ";

				cout << " | " << weightStr;
				for (int j = 0; j < 9 - (int)weightStr.length(); j++) cout << " ";

				cout << " | " << typeStr;
				for (int j = 0; j < 15 - visualLength(typeStr); j++) cout << " ";

				cout << " | " << vegStr;
				for (int j = 0; j < 6 - visualLength(vegStr); j++) cout << " ";
				cout << " |\n";
			}

			cout << "+-----+---------------------------+----------+-----------+-----------------+--------+\n";
		}
		// Вспомогательная функция - заполнение текста до нужной визуальной длины с учетом кириллицы
		static string padRight(string text, int width) {
			int vLen = visualLength(text);
			if (vLen >= width) return text;
			return text + string(width - vLen, ' ');
		}

	private:
		// Подсчёт визуальной длины строки (русские символы = 2 позиции)
		static int visualLength(const string& str) {
			int len = 0, l2 = 0;
			for (unsigned char c : str) {
				if (c > 127) {
					l2++; // Русский символ занимает 2 позиции
				}
				else {
					len += 1; // Английский символ занимает 1 позицию
				}
			}
			l2 /= 2;
			return len + l2;
		}

		// Форматирование рейтинга до 2 знаков
		static string formatRating(double rating) {
			stringstream ss;
			ss << fixed << setprecision(2) << rating;
			return ss.str();
		}

		// Вспомогательная функция - центрирование текста с учетом кириллицы
		static string centerText(string text, int width) {
			int vLen = visualLength(text);
			int padding = (width - vLen) / 2;
			if (padding < 0) padding = 0;
			int rightPadding = width - vLen - padding;
			if (rightPadding < 0) rightPadding = 0;
			return string(padding, ' ') + text + string(rightPadding, ' ');
		}

	};
}