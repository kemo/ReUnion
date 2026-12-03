// A small test runner: TEST registers a case, CHECK and CHECK_EQ record failures and go on.
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <map>
#include <string>
#include <vector>

namespace test {

struct Case {
	const char* name;
	void (*fn)();
};

std::vector<Case>& cases();
void fail(const char* file, int line, const std::string& what);
bool dumpMode();	// REUNION_TEST_DUMP=1: print actual values for new golden tables

struct Register {
	Register(const char* name, void (*fn)()) { cases().push_back({name, fn}); }
};

inline std::string str(const std::string& s) { return "\"" + s + "\""; }
inline std::string str(const char* s) { return s ? str(std::string(s)) : "(null)"; }
inline std::string str(bool v) { return v ? "true" : "false"; }
template<typename T> std::string str(T v) { return std::to_string(v); }

// The text as the body of a C string literal.
std::string cEscape(const std::string& s);

typedef std::map<std::string, std::string> GoldenTable;

// Compares a value with its line in a golden table. In dump mode it prints the line for the table instead.
void golden(const GoldenTable& table, const std::string& key, const std::string& actual, const char* file, int line);

} // namespace test

#define CHECK_GOLDEN(table, key, actual) test::golden(table, key, actual, __FILE__, __LINE__)

#define TEST(name) \
	static void test_##name(); \
	static test::Register reg_##name(#name, &test_##name); \
	static void test_##name()

#define CHECK(cond) \
	do { if (!(cond)) test::fail(__FILE__, __LINE__, "CHECK(" #cond ")"); } while (0)

#define CHECK_EQ(actual, expected) \
	do { \
		auto a_ = (actual); \
		auto e_ = (expected); \
		if (!(a_ == e_)) \
			test::fail(__FILE__, __LINE__, std::string(#actual " == " #expected "\n      actual:   ") + test::str(a_) + "\n      expected: " + test::str(e_)); \
	} while (0)
