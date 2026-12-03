#include "test.h"

#include <stdlib.h>
#include <string.h>

namespace test {

static int g_failures;
static const char* g_current;

std::vector<Case>& cases()
{
	static std::vector<Case> all;
	return all;
}

void fail(const char* file, int line, const std::string& what)
{
	g_failures++;
	printf("  FAIL %s (%s:%d)\n      %s\n", g_current, file, line, what.c_str());
}

bool dumpMode()
{
	const char* v = getenv("REUNION_TEST_DUMP");
	return v && v[0] == '1';
}

std::string cEscape(const std::string& s)
{
	std::string out;
	for (unsigned char c : s) {
		if (c == '\\' || c == '"')
			out += '\\', out += c;
		else if (c == '\n')
			out += "\\n";
		else if (c < 0x20 || c > 0x7E) {
			char buf[8];
			snprintf(buf, sizeof buf, "\\x%02x\"\"", c);
			out += buf;
		}
		else
			out += c;
	}
	return out;
}

void golden(const GoldenTable& table, const std::string& key, const std::string& actual, const char* file, int line)
{
	if (dumpMode()) {
		printf("\t{ \"%s\", \"%s\" },\n", cEscape(key).c_str(), cEscape(actual).c_str());
		return;
	}

	auto it = table.find(key);
	if (it == table.end())
		fail(file, line, "no golden line for '" + key + "'");
	else if (it->second != actual)
		fail(file, line, "golden '" + key + "'\n      actual:   " + actual + "\n      expected: " + it->second);
}

} // namespace test

// Usage: reunion_tests [name filter]
int main(int argc, char** argv)
{
	const char* filter = argc > 1 ? argv[1] : nullptr;
	int run = 0;

	for (auto& c : test::cases()) {
		if (filter && !strstr(c.name, filter))
			continue;
		test::g_current = c.name;
		int before = test::g_failures;
		c.fn();
		run++;
		printf("%s %s\n", test::g_failures == before ? "ok  " : "FAIL", c.name);
	}

	printf("\n%d tests, %d failed checks\n", run, test::g_failures);
	return test::g_failures ? 1 : 0;
}
