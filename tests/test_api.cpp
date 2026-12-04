// The ReUnion API for other plugins (IReunionApi, reapi natives).
#include "fake_engine.h"
#include "test.h"
#include "tickets.h"

namespace {

void connectSlot(int slot, const tickets::bytes& ticket, bool steam = false)
{
	fake::ConnectArgs a;
	a.ticket = ticket;
	a.slot = slot;
	a.ip = "10.1.2." + std::to_string(slot + 1);
	a.steamValid = steam;
	a.steamId = CSteamID(22202, k_EUniversePublic, k_EAccountTypeIndividual).ConvertToUint64();
	CHECK(fake::connect(a).accepted);
}

} // namespace

TEST(api_auth_key_kind)
{
	fake::reset(fake::liveConfig());
	connectSlot(0, tickets::revEmu2013("WD-WCC4N1234567"));
	connectSlot(1, tickets::revEmu2013("1234567890"));
	connectSlot(2, tickets::steam(), true);
	connectSlot(3, tickets::avsmp(123456789));

	IReunionApi* api = fake::api;
	CHECK_EQ((int)api->GetAuthKeyKind(0), (int)REU_AK_HDDSN);
	CHECK_EQ((int)api->GetAuthKeyKind(1), (int)REU_AK_VOLUMEID);
	CHECK_EQ((int)api->GetAuthKeyKind(2), (int)REU_AK_STEAM);
	CHECK_EQ((int)api->GetAuthKeyKind(3), (int)REU_AK_FILEID);
	CHECK_EQ((int)api->GetAuthKeyKind(4), (int)REU_AK_UNKNOWN);	// free slot
	CHECK_EQ((int)api->GetAuthKeyKind(-1), (int)REU_AK_UNKNOWN);
	CHECK_EQ((int)api->GetAuthKeyKind(MAX_PLAYERS), (int)REU_AK_UNKNOWN);
}

TEST(api_rejects_bad_indexes_and_sizes)
{
	fake::reset(fake::liveConfig());
	connectSlot(0, tickets::revEmu2013("WD-WCC4N1234567"));
	IReunionApi* api = fake::api;

	// GetLongAuthId read past g_Players for an index out of range
	unsigned char longId[IReunionApi::LONG_AUTHID_LEN];
	memset(longId, 0xAA, sizeof longId);
	api->GetLongAuthId(MAX_PLAYERS + 100, longId);
	unsigned char zero[IReunionApi::LONG_AUTHID_LEN] = {};
	CHECK(!memcmp(longId, zero, sizeof longId));

	// a negative maxlen was a huge size for snprintf and memcpy
	char guard[8] = "xxxxxxx";
	CHECK_EQ(std::string(api->GetClientAuthdataString(0, guard, -1)), std::string());
	CHECK_EQ(std::string(guard), std::string("xxxxxxx"));
	CHECK_EQ(api->GetClientAuthdata(0, guard, -1), (size_t)0);
	CHECK_EQ(std::string(guard), std::string("xxxxxxx"));

	char small[5];
	CHECK_EQ(std::string(api->GetClientAuthdataString(0, small, sizeof small)), std::string("WDWC"));
}
