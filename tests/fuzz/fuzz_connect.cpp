// Fuzzes the connect path: the protocol, the address, the protinfo and userinfo strings and the auth ticket
// go through the connect hooks of the plugin in the order of SV_ConnectClient.
// Input: [config][protocol][ip x4][flags][protinfo len][userinfo len] protinfo userinfo ticket
#include "fake_engine.h"

namespace {

const char* const EXTRA_CONFIGS[] = {
	"EnableSXEIdGeneration = 1\ncid_HLTV = 7\ncid_NoSteam48 = 8\ncid_SteamPending = 9\nLoggingMode = 3\n",
	"AuthVersion = 3\nGamerzTrusted_IP = 203.0.113.5\nIDClientsLimit = 0\n",
	"AuthVersion = 2\nEnableGenPrefix2 = 1\nEnableSXEIdGeneration = 1\ncid_RevEmu = 4\ncid_Setti = 4\n",
	"AuthVersion = 1\nSteamIdHashSalt =\nSC2009_RevCompatMode = 0\ncid_NoSteam47 = 12\n",
};

int g_config = -1;

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size < 9)
		return 0;

	int config = data[0] % 4;
	if (config != g_config) {
		fake::reset(fake::liveConfig(EXTRA_CONFIGS[config]));
		g_config = config;
	}

	fake::ConnectArgs a;
	a.protocol = 46 + data[1] % 4;
	char ip[32];
	snprintf(ip, sizeof ip, "%u.%u.%u.%u", data[2], data[3], data[4], data[5]);
	a.ip = ip;
	a.steamValid = data[6] & 1;
	a.steamId = CSteamID(data[3] | (data[4] << 8), k_EUniversePublic, k_EAccountTypeIndividual).ConvertToUint64();
	a.slot = (data[6] >> 1) % 4;

	size_t protinfoLen = data[7], userinfoLen = data[8];
	const uint8_t* p = data + 9;
	size_t left = size - 9;
	protinfoLen = std::min(protinfoLen, left);
	a.protinfo.assign((const char *)p, protinfoLen);
	p += protinfoLen;
	left -= protinfoLen;
	userinfoLen = std::min(userinfoLen, left);
	a.userinfo.assign((const char *)p, userinfoLen);
	p += userinfoLen;
	left -= userinfoLen;
	a.ticket.assign(p, p + left);

	// the engine keeps no NUL inside these strings
	a.protinfo = a.protinfo.c_str();
	a.userinfo = a.userinfo.c_str();
	if (data[6] & 0x80)
		a.protinfo = "\\prot\\3\\unique\\-1\\raw\\steam\\cdkey\\0" + a.protinfo;

	if (g_Players[a.slot]->getClient()->IsConnected())
		fake::disconnect(a.slot);

	fake::connect(a);
	fake::sent.clear();
	fake::rejects.clear();
	fake::console.clear();
	fake::logged.clear();
	fake::commands.clear();
	return 0;
}
