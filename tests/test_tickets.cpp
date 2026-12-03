// Edge cases of the ticket parsers: lengths, markers and offsets. The ASan build checks the bounds.
#include "fake_engine.h"
#include "test.h"
#include "tickets.h"

namespace {

std::string kindOf(const tickets::bytes& ticket)
{
	fake::ConnectArgs a;
	a.ticket = ticket;
	fake::ConnectResult r = fake::connect(a);
	if (!r.accepted)
		return "rejected: " + r.reject;
	fake::disconnect(0);
	return Reunion_GetAuthorizerName(r.authKind);
}

} // namespace

TEST(oldrevemu_reads_only_its_10_bytes)
{
	fake::reset(fake::liveConfig());
	tickets::bytes t = tickets::oldRevEmu(0x12345678);
	CHECK_EQ(kindOf(t), std::string("OldRevemu"));

	tickets::bytes badTail = t;
	badTail[9] = 1;
	CHECK_EQ(kindOf(badTail), std::string("rejected: Sorry, no-steam p48 clients are not allowed on this server"));

	tickets::bytes badMarker = t;
	badMarker[1] = 0xFE;
	CHECK_EQ(kindOf(badMarker), std::string("rejected: Sorry, no-steam p48 clients are not allowed on this server"));

	tickets::bytes longer = t;
	longer.push_back(0);
	CHECK_EQ(kindOf(longer), std::string("rejected: Sorry, no-steam p48 clients are not allowed on this server"));
}

TEST(steam_ticket_offset_cannot_wrap)
{
	fake::reset(fake::liveConfig());
	fake::ConnectArgs a;
	a.steamValid = true;
	a.steamId = CSteamID(22202, k_EUniversePublic, k_EAccountTypeIndividual).ConvertToUint64();

	a.ticket = tickets::steam();
	CHECK_EQ(Reunion_GetAuthorizerName(fake::connect(a).authKind), std::string("Steam"));
	fake::disconnect(0);

	// offset 0xFFFFFFF0: "offset + 16" was 0, and the check read 12 bytes before the ticket
	a.ticket[0] = 0xF0;
	a.ticket[1] = a.ticket[2] = a.ticket[3] = 0xFF;
	CHECK(!fake::connect(a).accepted);

	// the largest offset that fits: the 8 bytes at 4 + offset end 4 bytes before the end
	a.ticket = tickets::bytes(20, 0);
	a.ticket[0] = 4;
	CHECK_EQ(Reunion_GetAuthorizerName(fake::connect(a).authKind), std::string("Steam"));
	fake::disconnect(0);
	a.ticket[0] = 5;
	CHECK(!fake::connect(a).accepted);
}
