// The log lines of the plugin: LoggingMode, and text from clients in the log.
#include "fake_engine.h"
#include "test.h"
#include "tickets.h"

namespace {

bool contains(const std::vector<std::string>& lines, const std::string& text)
{
	for (auto& l : lines) {
		if (l.find(text) != std::string::npos)
			return true;
	}
	return false;
}

} // namespace

TEST(log_file_line_keeps_percent_signs_of_a_player_name)
{
	// The engine reads the text of pfnAlertMessage as a printf format: a name like "%s%n" read
	// and wrote memory. The plugin must give the line as an argument.
	fake::reset(fake::liveConfig("LoggingMode = 2\n"));
	fake::ConnectArgs a;
	a.ticket = tickets::revEmu2013("WD-WCC4N1234567");
	a.userinfo = "\\name\\50%% sure %s%n";
	CHECK(fake::connect(a).accepted);
	CHECK(contains(fake::logged, "50%% sure %s%n (10.1.2.3:27005) authorized as RevEmu2013"));
	CHECK(fake::console.empty());
}

TEST(logging_mode_0_writes_no_auth_lines)
{
	fake::reset(fake::liveConfig());
	fake::ConnectArgs a;
	a.ticket = tickets::revEmu2013("WD-WCC4N1234567");
	CHECK(fake::connect(a).accepted);
	CHECK(fake::logged.empty());
	CHECK(fake::console.empty());
}

TEST(log_lines_mask_the_auth_keys)
{
	fake::reset(fake::liveConfig("LoggingMode = 1\n"));
	const struct { tickets::bytes ticket; const char* key; const char* masked; } cases[] = {
		{ tickets::revEmu2013("GZ7f3a9c2e41b8d6"), "7f3a9c2e41b8d6", "'GZ... (16 chars)'" },
		{ tickets::revEmu2013("1234567890"), "34567890", "'12... (10 chars)'" },
		{ tickets::revEmu("WD-WCC4N1234567"), "WCC4N1234567", "'WD... (14 chars)'" },
		{ tickets::oldRevEmu(305419896), "5419896", "VolumeID: 30... (9 chars)" },
		{ tickets::steamEmu(0xCAFEBABE), "", "VolumeID: " },
	};
	for (auto& c : cases) {
		fake::console.clear();
		fake::ConnectArgs a;
		a.ticket = c.ticket;
		CHECK(fake::connect(a).accepted);
		fake::disconnect(0);
		bool masked = false, leaked = false;
		for (auto& l : fake::console) {
			masked |= l.find(c.masked) != std::string::npos;
			leaked |= c.key[0] && l.find(c.key) != std::string::npos;
		}
		CHECK(masked);
		CHECK(!leaked);
	}
}
