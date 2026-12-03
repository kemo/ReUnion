// The ids of every client kind under every AuthVersion. The expected lines come from the code of tag
// 0.2.0.34-gamerz.1: a change of one line means that players lose their stats, bans and ranks.
#include "fake_engine.h"
#include "test.h"
#include "tickets.h"

namespace {

struct Variant {
	const char* name;
	const char* extraConfig;
};

const Variant VARIANTS[] = {
	{ "av4", "" },
	{ "av3", "AuthVersion = 3\n" },
	{ "av2", "AuthVersion = 2\n" },
	{ "av2-prefix2", "AuthVersion = 2\nEnableGenPrefix2 = 1\n" },
	{ "av2-nosalt", "AuthVersion = 2\nSteamIdHashSalt =\n" },
	{ "av1", "AuthVersion = 1\n" },
	{ "av1-nosalt", "AuthVersion = 1\nSteamIdHashSalt =\n" },
};

struct Kind {
	const char* name;
	fake::ConnectArgs args;
};

fake::ConnectArgs ticketArgs(const tickets::bytes& ticket, const char* ip = "10.1.2.3")
{
	fake::ConnectArgs a;
	a.ticket = ticket;
	a.ip = ip;
	return a;
}

std::vector<Kind> kinds()
{
	std::vector<Kind> k;

	fake::ConnectArgs steam = ticketArgs(tickets::steam());
	steam.steamValid = true;
	steam.steamId = CSteamID(22202, k_EUniversePublic, k_EAccountTypeIndividual).ConvertToUint64();
	k.push_back({ "steam", steam });

	fake::ConnectArgs steamPending = steam;
	steamPending.steamId = CSteamID(1, k_EUniversePublic, k_EAccountTypeIndividual).ConvertToUint64();
	k.push_back({ "steam-pending", steamPending });

	k.push_back({ "rev2013-hddsn", ticketArgs(tickets::revEmu2013("WD-WCC4N1234567")) });
	k.push_back({ "rev2013-hddsn-spaces", ticketArgs(tickets::revEmu2013("  S3Z9NB0K / 123-45 ")) });
	k.push_back({ "rev2013-ssd-digits", ticketArgs(tickets::revEmu2013("98765432109876")) });
	k.push_back({ "rev2013-volumeid", ticketArgs(tickets::revEmu2013("1234567890")) });
	k.push_back({ "rev2013-bad-hddsn", ticketArgs(tickets::revEmu2013("0000_0000_0000_0000_0000_0100_0")) });
	k.push_back({ "rev2013-empty", ticketArgs(tickets::revEmu2013("")) });
	k.push_back({ "rev2013-32chars", ticketArgs(tickets::revEmu2013("ABCDEFGHIJKLMNOPQRSTUVWXYZ012345")) });
	k.push_back({ "rev2013-gz-loopback", ticketArgs(tickets::revEmu2013("GZ7f3a9c2e41b8d6"), "127.0.0.1") });
	k.push_back({ "rev2013-gz-relay", ticketArgs(tickets::revEmu2013("GZ7f3a9c2e41b8d6"), "127.2.0.9") });
	k.push_back({ "rev2013-gz-remote", ticketArgs(tickets::revEmu2013("GZ7f3a9c2e41b8d6"), "10.1.2.3") });
	k.push_back({ "sc2009-hddsn", ticketArgs(tickets::steamClient2009("S2R6NX0H123456")) });
	k.push_back({ "sc2009-volumeid", ticketArgs(tickets::steamClient2009("305419896")) });
	k.push_back({ "revemu-hddsn", ticketArgs(tickets::revEmu("  5VMJQXYZ-12/34\\x")) });
	k.push_back({ "revemu-volumeid", ticketArgs(tickets::revEmu("305419896")) });
	k.push_back({ "revemu-long", ticketArgs(tickets::revEmu(std::string(127, 'K'))) });
	k.push_back({ "oldrevemu", ticketArgs(tickets::oldRevEmu(0x12345678)) });
	k.push_back({ "oldrevemu-highbit", ticketArgs(tickets::oldRevEmu(0x92345678)) });
	k.push_back({ "oldrevemu-zero", ticketArgs(tickets::oldRevEmu(0)) });
	k.push_back({ "steamemu", ticketArgs(tickets::steamEmu(0xCAFEBABE)) });
	k.push_back({ "steamemu-777", ticketArgs(tickets::steamEmu(777)) });
	k.push_back({ "steamemu-8", ticketArgs(tickets::steamEmu(8)) });
	k.push_back({ "avsmp", ticketArgs(tickets::avsmp(123456789)) });
	k.push_back({ "avsmp-1234", ticketArgs(tickets::avsmp(1234)) });
	k.push_back({ "setti", ticketArgs(tickets::setti(), "198.51.100.23") });

	fake::ConnectArgs nosteam = ticketArgs(tickets::bytes(40, 0x33));
	k.push_back({ "nosteam48", nosteam });
	nosteam.protocol = 47;
	k.push_back({ "nosteam47", nosteam });

	fake::ConnectArgs hltv = ticketArgs(tickets::bytes(40, 0x33), "127.0.0.1");
	hltv.userinfo = "\\name\\HLTV Proxy\\*hltv\\1";
	k.push_back({ "hltv-except-ip", hltv });
	hltv.ip = "10.1.2.3";
	k.push_back({ "hltv-remote", hltv });

	fake::ConnectArgs sxei = ticketArgs(tickets::bytes(40, 0x33));
	sxei.userinfo = "\\name\\Player\\*HID\\1A2B3C4D";
	k.push_back({ "sxei-disabled", sxei });

	fake::ConnectArgs proto = nosteam;
	proto.protocol = 46;
	k.push_back({ "protocol-46", proto });
	proto.protocol = 49;
	k.push_back({ "protocol-49", proto });
	proto.protocol = 48;
	proto.protinfo = "\\prot\\5\\unique\\-1\\raw\\steam\\cdkey\\0";
	k.push_back({ "prot-5", proto });

	return k;
}

std::string hex64(uint64 v)
{
	char buf[32];
	snprintf(buf, sizeof buf, "%016llx", (unsigned long long)v);
	return buf;
}

std::string describe(const char* variant, const char* kind, const fake::ConnectArgs& args)
{
	fake::ConnectResult r = fake::connect(args);
	std::string s = std::string(variant) + " " + kind + ": ";

	if (!r.accepted) {
		s += "rejected '" + r.reject + "'";
		return s;
	}

	char buf[512];
	snprintf(buf, sizeof buf, "%s %s/%d/%s ip=%08x",
		r.id.c_str(), hex64(r.userid.m_SteamID).c_str(), r.userid.idtype, Reunion_GetAuthorizerName(r.authKind), r.userid.clientip);
	s += buf;

	IReunionApi* api = fake::api;
	USERID_t* storage = api->GetStorageId(args.slot);
	USERID_t* serialized = api->GetSerializedId(args.slot);
	snprintf(buf, sizeof buf, " storage=%s/%d serialized=%s/%d display=%s dp=%d",
		hex64(storage->m_SteamID).c_str(), storage->idtype, hex64(serialized->m_SteamID).c_str(), serialized->idtype,
		hex64(api->GetDisplaySteamId(args.slot)).c_str(), api->GetClientAuthtype(args.slot));
	s += buf;

	uint8 raw[256];
	size_t rawLen = api->GetClientAuthdata(args.slot, raw, sizeof raw);
	s += " raw=" + fake::hex(raw, rawLen);
	const char* rawString = api->GetClientAuthdataString(args.slot, (char *)buf, sizeof buf);
	s += " rawstr=" + fake::hex(rawString, strlen(rawString));

	unsigned char longId[IReunionApi::LONG_AUTHID_LEN];
	api->GetLongAuthId(args.slot, longId);
	s += " long=" + fake::hex(longId, sizeof longId);

	fake::disconnect(args.slot);
	return s;
}

// Expected lines: the output of tag 0.2.0.34-gamerz.1 for the cases above.
const char* const GOLDEN[] = {
#include "golden_ids.inc"
};

} // namespace

TEST(ids_match_golden_table)
{
	std::vector<std::string> actual;
	for (const Variant& v : VARIANTS) {
		fake::reset(fake::liveConfig(v.extraConfig));
		for (const Kind& k : kinds())
			actual.push_back(describe(v.name, k.name, k.args));
	}

	if (test::dumpMode()) {
		for (auto& line : actual)
			printf("\t\"%s\",\n", test::cEscape(line).c_str());
		return;
	}

	size_t n = sizeof GOLDEN / sizeof GOLDEN[0];
	CHECK_EQ(actual.size(), n);
	for (size_t i = 0; i < actual.size() && i < n; i++)
		CHECK_EQ(actual[i], std::string(GOLDEN[i]));
}

TEST(salt_changes_every_hashed_id)
{
	fake::reset(fake::liveConfig());
	fake::ConnectArgs a = ticketArgs(tickets::revEmu2013("WD-WCC4N1234567"));
	std::string first = fake::connect(a).id;
	fake::disconnect(0);

	fake::reset(fake::liveConfig("SteamIdHashSalt = another-test-salt-0123456789\n"));
	std::string second = fake::connect(a).id;

	CHECK(first.compare(0, 8, "STEAM_2:") == 0);
	CHECK(second.compare(0, 8, "STEAM_2:") == 0);
	CHECK(first != second);
}

TEST(steam_id_is_kept_for_steam_clients)
{
	fake::reset(fake::liveConfig());
	fake::ConnectArgs a = ticketArgs(tickets::steam());
	a.steamValid = true;
	a.steamId = CSteamID(22202, k_EUniversePublic, k_EAccountTypeIndividual).ConvertToUint64();
	fake::ConnectResult r = fake::connect(a);
	CHECK(r.accepted);
	CHECK_EQ(r.id, std::string("STEAM_0:0:11101"));
	CHECK_EQ(r.userid.m_SteamID, a.steamId);
}

TEST(second_client_with_the_same_id_is_kicked)
{
	fake::reset(fake::liveConfig());
	fake::ConnectArgs a = ticketArgs(tickets::revEmu2013("WD-WCC4N1234567"));
	CHECK(fake::connect(a).accepted);

	a.slot = 1;
	a.ip = "10.9.9.9";
	fake::ConnectResult r = fake::connect(a);
	CHECK(!r.accepted);
	CHECK(r.reject.find("Your SteamID is already in use") != std::string::npos);
}

TEST(banned_id_is_kicked)
{
	fake::reset(fake::liveConfig());
	fake::ConnectArgs a = ticketArgs(tickets::revEmu2013("WD-WCC4N1234567"));
	fake::ConnectResult first = fake::connect(a);
	CHECK(first.accepted);
	fake::disconnect(0);

	fake::bannedIds.push_back(first.userid);
	fake::ConnectResult r = fake::connect(a);
	CHECK(!r.accepted);
	CHECK(r.reject.find("You have been banned") != std::string::npos);
}
