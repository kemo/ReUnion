// Fuzzes the reunion.cfg parser and the IP parser of [QueryLimiterExceptIP].
#include "fake_engine.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	std::string text((const char *)data, size);
	fake::reset(text);

	std::string line = text.substr(0, text.find('\n'));
	ipv4_t ip;
	g_ReunionConfig->ipv4_parse(line.c_str(), &ip);

	fake::console.clear();
	fake::logged.clear();
	return 0;
}
