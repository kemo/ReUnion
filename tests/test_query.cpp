// Server queries, the query limiter and the ban list. The golden answers come from the code of tag
// 0.2.0.34-gamerz.1: the query tools and the game clients parse these bytes.
#include "fake_engine.h"
#include "test.h"

namespace {

const test::GoldenTable GOLDEN = {
#include "golden_query.inc"
};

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
	addPlayer(3, "[GZ] Kemo", -1);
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

TEST(a2s_info_answer)
{
	server();
	bool passed;
	CHECK(!fake::packet(REQ_INFO, CLIENT, &passed));
	CHECK(!passed);
	CHECK_GOLDEN(GOLDEN, "a2s_info", takeSent());
}

TEST(a2s_info_with_tags_and_password)
{
	server();
	fake::setCvar("sv_tags", "dm,gamerz");
	fake::setCvar("sv_password", "secret");
	fake::setCvar("sv_visiblemaxplayers", "16");
	fake::frame(1.0);
	fake::packet(REQ_INFO, CLIENT);
	CHECK_GOLDEN(GOLDEN, "a2s_info_tags", takeSent());
	fake::setCvar("sv_tags", "");
	fake::setCvar("sv_password", "");
	fake::setCvar("sv_visiblemaxplayers", "-1");
}

TEST(a2s_info_short_request_is_dropped)
{
	server();
	bool passed;
	fake::packet(pkt("\xFF\xFF\xFF\xFFTSource Engine", 18), CLIENT, &passed);
	CHECK(!passed);
	CHECK_EQ(takeSent(), std::string());
}

TEST(a2s_player_needs_a_challenge)
{
	server();
	fake::packet(REQ_PLAYER_NO_CHALLENGE, CLIENT);
	CHECK_GOLDEN(GOLDEN, "a2s_player_challenge", takeSent());
	fake::packet(withChallenge('U'), CLIENT);
	CHECK_GOLDEN(GOLDEN, "a2s_player", takeSent());
}

TEST(a2s_rules_needs_a_challenge)
{
	server();
	fake::packet(REQ_RULES_NO_CHALLENGE, CLIENT);
	CHECK_GOLDEN(GOLDEN, "a2s_rules_challenge", takeSent());
	fake::packet(withChallenge('V'), CLIENT);
	CHECK_GOLDEN(GOLDEN, "a2s_rules", takeSent());
}

TEST(goldsource_answers)
{
	server("ServerInfoAnswerType = 1\n");
	bool passed;
	fake::packet(pkt("\xFF\xFF\xFF\xFF" "details\0", 12), CLIENT, &passed);
	CHECK(!passed);
	CHECK_GOLDEN(GOLDEN, "goldsrc_details", takeSent());
	fake::packet(pkt("\xFF\xFF\xFF\xFF" "players\0", 12), CLIENT, &passed);
	CHECK(passed);
	CHECK_GOLDEN(GOLDEN, "goldsrc_players", takeSent());
	fake::frame(0.3);
	fake::packet(REQ_INFO, CLIENT);
	CHECK_GOLDEN(GOLDEN, "goldsrc_a2s_info", takeSent());
}

TEST(hybrid_answers_and_bugged_query_fix)
{
	server("ServerInfoAnswerType = 2\n");
	fake::packet(REQ_INFO, CLIENT);
	CHECK_GOLDEN(GOLDEN, "hybrid_first", takeSent());
	fake::frame(0.01);
	fake::packet(REQ_INFO, CLIENT);
	CHECK_GOLDEN(GOLDEN, "hybrid_bugged", takeSent());
}

TEST(split_rules_answer)
{
	server("AllowSplitPackets = 1\n");
	char name[32], value[64];
	for (int i = 0; i < 40; i++) {
		snprintf(name, sizeof name, "gz_rule_%02d", i);
		snprintf(value, sizeof value, "a fairly long value of rule number %02d", i);
		fake::setCvar(name, value);
	}
	fake::frame(3.0);
	fake::packet(withChallenge('V'), CLIENT);
	// the 4 bytes after the split header are a random packet id
	std::string s = takeSent();
	for (size_t at = s.find(" feffffff"); at != std::string::npos; at = s.find(" feffffff", at + 1))
		s.replace(at + 9, 8, "........");
	CHECK_GOLDEN(GOLDEN, "split_rules", s);
	for (int i = 0; i < 40; i++) {
		snprintf(name, sizeof name, "gz_rule_%02d", i);
		fake::setCvar(name, "");
	}
}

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

TEST(short_command_packets_are_read_within_their_length)
{
	server("ServerInfoAnswerType = 1\n");
	bool passed;
	// 5 to 7 bytes: the old compare read past the end of these packets
	for (const char* c : { "c", "co", "con", "d", "de", "p", "g", "ge" }) {
		fake::packet(pkt("\xFF\xFF\xFF\xFF", 4) + c, CLIENT, &passed);
		CHECK(passed);
	}
	// only the full command word matches: "con" was "connect", "det" was "details"
	fake::packet(pkt("\xFF\xFF\xFF\xFF" "conXYZ\n", 11), CLIENT, &passed);
	CHECK(passed);
	fake::packet(pkt("\xFF\xFF\xFF\xFF" "detXYZ\n", 11), CLIENT, &passed);
	CHECK(passed);
	CHECK_EQ(takeSent(), std::string());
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

TEST(flood_with_the_address_of_a_player_does_not_ban_the_player)
{
	server();
	// "Player" in slot 0 plays from 198.51.100.7; a spoofed flood uses that address
	fake::clients[0].chan.adr = CLIENT;
	for (int i = 0; i < 200; i++)
		fake::packet(REQ_INFO, CLIENT);
	fake::frame(0.3);

	bool passed = false;
	CHECK(fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), CLIENT, &passed));
	CHECK(passed);
	CHECK(fake::console.empty());

	// the flood is still limited: 2 answers in the window
	fake::sent.clear();
	for (int i = 0; i < 50; i++)
		fake::packet(REQ_INFO, CLIENT);
	CHECK_EQ(fake::sent.size(), (size_t)2);
}

TEST(flood_from_loopback_does_not_ban_loopback)
{
	server();
	const netadr_t relay = fake::adr("127.0.0.1", 40000);
	for (int i = 0; i < 200; i++)
		fake::packet(REQ_INFO, relay);
	fake::frame(0.3);

	bool passed = false;
	fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), fake::adr("127.0.0.1", 40001), &passed);
	CHECK(passed);
	CHECK(fake::console.empty());
}

TEST(flood_from_the_address_of_a_bot_is_banned)
{
	server();
	// slot 5 is a bot; its address is no player address
	fake::clients[5].chan.adr = fake::adr("203.0.113.66");
	for (int i = 0; i < 200; i++)
		fake::packet(REQ_INFO, fake::adr("203.0.113.66"));
	fake::frame(0.3);
	CHECK(!fake::console.empty());
}

TEST(flood_log_after_a_long_uptime)
{
	// 200 days: a float time has a step of 2 s there, so "3 s since the last line" was wrong
	server();
	fake::time = 200 * 86400.0 + 0.5;
	fake::frame(0.0);
	char ip[32];
	int lines = 0;
	for (int round = 0; round < 40; round++) {
		for (int i = 0; i < 300; i++) {
			snprintf(ip, sizeof ip, "10.7.%d.%d", round, i & 255);
			fake::packet(REQ_INFO, fake::adr(ip));
		}
		fake::console.clear();
		fake::frame(0.26);
		for (auto& l : fake::console)
			lines += l.find("Query flood blocking") != std::string::npos;
	}
	// 40 checks of 0.26 s = 10.4 s: one line each 3 s
	CHECK_EQ(lines, 4);
}

TEST(flood_ban_lines_are_limited)
{
	server();
	char ip[32];
	for (int i = 0; i < 64; i++) {
		snprintf(ip, sizeof ip, "203.0.113.%d", i + 1);
		for (int q = 0; q < 110; q++)
			fake::packet(REQ_INFO, fake::adr(ip));
	}
	fake::frame(0.26);

	int banLines = 0, countLines = 0;
	for (auto& l : fake::console) {
		banLines += l.find("for query flooding (PPS:") != std::string::npos;
		countLines += l == "[REUNION]: 56 more ips banned for query flooding\n";
	}
	CHECK_EQ(banLines, 8);
	CHECK_EQ(countLines, 1);

	// all 64 are banned
	bool passed = true;
	fake::packet(pkt("\x01\x00\x00\x00\x02\x00\x00\x00game", 12), fake::adr("203.0.113.64"), &passed);
	CHECK(!passed);
}
