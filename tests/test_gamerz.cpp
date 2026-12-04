// The GAMERZ.ba rule: a RevEmu2013 client with a GamerzKeyPrefix HDD serial key, from loopback or from
// GamerzTrusted_IP, gets STEAM_<GamerzIdPrefix>:Y:Z. Y:Z come from the key, never from the address.
#include "fake_engine.h"
#include "test.h"
#include "tickets.h"

namespace {

const char* const KEY = "GZ7f3a9c2e41b8d6";

std::string idFrom(const tickets::bytes& ticket, const char* ip)
{
	fake::ConnectArgs a;
	a.ticket = ticket;
	a.ip = ip;
	fake::ConnectResult r = fake::connect(a);
	if (r.accepted)
		fake::disconnect(0);
	return r.accepted ? r.id : "rejected: " + r.reject;
}

// "STEAM_9:1:23" -> "1:23"
std::string yz(const std::string& id)
{
	return id.substr(id.find(':') + 1);
}

} // namespace

TEST(gamerz_prefix_from_loopback_only)
{
	fake::reset(fake::liveConfig());
	std::string local = idFrom(tickets::revEmu2013(KEY), "127.0.0.1");
	std::string relay = idFrom(tickets::revEmu2013(KEY), "127.2.0.9");
	std::string top = idFrom(tickets::revEmu2013(KEY), "127.255.255.254");
	std::string remote = idFrom(tickets::revEmu2013(KEY), "10.1.2.3");
	std::string lan = idFrom(tickets::revEmu2013(KEY), "192.168.1.20");
	std::string near = idFrom(tickets::revEmu2013(KEY), "126.255.255.255");
	std::string after = idFrom(tickets::revEmu2013(KEY), "128.0.0.1");

	CHECK_EQ(local.substr(0, 8), std::string("STEAM_9:"));
	CHECK_EQ(relay, local);
	CHECK_EQ(top, local);
	CHECK_EQ(remote.substr(0, 8), std::string("STEAM_2:"));
	CHECK_EQ(lan, remote);
	CHECK_EQ(near, remote);
	CHECK_EQ(after, remote);
	CHECK_EQ(yz(local), yz(remote));
}

TEST(gamerz_prefix_from_the_trusted_address)
{
	fake::reset(fake::liveConfig("GamerzTrusted_IP = 203.0.113.5\n"));
	CHECK_EQ(idFrom(tickets::revEmu2013(KEY), "203.0.113.5").substr(0, 8), std::string("STEAM_9:"));
	CHECK_EQ(idFrom(tickets::revEmu2013(KEY), "203.0.113.6").substr(0, 8), std::string("STEAM_2:"));
	CHECK_EQ(idFrom(tickets::revEmu2013(KEY), "5.113.0.203").substr(0, 8), std::string("STEAM_2:"));
	CHECK_EQ(idFrom(tickets::revEmu2013(KEY), "127.0.0.1").substr(0, 8), std::string("STEAM_9:"));
}

TEST(gamerz_prefix_needs_the_key_prefix_and_revemu2013)
{
	fake::reset(fake::liveConfig());
	CHECK_EQ(idFrom(tickets::revEmu2013("WD-WCC4N1234567"), "127.0.0.1").substr(0, 8), std::string("STEAM_2:"));
	CHECK_EQ(idFrom(tickets::revEmu2013("gz7f3a9c2e41b8d6"), "127.0.0.1").substr(0, 8), std::string("STEAM_2:"));
	CHECK_EQ(idFrom(tickets::revEmu2013("xGZ7f3a9c2e41b8"), "127.0.0.1").substr(0, 8), std::string("STEAM_2:"));
	// the key must be longer than the prefix
	CHECK_EQ(idFrom(tickets::revEmu2013("GZ"), "127.0.0.1").substr(0, 8), std::string("STEAM_2:"));
	CHECK_EQ(idFrom(tickets::revEmu2013("GZ1"), "127.0.0.1").substr(0, 8), std::string("STEAM_9:"));
	// other emulators keep the prefix of their key kind
	CHECK_EQ(idFrom(tickets::steamClient2009(KEY), "127.0.0.1").substr(0, 8), std::string("STEAM_2:"));
	CHECK_EQ(idFrom(tickets::revEmu(KEY), "127.0.0.1").substr(0, 8), std::string("STEAM_2:"));
	// separators are removed before the compare: "G-Z..." is "GZ..."
	CHECK_EQ(idFrom(tickets::revEmu2013("G-Z7f3a9c2e41b8d6"), "127.0.0.1"), idFrom(tickets::revEmu2013(KEY), "127.0.0.1"));
}

TEST(gamerz_rule_is_off_without_a_key_prefix)
{
	fake::reset(fake::liveConfig("GamerzKeyPrefix =\n"));
	CHECK_EQ(idFrom(tickets::revEmu2013(KEY), "127.0.0.1").substr(0, 8), std::string("STEAM_2:"));
}

TEST(gamerz_id_prefix_is_configurable)
{
	fake::reset(fake::liveConfig("GamerzIdPrefix = 42\n"));
	CHECK_EQ(idFrom(tickets::revEmu2013(KEY), "127.0.0.1").substr(0, 9), std::string("STEAM_42:"));
}

TEST(gamerz_and_remote_ids_share_the_numeric_id)
{
	// bans by numeric id (banid, SV_CompareUserID) hit a player on both doors
	fake::reset(fake::liveConfig());
	fake::ConnectArgs a;
	a.ticket = tickets::revEmu2013(KEY);
	a.ip = "127.0.0.1";
	fake::ConnectResult door = fake::connect(a);
	fake::disconnect(0);
	a.ip = "10.1.2.3";
	fake::ConnectResult remote = fake::connect(a);
	CHECK(door.accepted && remote.accepted);
	CHECK_EQ(door.userid.m_SteamID, remote.userid.m_SteamID);
	CHECK(door.id != remote.id);
}

TEST(gamerz_empty_trusted_ip_trusts_no_address)
{
	// "GamerzTrusted_IP =" was INADDR_NONE, so 255.255.255.255 matched it
	fake::reset(fake::liveConfig());
	CHECK_EQ(idFrom(tickets::revEmu2013(KEY), "255.255.255.255").substr(0, 8), std::string("STEAM_2:"));
	CHECK_EQ(idFrom(tickets::revEmu2013(KEY), "0.0.0.0").substr(0, 8), std::string("STEAM_2:"));
}
