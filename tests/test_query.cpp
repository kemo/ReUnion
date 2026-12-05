// The query limiter and the ban list, on the fake engine (fake_engine.cpp) with the real hooks.
#include "fake_engine.h"
#include "test.h"

namespace {

std::string pkt(const char* s, size_t n) { return std::string(s, n); }

const std::string REQ_INFO = pkt("\xFF\xFF\xFF\xFFTSource Engine Query\0", 25);
const std::string REQ_PLAYER_NO_CHALLENGE = pkt("\xFF\xFF\xFF\xFFU\xFF\xFF\xFF\xFF", 9);
const std::string REQ_RULES_NO_CHALLENGE = pkt("\xFF\xFF\xFF\xFFV\xFF\xFF\xFF\xFF", 9);

std::string withChallenge(char type)
{
	std::string s = pkt("\xFF\xFF\xFF\xFF", 4);
	s += type;
	s.append((const char *)&fake::challenge, 4);
	return s;
}

void addPlayer(int slot, const char* name, float frags, bool bot = false)
{
	FakeClient& c = fake::clients[slot];
	c.connected = true;
	c.fakeClient = bot;
	strncpy(c.name, name, sizeof c.name - 1);
	fake::edicts[slot + 1].v.frags = frags;
	if (bot)
		fake::edicts[slot + 1].v.flags |= FL_FAKECLIENT;
}

// A server with three players at map start (the frame hook sets the time of the query answers).
void server(const std::string& extraConfig = "")
{
	fake::reset(fake::liveConfig(extraConfig));
	addPlayer(0, "Player", 12);
	addPlayer(3, "Second", -1);
	addPlayer(5, "Bot Ivan", 7, true);
	// the version cvar is a rule; its value changes with every commit
	fake::setCvar("reu_version", "0.2.0.34-test");
	fake::frame(0.0);
}

// All packets sent since the last call: "<ip>:<port> <hex>" lines.
std::string takeSent()
{
	std::string s;
	for (auto& p : fake::sent) {
		char head[32];
		snprintf(head, sizeof head, "%u.%u.%u.%u:%u ", p.to.ip[0], p.to.ip[1], p.to.ip[2], p.to.ip[3], ntohs(p.to.port));
		s += head + fake::hex(p.data) + ";";
	}
	fake::sent.clear();
	return s;
}

const netadr_t CLIENT = fake::adr("198.51.100.7", 27005);

} // namespace

TEST(game_packets_and_connects_go_to_the_engine)
{
	server();
	bool passed;
	fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), CLIENT, &passed);
	CHECK(passed);
	fake::packet(pkt("\xFF\xFF\xFF\xFFgetchallenge steam\n", 23), CLIENT, &passed);
	CHECK(passed);
	std::string connect = pkt("\xFF\xFF\xFF\xFF", 4) + "connect 48 12345 \"\\prot\\3\\unique\\-1\\raw\\steam\" \"\\name\\Player\\model\\gign\"\n";
	fake::packet(connect, CLIENT, &passed);
	CHECK(passed);
	fake::packet(pkt("\xFF\xFF\xFF\xFF" "connect 48\n", 15), CLIENT, &passed);
	CHECK(!passed);
	fake::packet(pkt("\xFF\xFF\xFF\xFFrcon 1 x status\n", 21), CLIENT, &passed);
	CHECK(passed);
	fake::packet(pkt("\xFF\xFF\xFF", 3), CLIENT, &passed);
	CHECK(!passed);
	CHECK_EQ(takeSent(), std::string());
}

TEST(limiter_allows_two_info_queries_per_check)
{
	server();
	int answered = 0;
	for (int i = 0; i < 5; i++) {
		fake::packet(REQ_INFO, CLIENT);
		answered += (int)fake::sent.size();
		fake::sent.clear();
	}
	CHECK_EQ(answered, 2);

	fake::frame(0.3);
	fake::packet(REQ_INFO, CLIENT);
	CHECK_EQ(fake::sent.size(), (size_t)1);
}

TEST(limiter_except_ip_is_not_limited)
{
	fake::reset(fake::liveConfig().replace(fake::liveConfig().find("[QueryLimiterExceptIP]\n"), 23,
		"[QueryLimiterExceptIP]\n198.51.100.7\n"));
	fake::frame(0.0);
	for (int i = 0; i < 50; i++)
		fake::packet(REQ_INFO, CLIENT);
	CHECK_EQ(fake::sent.size(), (size_t)50);
	fake::frame(0.3);
	bool passed;
	fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), CLIENT, &passed);
	CHECK(passed);
}

TEST(flood_from_one_address_is_banned)
{
	server();
	const netadr_t flooder = fake::adr("203.0.113.66", 40000);
	for (int i = 0; i < 200; i++)
		fake::packet(REQ_INFO, flooder);
	fake::frame(0.3);

	CHECK_EQ(fake::console.size() > 0 ? fake::console.back() : std::string(),
		std::string("[REUNION]: ip 203.0.113.66 banned for 10 minutes for query flooding (PPS: 666)\n"));

	bool passed = true;
	CHECK(!fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), fake::adr("203.0.113.66", 40001), &passed));
	CHECK(!passed);

	// the ban ends after QueryFloodBanTime minutes
	fake::frame(600.0);
	fake::frame(1.0);
	fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), flooder, &passed);
	CHECK(passed);
}

TEST(flood_from_many_addresses_turns_on_the_global_limit)
{
	server();
	fake::packet(REQ_INFO, CLIENT);
	fake::sent.clear();

	char ip[32];
	for (int i = 0; i < 1000; i++) {
		snprintf(ip, sizeof ip, "10.%d.%d.%d", (i >> 16) & 255, (i >> 8) & 255, i & 255);
		fake::packet(REQ_INFO, fake::adr(ip));
	}
	size_t answeredBeforeCheck = fake::sent.size();
	fake::sent.clear();
	fake::frame(0.3);

	for (int i = 0; i < 1000; i++) {
		snprintf(ip, sizeof ip, "10.%d.%d.%d", ((i + 5000) >> 16) & 255, ((i + 5000) >> 8) & 255, (i + 5000) & 255);
		fake::packet(REQ_INFO, fake::adr(ip));
	}

	// the first query of CLIENT took one of the 64 places
	CHECK_EQ(answeredBeforeCheck, (size_t)63);
	CHECK_EQ(fake::sent.size(), (size_t)63);
}

TEST(console_ban_commands)
{
	server();
	fake::command({ "reu_ban", "203.0.113.9", "5" });
	bool passed = true;
	fake::packet(REQ_INFO, fake::adr("203.0.113.9"), &passed);
	CHECK(fake::sent.empty());

	fake::console.clear();
	fake::command({ "reu_bans" });
	CHECK_EQ(fake::console.size(), (size_t)2);
	CHECK_EQ(fake::console.size() > 1 ? fake::console[1] : std::string(), std::string("203.0.113.9     \t0       \t5:00\n"));

	fake::command({ "reu_unban", "203.0.113.9" });
	fake::packet(REQ_INFO, fake::adr("203.0.113.9"));
	CHECK_EQ(fake::sent.size(), (size_t)1);
}

TEST(ban_list_keeps_one_entry_per_address)
{
	server();
	fake::command({ "reu_ban", "203.0.113.9", "5" });
	fake::command({ "reu_ban", "203.0.113.9", "1" });
	fake::command({ "reu_ban", "198.51.100.200", "2" });

	// one line per address, sorted, and the later end of the two bans
	fake::console.clear();
	fake::command({ "reu_bans" });
	CHECK_EQ(fake::console.size(), (size_t)3);
	CHECK_EQ(fake::console.size() > 2 ? fake::console[1] + fake::console[2] : std::string(),
		std::string("198.51.100.200  \t0       \t2:00\n203.0.113.9     \t0       \t5:00\n"));

	// one unban lifts the ban (two list entries needed two unbans)
	fake::command({ "reu_unban", "203.0.113.9" });
	fake::packet(REQ_INFO, fake::adr("203.0.113.9"));
	CHECK_EQ(fake::sent.size(), (size_t)1);
}

TEST(many_bans_expire)
{
	server();
	char ip[32];
	for (int i = 0; i < 3000; i++) {
		snprintf(ip, sizeof ip, "100.64.%d.%d", i >> 8, i & 255);
		fake::command({ "reu_ban", ip, i < 1500 ? "1" : "2" });
	}
	bool passed;
	fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), fake::adr("100.64.5.220"), &passed);
	CHECK(!passed);

	fake::frame(61.0);
	fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), fake::adr("100.64.0.1"), &passed);
	CHECK(passed);
	fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), fake::adr("100.64.5.220"), &passed);
	CHECK(!passed);

	fake::frame(61.0);
	fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), fake::adr("100.64.5.220"), &passed);
	CHECK(passed);
}

TEST(a_longer_second_ban_and_an_unban_keep_the_expiry_right)
{
	// The expiry walk runs only after the earliest end time; a later second ban and an unban leave that
	// time early, so the walk runs once more and must keep the bans that have not ended.
	server();
	const std::string game = pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12);
	bool passed;
	fake::command({ "reu_ban", "203.0.113.9", "1" });
	fake::command({ "reu_ban", "203.0.113.9", "3" });
	fake::command({ "reu_ban", "198.51.100.200", "1" });
	fake::command({ "reu_unban", "198.51.100.200" });
	fake::command({ "reu_ban", "192.0.2.1", "2" });

	fake::frame(61.0);
	fake::packet(game, fake::adr("203.0.113.9"), &passed);
	CHECK(!passed);
	fake::packet(game, fake::adr("192.0.2.1"), &passed);
	CHECK(!passed);
	fake::packet(game, fake::adr("198.51.100.200"), &passed);
	CHECK(passed);

	fake::frame(60.0);
	fake::packet(game, fake::adr("192.0.2.1"), &passed);
	CHECK(passed);
	fake::packet(game, fake::adr("203.0.113.9"), &passed);
	CHECK(!passed);

	fake::frame(60.0);
	fake::packet(game, fake::adr("203.0.113.9"), &passed);
	CHECK(passed);
}
