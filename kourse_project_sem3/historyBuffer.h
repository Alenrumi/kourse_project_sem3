#pragma once
#include <cstddef>
#include <string>
#include <chrono>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <functional>

inline constexpr const char* HISTORY_LOG_FILE = "action_history.txt";

struct HistoryRecord {
	std::string timestamp;
	std::string category;
	std::string description;
};

inline std::string currentHistoryTimestamp() {
	auto now = std::chrono::system_clock::now();
	auto zoned = std::chrono::current_zone()->to_local(now);
	auto secTime = std::chrono::floor<std::chrono::seconds>(zoned);
	return std::format("{:%Y-%m-%d %H:%M:%S}", secTime);
}

template <typename T>
class HistoryBuffer {
	T* data_;
	size_t size_;
	size_t capacity_;

	void reallocate(size_t newCapacity) {
		if (newCapacity < size_) {
			newCapacity = size_;
		}
		T* newData = (newCapacity > 0) ? new T[newCapacity] : nullptr;
		for (size_t i = 0; i < size_; ++i) {
			newData[i] = std::move(data_[i]);
		}
		delete[] data_;
		data_ = newData;
		capacity_ = newCapacity;
	}

public:
	explicit HistoryBuffer(size_t initialCapacity = 16)
		: data_(initialCapacity > 0 ? new T[initialCapacity] : nullptr),
		size_(0),
		capacity_(initialCapacity) {}

	~HistoryBuffer() {
		delete[] data_;
	}

	HistoryBuffer(const HistoryBuffer& other)
		: data_(other.capacity_ > 0 ? new T[other.capacity_] : nullptr),
		size_(other.size_),
		capacity_(other.capacity_) {
		for (size_t i = 0; i < size_; ++i) {
			data_[i] = other.data_[i];
		}
	}

	HistoryBuffer& operator=(const HistoryBuffer& other) {
		if (this != &other) {
			T* newData = (other.capacity_ > 0) ? new T[other.capacity_] : nullptr;
			for (size_t i = 0; i < other.size_; ++i) {
				newData[i] = other.data_[i];
			}
			delete[] data_;
			data_ = newData;
			size_ = other.size_;
			capacity_ = other.capacity_;
		}
		return *this;
	}

	HistoryBuffer(HistoryBuffer&& other) noexcept
		: data_(other.data_),
		size_(other.size_),
		capacity_(other.capacity_) {
		other.data_ = nullptr;
		other.size_ = 0;
		other.capacity_ = 0;
	}

	HistoryBuffer& operator=(HistoryBuffer&& other) noexcept {
		if (this != &other) {
			delete[] data_;
			data_ = other.data_;
			size_ = other.size_;
			capacity_ = other.capacity_;
			other.data_ = nullptr;
			other.size_ = 0;
			other.capacity_ = 0;
		}
		return *this;
	}

	void push(const T& value) {
		if (size_ >= capacity_) {
			reallocate(capacity_ == 0 ? 16 : capacity_ * 2);
		}
		data_[size_++] = value;
	}

	void push(T&& value) {
		if (size_ >= capacity_) {
			reallocate(capacity_ == 0 ? 16 : capacity_ * 2);
		}
		data_[size_++] = std::move(value);
	}

	size_t size() const noexcept {
		return size_;
	}

	size_t capacity() const noexcept {
		return capacity_;
	}

	bool empty() const noexcept {
		return size_ == 0;
	}

	void clear() noexcept {
		size_ = 0;
	}

	const T& operator[](size_t index) const {
		if (index >= size_) {
			throw std::out_of_range("HistoryBuffer: индекс вне диапазона");
		}
		return data_[index];
	}

	T& operator[](size_t index) {
		if (index >= size_) {
			throw std::out_of_range("HistoryBuffer: индекс вне диапазона");
		}
		return data_[index];
	}
};

inline std::string sanitizeHistoryField(const std::string& s) {
	std::string out;
	out.reserve(s.size());
	for (unsigned char c : s) {
		if (c == '\r' || c == '\n') {
			out += ' ';
		}
		else if (c == '|') {
			out += '/';
		}
		else {
			out += static_cast<char>(c);
		}
	}
	return out;
}

inline void appendHistoryToFile(const HistoryRecord& rec, const std::string& filename = HISTORY_LOG_FILE) {
	std::ofstream out(filename, std::ios::app);
	if (!out.is_open()) {
		return;
	}
	out << sanitizeHistoryField(rec.timestamp) << "|"
		<< sanitizeHistoryField(rec.category) << "|"
		<< sanitizeHistoryField(rec.description) << "\n";
}

inline void clearHistoryFile(const std::string& filename = HISTORY_LOG_FILE) {
	std::ofstream out(filename, std::ios::trunc);
}

inline HistoryBuffer<HistoryRecord> loadHistoryFromFile(bool& outCorrupted, const std::string& filename = HISTORY_LOG_FILE) {
	outCorrupted = false;
	HistoryBuffer<HistoryRecord> buffer(32);

	std::ifstream in(filename);
	if (!in.is_open()) {
		return buffer;
	}

	std::string line;
	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty()) {
			continue;
		}

		size_t p1 = line.find('|');
		size_t p2 = (p1 == std::string::npos) ? std::string::npos : line.find('|', p1 + 1);
		if (p1 == std::string::npos || p2 == std::string::npos || p1 == 0) {
			outCorrupted = true;
			continue;
		}

		HistoryRecord rec;
		rec.timestamp = line.substr(0, p1);
		rec.category = line.substr(p1 + 1, p2 - p1 - 1);
		rec.description = line.substr(p2 + 1);

		if (rec.category.empty() || rec.description.empty()) {
			outCorrupted = true;
			continue;
		}
		buffer.push(std::move(rec));
	}

	if (in.bad()) {
		outCorrupted = true;
	}
	return buffer;
}

inline HistoryBuffer<HistoryRecord>& getActionHistory() {
	static HistoryBuffer<HistoryRecord> history(32);
	return history;
}

// Крючок после каждой записи в БД: здесь вызывается выгрузка в текстовые файлы
inline std::function<void()>& afterWriteHook() {
	static std::function<void()> hook;
	return hook;
}

inline void syncFilesAfterWrite() {
	if (afterWriteHook()) afterWriteHook()();
}

inline void recordAction(const std::string& category, const std::string& description) {
	HistoryRecord rec{ currentHistoryTimestamp(), category, description };
	getActionHistory().push(rec);
	appendHistoryToFile(rec);
	syncFilesAfterWrite();
}