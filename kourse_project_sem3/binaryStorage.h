#pragma once
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace BinaryStorage {

	inline constexpr uint32_t MAGIC_HEADER = 0x4B504249; // "KPBI"
	inline constexpr uint16_t FORMAT_VERSION = 1;

	inline constexpr const char* RESTAURANTS_BIN_FILE = "restaurants.bin";
	inline constexpr const char* ORDERS_BIN_FILE = "orders.bin";
	inline constexpr const char* USERS_BIN_FILE = "users.bin";
	inline constexpr const char* HISTORY_BIN_FILE = "action_history.bin";

	struct RestaurantBinRecord {
		int id = 0;
		std::string name;
		std::string address;
		std::string cuisine;
		double rating = 0.0;
		bool active = true;
	};

	struct OrderBinRecord {
		int orderId = 0;
		int clientId = 0;
		int restaurantId = 0;
		std::string status;
		std::string deliveryAddress;
		double totalPrice = 0.0;
		std::string comment;
		std::string createdAt;
	};

	struct UserBinRecord {
		int id = 0;
		std::string login;
		std::string name;
		std::string surname;
		std::string phone;
		std::string role;
		bool blocked = false;
		std::string createdAt;
	};

	struct HistoryBinRecord {
		std::string timestamp;
		std::string category;
		std::string description;
	};

	template <typename T>
	inline bool writePod(std::ofstream& out, const T& value) {
		out.write(reinterpret_cast<const char*>(&value), sizeof(T));
		return static_cast<bool>(out);
	}

	template <typename T>
	inline bool readPod(std::ifstream& in, T& value) {
		in.read(reinterpret_cast<char*>(&value), sizeof(T));
		return static_cast<bool>(in);
	}

	inline bool writeString(std::ofstream& out, const std::string& str) {
		uint32_t len = static_cast<uint32_t>(str.size());
		if (!writePod(out, len)) return false;
		if (len > 0) {
			out.write(str.data(), static_cast<std::streamsize>(len));
		}
		return static_cast<bool>(out);
	}

	inline bool readString(std::ifstream& in, std::string& str, uint32_t maxLen = 1000000) {
		uint32_t len = 0;
		if (!readPod(in, len)) return false;
		if (len > maxLen) return false;
		str.resize(len);
		if (len > 0) {
			in.read(&str[0], static_cast<std::streamsize>(len));
			if (!in) return false;
		}
		return true;
	}

	inline bool writeFileHeader(std::ofstream& out, uint32_t count) {
		if (!writePod(out, MAGIC_HEADER)) return false;
		if (!writePod(out, FORMAT_VERSION)) return false;
		return writePod(out, count);
	}

	inline bool readFileHeader(std::ifstream& in, uint32_t& outCount) {
		uint32_t magic = 0;
		uint16_t version = 0;
		if (!readPod(in, magic) || !readPod(in, version) || !readPod(in, outCount)) {
			return false;
		}
		if (magic != MAGIC_HEADER || version != FORMAT_VERSION) {
			return false;
		}
		return outCount <= 500000;
	}

	inline bool saveRestaurantsBin(const std::vector<RestaurantBinRecord>& items, const std::string& filename = RESTAURANTS_BIN_FILE) {
		std::ofstream out(filename, std::ios::binary | std::ios::trunc);
		if (!out.is_open()) return false;
		if (!writeFileHeader(out, static_cast<uint32_t>(items.size()))) return false;
		for (const auto& r : items) {
			if (!writePod(out, r.id)) return false;
			if (!writeString(out, r.name)) return false;
			if (!writeString(out, r.address)) return false;
			if (!writeString(out, r.cuisine)) return false;
			if (!writePod(out, r.rating)) return false;
			uint8_t act = r.active ? 1 : 0;
			if (!writePod(out, act)) return false;
		}
		return static_cast<bool>(out);
	}

	inline bool loadRestaurantsBin(std::vector<RestaurantBinRecord>& items, const std::string& filename = RESTAURANTS_BIN_FILE) {
		items.clear();
		std::ifstream in(filename, std::ios::binary);
		if (!in.is_open()) return false;
		uint32_t count = 0;
		if (!readFileHeader(in, count)) return false;
		items.reserve(count);
		for (uint32_t i = 0; i < count; ++i) {
			RestaurantBinRecord r;
			uint8_t act = 1;
			if (!readPod(in, r.id)) return false;
			if (!readString(in, r.name)) return false;
			if (!readString(in, r.address)) return false;
			if (!readString(in, r.cuisine)) return false;
			if (!readPod(in, r.rating)) return false;
			if (!readPod(in, act)) return false;
			r.active = (act != 0);
			items.push_back(std::move(r));
		}
		return true;
	}

	inline bool saveOrdersBin(const std::vector<OrderBinRecord>& items, const std::string& filename = ORDERS_BIN_FILE) {
		std::ofstream out(filename, std::ios::binary | std::ios::trunc);
		if (!out.is_open()) return false;
		if (!writeFileHeader(out, static_cast<uint32_t>(items.size()))) return false;
		for (const auto& o : items) {
			if (!writePod(out, o.orderId)) return false;
			if (!writePod(out, o.clientId)) return false;
			if (!writePod(out, o.restaurantId)) return false;
			if (!writeString(out, o.status)) return false;
			if (!writeString(out, o.deliveryAddress)) return false;
			if (!writePod(out, o.totalPrice)) return false;
			if (!writeString(out, o.comment)) return false;
			if (!writeString(out, o.createdAt)) return false;
		}
		return static_cast<bool>(out);
	}

	inline bool saveUsersBin(const std::vector<UserBinRecord>& items, const std::string& filename = USERS_BIN_FILE) {
		std::ofstream out(filename, std::ios::binary | std::ios::trunc);
		if (!out.is_open()) return false;
		if (!writeFileHeader(out, static_cast<uint32_t>(items.size()))) return false;
		for (const auto& u : items) {
			if (!writePod(out, u.id)) return false;
			if (!writeString(out, u.login)) return false;
			if (!writeString(out, u.name)) return false;
			if (!writeString(out, u.surname)) return false;
			if (!writeString(out, u.phone)) return false;
			if (!writeString(out, u.role)) return false;
			uint8_t blk = u.blocked ? 1 : 0;
			if (!writePod(out, blk)) return false;
			if (!writeString(out, u.createdAt)) return false;
		}
		return static_cast<bool>(out);
	}

	inline bool appendHistoryBin(const HistoryBinRecord& rec, const std::string& filename = HISTORY_BIN_FILE) {
		std::vector<HistoryBinRecord> existing;
		std::ifstream in(filename, std::ios::binary);
		if (in.is_open()) {
			uint32_t count = 0;
			if (readFileHeader(in, count)) {
				existing.reserve(count + 1);
				for (uint32_t i = 0; i < count; ++i) {
					HistoryBinRecord item;
					if (!readString(in, item.timestamp) ||
						!readString(in, item.category) ||
						!readString(in, item.description)) {
						existing.clear();
						break;
					}
					existing.push_back(std::move(item));
				}
			}
			in.close();
		}
		existing.push_back(rec);

		std::ofstream out(filename, std::ios::binary | std::ios::trunc);
		if (!out.is_open()) return false;
		if (!writeFileHeader(out, static_cast<uint32_t>(existing.size()))) return false;
		for (const auto& item : existing) {
			if (!writeString(out, item.timestamp) ||
				!writeString(out, item.category) ||
				!writeString(out, item.description)) {
				return false;
			}
		}
		return static_cast<bool>(out);
	}

	inline void clearHistoryBin(const std::string& filename = HISTORY_BIN_FILE) {
		std::ofstream out(filename, std::ios::binary | std::ios::trunc);
		if (out.is_open()) {
			writeFileHeader(out, 0);
		}
	}

} // namespace BinaryStorage