// The reunion.cfg parser: values, limits, sections and the salt rules.
#include "fake_engine.h"
#include "test.h"

namespace {

bool consoleHas(const char* text)
{
	for (auto& line : fake::console) {
		if (line.find(text) != std::string::npos)
			return true;
	}
	return false;
}

} // namespace

TEST(config_live_values)
{
	CHECK(fake::reset(fake::liveConfig()));
	CReunionConfig* c = g_ReunionConfig;
	CHECK_EQ((int)c->getAuthVersion(), (int)av_reunion2024);
	CHECK_EQ(std::string(c->getSteamIdSalt()), std::string("test-salt-0123456789abcdef-not-live"));
	CHECK_EQ(c->getSteamIdSaltLen(), strlen("test-salt-0123456789abcdef-not-live"));
	CHECK(c->isSC2009RevEmuCompat());
	CHECK(c->getEnableGenPrefix2());	// forced on by AuthVersion >= 3
	CHECK(!c->isSXEIAuthEnabled());
	CHECK(c->allowFixBuggedQuery());
	CHECK(c->enableQueryLimiter());
	CHECK_EQ(c->getQueriesBanLevel(), 400);
	CHECK_EQ(c->getFloodBanTime(), 10);
	CHECK(!c->isAllowSplitPackets());
	CHECK_EQ(c->getIDClientsLimit(), 1);
	CHECK(!c->hasLogMode(rl_console));
	CHECK(!c->hasLogMode(rl_logfile));
	CHECK_EQ((int)c->getServerAnswerType(), (int)sat_source);
	CHECK_EQ(c->getHLTVExceptIP(), (uint32)inet_addr("127.0.0.1"));
	CHECK_EQ(std::string(c->getGamerzKeyPrefix()), std::string("GZ"));
	CHECK_EQ(c->getGamerzIdPrefix(), 9);
	CHECK_EQ((int)c->getIdGenOptions(CA_SETTI)->id_kind, (int)CI_STEAM_BY_IP);
	CHECK_EQ((int)c->getIdGenOptions(CA_NO_STEAM_48)->id_kind, (int)CI_DEPRECATED);
	CHECK_EQ((int)c->getIdGenOptions(CA_REVEMU_2013)->id_kind, (int)CI_REAL_STEAM);
	CHECK_EQ(c->getIdGenOptions(CA_STEAM_EMU)->prefix1, (size_t)3);
	CHECK_EQ(c->getIdByIpGenOpts()->prefix2, (size_t)4);
	CHECK(c->getExceptIPs().empty());
}

TEST(config_defaults_without_a_file_line)
{
	CHECK(fake::reset("SteamIdHashSalt = 0123456789abcdef\n"));
	CReunionConfig* c = g_ReunionConfig;
	CHECK_EQ((int)c->getAuthVersion(), (int)av_reunion2015);
	CHECK(c->hasLogMode(rl_console));
	CHECK(c->hasLogMode(rl_logfile));
	CHECK(!c->getEnableGenPrefix2());
	CHECK_EQ(c->getGamerzIdPrefix(), 9);
	CHECK_EQ(std::string(c->getGamerzKeyPrefix()), std::string());
	CHECK_EQ((int)c->getIdGenOptions(CA_REVEMU)->id_kind, (int)CI_REAL_STEAM);
	CHECK_EQ((int)c->getIdGenOptions(CA_STEAM_EMU)->id_kind, (int)CI_STEAM_ID_LAN);
}

TEST(config_bom_comments_and_spaces)
{
	CHECK(fake::reset("\xEF\xBB\xBF# comment\n; comment\n// comment\n\\ comment\n   AuthVersion   =   3  \n"
		"SteamIdHashSalt =   0123456789abcdef   \nLoggingMode=0\n"));
	CHECK_EQ((int)g_ReunionConfig->getAuthVersion(), (int)av_reunion2018);
	CHECK_EQ(std::string(g_ReunionConfig->getSteamIdSalt()), std::string("0123456789abcdef"));
}

TEST(config_invalid_values_keep_the_old_value)
{
	CHECK(fake::reset(fake::liveConfig("AuthVersion = 9\nQueryFloodBanLevel = 9000\nGamerzIdPrefix = 2\ncid_NoSteam48 = 6\ncid_HLTV = 1\n")));
	CHECK_EQ((int)g_ReunionConfig->getAuthVersion(), (int)av_reunion2024);
	CHECK_EQ(g_ReunionConfig->getQueriesBanLevel(), 400);
	CHECK_EQ(g_ReunionConfig->getGamerzIdPrefix(), 9);
	CHECK_EQ((int)g_ReunionConfig->getIdGenOptions(CA_NO_STEAM_48)->id_kind, (int)CI_DEPRECATED);
	CHECK_EQ((int)g_ReunionConfig->getIdGenOptions(CA_HLTV)->id_kind, (int)CI_DEPRECATED);
	CHECK(consoleHas("Invalid AuthVersion value '9'"));
	CHECK(consoleHas("Invalid GamerzIdPrefix value '2'"));
}

TEST(config_salt_rules)
{
	// AuthVersion >= 3 needs 16 chars of salt
	CHECK(!fake::reset(fake::liveConfig("SteamIdHashSalt = short\n")));
	CHECK(consoleHas("SteamIdHashSalt is not set or too short"));

	// "0", "no" and "false" pass the length check, but the hash still uses them as the salt
	CHECK(fake::reset(fake::liveConfig("SteamIdHashSalt = no\n")));
	CHECK_EQ(g_ReunionConfig->getSteamIdSaltLen(), (size_t)2);

	// the salt is cut at 63 chars
	std::string longSalt(100, 's');
	CHECK(fake::reset(fake::liveConfig("SteamIdHashSalt = " + longSalt + "\n")));
	CHECK_EQ(g_ReunionConfig->getSteamIdSaltLen(), (size_t)63);
}

TEST(config_gamerz_key_prefix_is_cut_at_15_chars)
{
	CHECK(fake::reset(fake::liveConfig("GamerzKeyPrefix = ABCDEFGHIJKLMNOPQRS\n")));
	CHECK_EQ(std::string(g_ReunionConfig->getGamerzKeyPrefix()), std::string("ABCDEFGHIJKLMNO"));
}

TEST(config_except_ip_section)
{
	std::string cfg = fake::liveConfig();
	cfg.replace(cfg.find("[QueryLimiterExceptIP]\n"), 23, "[QueryLimiterExceptIP]\n198.51.100.7\n203.0.113.5:27005\n300.1.1.1\n");
	CHECK(fake::reset(cfg));
	// CServerInfo takes the list over; the config keeps none
	CHECK(g_ReunionConfig->getExceptIPs().empty());
	CHECK(consoleHas("Config line parsing error '300.1.1.1' for reason 1"));
}

TEST(config_option_right_after_a_section_is_ignored)
{
	std::string cfg = fake::liveConfig();
	cfg.replace(cfg.find("[QueryLimiterExceptIP]\n\n"), 24, "[QueryLimiterExceptIP]\n");
	CHECK(fake::reset(cfg + "\n"));
	CHECK(!g_ReunionConfig->isAllowSplitPackets());
	CHECK(consoleHas("Config line parsing error 'AllowSplitPackets'"));
	// LoggingMode = 0 was in the section too, so the default (console and log file) stays
	CHECK(g_ReunionConfig->hasLogMode(rl_console));
}

TEST(config_ipv4_parse)
{
	fake::reset(fake::liveConfig());
	ipv4_t ip;
	CHECK_EQ((int)g_ReunionConfig->ipv4_parse("198.51.100.7", &ip), (int)ERROR_NO);
	CHECK_EQ(ip.ip, (uint32_t)inet_addr("198.51.100.7"));
	CHECK_EQ((int)ip.port, 0);
	CHECK_EQ((int)g_ReunionConfig->ipv4_parse("198.51.100.7:27005", &ip), (int)ERROR_NO);
	CHECK_EQ((int)ip.port, 27005);
	CHECK_EQ((int)g_ReunionConfig->ipv4_parse("127.0.0.256", &ip), (int)ERROR_IPV4_DATA_OVERFLOW);
	CHECK_EQ((int)g_ReunionConfig->ipv4_parse("127.0..1", &ip), (int)ERROR_IPV4_NO_SYMBOL);
	CHECK_EQ((int)g_ReunionConfig->ipv4_parse("127.0.0.1.2", &ip), (int)ERROR_IPV4_INPUT_OVERFLOW);
	CHECK_EQ((int)g_ReunionConfig->ipv4_parse("127.*", &ip), (int)ERROR_IPV4_INVALID_SYMBOL);
	CHECK_EQ((int)g_ReunionConfig->ipv4_parse("127.0.0.", &ip), (int)ERROR_IPV4_NOT_ENOUGH_INPUT);
	CHECK_EQ((int)g_ReunionConfig->ipv4_parse("127.0", &ip), (int)ERROR_IPV4_NOT_ENOUGH_INPUT);
}

TEST(config_other_section_before_the_except_ip_section)
{
	// the end line of [Other] has no name; the section search passed it to strcasecmp (found by fuzz_config)
	std::string cfg = "[Other]\nsomething\n\n" + fake::liveConfig();
	cfg.replace(cfg.find("[QueryLimiterExceptIP]\n"), 23, "[QueryLimiterExceptIP]\n198.51.100.7\n");
	CHECK(fake::reset(cfg));
	fake::frame(0.0);
	for (int i = 0; i < 10; i++)
		fake::packet(std::string("\xFF\xFF\xFF\xFFTSource Engine Query\0", 25), fake::adr("198.51.100.7"));
	CHECK_EQ(fake::sent.size(), (size_t)10);
}

TEST(config_ip_options)
{
	CHECK(fake::reset(fake::liveConfig("HLTVExcept_IP = 10.0.0.5\n")));
	CHECK_EQ(g_ReunionConfig->getHLTVExceptIP(), (uint32)inet_addr("10.0.0.5"));
	CHECK_EQ(g_ReunionConfig->getGamerzTrustedIP(), (uint32)0);		// "GamerzTrusted_IP =" in the live config

	// an invalid value keeps the old value and logs a line
	CHECK(fake::reset(fake::liveConfig("GamerzTrusted_IP = 203.0.113.5\nGamerzTrusted_IP = relay.local\n")));
	CHECK_EQ(g_ReunionConfig->getGamerzTrustedIP(), (uint32)inet_addr("203.0.113.5"));
	CHECK(consoleHas("Invalid GamerzTrusted_IP value 'relay.local'"));
}

TEST(config_long_except_ip_line_ends)
{
	// 300 zeros: an 8-bit index wrapped to 0 and the parser looped for ever
	std::string cfg = fake::liveConfig();
	cfg.replace(cfg.find("[QueryLimiterExceptIP]\n"), 23, "[QueryLimiterExceptIP]\n" + std::string(300, '0') + "\n");
	CHECK(fake::reset(cfg));
	ipv4_t ip;
	CHECK_EQ((int)g_ReunionConfig->ipv4_parse(std::string(300, '0').c_str(), &ip), (int)ERROR_IPV4_NOT_ENOUGH_INPUT);
}

TEST(config_loads_without_a_plugin_path)
{
	// Metamod gives NULL for an unknown plugin; strncpy(path, NULL) crashed
	fake::nullPluginPath = true;
	bool loaded = fake::reset(fake::liveConfig());
	fake::nullPluginPath = false;
	CHECK(!loaded);	// no reunion.cfg in ./cstrike or ./ of the test
	CHECK(fake::reset(fake::liveConfig()));
}
