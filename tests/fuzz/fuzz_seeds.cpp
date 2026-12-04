// Writes the seed corpora and the dictionaries of the fuzz targets: a valid input of each client kind,
// each query and the live config. Usage: fuzz_seeds DIR (makes DIR/<target>/ and DIR/<target>.dict)
#include "fake_engine.h"
#include "tickets.h"

#include <sys/stat.h>

namespace {

std::string g_dir;

void writeFile(const std::string& path, const std::string& data)
{
	FILE* f = fopen(path.c_str(), "wb");
	if (!f) {
		perror(path.c_str());
		exit(1);
	}
	fwrite(data.data(), 1, data.size(), f);
	fclose(f);
}

void seed(const char* target, const std::string& name, const std::string& data)
{
	std::string dir = g_dir + "/" + target;
	mkdir(dir.c_str(), 0755);
	writeFile(dir + "/" + name, data);
}

std::string connectInput(int config, const char* ip, const std::string& userinfo, const tickets::bytes& ticket,
	bool steam = false, int protocol = 48)
{
	const std::string protinfo = "\\prot\\3\\unique\\-1\\raw\\steam\\cdkey\\00000000000000000000000000000000";
	unsigned a, b, c, d;
	sscanf(ip, "%u.%u.%u.%u", &a, &b, &c, &d);
	std::string s;
	s += char(config);
	s += char(protocol - 46);
	s += char(a); s += char(b); s += char(c); s += char(d);
	s += char(steam ? 1 : 0);
	s += char(protinfo.size());
	s += char(userinfo.size());
	s += protinfo + userinfo;
	s.append(ticket.begin(), ticket.end());
	return s;
}

std::string record(uint8_t op, uint8_t arg, const std::string& payload)
{
	std::string s;
	s += char(op);
	s += char(arg);
	s += char(payload.size());
	return s + payload;
}

} // namespace

int main(int argc, char** argv)
{
	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_seeds DIR\n");
		return 1;
	}
	g_dir = argv[1];
	mkdir(g_dir.c_str(), 0755);

	const std::string player = "\\name\\Player\\model\\gign";
	struct { const char* name; tickets::bytes ticket; } kinds[] = {
		{ "steam", tickets::steam() },
		{ "rev2013", tickets::revEmu2013("WD-WCC4N1234567") },
		{ "rev2013-gz", tickets::revEmu2013("GZ7f3a9c2e41b8d6") },
		{ "rev2013-volume", tickets::revEmu2013("1234567890") },
		{ "sc2009", tickets::steamClient2009("S2R6NX0H123456") },
		{ "revemu", tickets::revEmu("  5VMJQXYZ-12/34") },
		{ "oldrevemu", tickets::oldRevEmu(0x12345678) },
		{ "steamemu", tickets::steamEmu(0xCAFEBABE) },
		{ "avsmp", tickets::avsmp(123456789) },
		{ "setti", tickets::setti() },
		{ "nosteam", tickets::bytes(40, 0x33) },
	};
	for (int config = 0; config < 4; config++) {
		for (auto& k : kinds) {
			std::string name = std::string(k.name) + "-" + std::to_string(config);
			seed("fuzz_connect", name, connectInput(config, "10.1.2.3", player, k.ticket, !strcmp(k.name, "steam")));
		}
	}
	seed("fuzz_connect", "gz-loopback", connectInput(0, "127.0.0.1", player, tickets::revEmu2013("GZ7f3a9c2e41b8d6")));
	seed("fuzz_connect", "hltv", connectInput(0, "127.0.0.1", "\\name\\HLTV\\*hltv\\1", tickets::bytes(40, 0)));
	seed("fuzz_connect", "sxei", connectInput(0, "10.1.2.3", "\\name\\P\\*HID\\1A2B3C4D", tickets::bytes(40, 0)));
	seed("fuzz_connect", "p47", connectInput(3, "10.1.2.3", player, tickets::bytes(40, 0), false, 47));

	const std::string info("TSource Engine Query\0", 21);
	const std::string player4("U\xFF\xFF\xFF\xFF", 5), rules4("V\xFF\xFF\xFF\xFF", 5);
	for (int config = 0; config < 64; config += 7) {
		std::string s(1, char(config));
		s += record(0x80, 0, info) + record(0x80, 0, player4) + record(0xA0, 0, player4) + record(0xA0, 1, rules4);
		s += record(0x80, 2, std::string("details\0", 8)) + record(0x80, 2, std::string("players\0", 8));
		s += record(0x80, 3, "getchallenge steam\n") + record(0x80, 4, "connect 48 1 \"\\prot\\3\" \"\\name\\x\"\n");
		s += record(0x00, 0, std::string("\x01\x00\x00\x00\x02\x00\x00\x00game", 12));
		s += record(1, 17, "") + record(0x80, 0, info) + record(6, 3, "") + record(2, 2, "") + record(10, 2, "");
		s += record(3, 1, "dm,gamerz") + record(7, 9, "Gamerz.ba | CS1.6 Deathmatch #1") + record(1, 200, "");
		seed("fuzz_query", "mix-" + std::to_string(config), s);

		std::string flood(1, char(config));
		for (int i = 0; i < 40; i++)
			flood += record(0x80, uint8_t(i % 3 == 0 ? 2 : i), info);
		flood += record(1, 20, "") + record(0x80, 2, info);
		seed("fuzz_query", "flood-" + std::to_string(config), flood);
	}

	seed("fuzz_config", "live", fake::liveConfig());
	seed("fuzz_config", "except-ips", "[QueryLimiterExceptIP]\n127.0.0.1\n198.51.100.7:27005\n\nAuthVersion = 4\n");
	seed("fuzz_config", "bom", "\xEF\xBB\xBF" "AuthVersion = 2\nSteamIdHashSalt = abc\n");

	std::string dict;
	for (const char* key : { "LoggingMode", "AuthVersion", "ServerInfoAnswerType", "SC2009_RevCompatMode",
		"EnableSXEIdGeneration", "EnableGenPrefix2", "FixBuggedQuery", "HLTVExcept_IP", "GamerzKeyPrefix",
		"GamerzIdPrefix", "GamerzTrusted_IP", "EnableQueryLimiter", "QueryFloodBanLevel", "QueryFloodBanTime",
		"AllowSplitPackets", "IDClientsLimit", "SteamIdHashSalt", "cid_HLTV", "cid_NoSteam47", "cid_NoSteam48",
		"cid_Setti", "cid_RevEmu", "cid_RevEmu2013", "cid_SC2009", "cid_SteamEmu", "cid_SXEI", "cid_OldRevEmu",
		"cid_Steam", "cid_AVSMP", "cid_SteamPending", "IPGen_Prefix1", "IPGen_Prefix2", "Native_Prefix1",
		"[QueryLimiterExceptIP]", " = ", "127.0.0.1", ":27015" })
		dict += std::string("\"") + key + "\"\n";
	writeFile(g_dir + "/fuzz_config.dict", dict);

	dict.clear();
	for (const char* key : { "\\\\prot\\\\", "\\\\name\\\\", "\\\\*hltv\\\\", "\\\\*HID\\\\", "\\\\raw\\\\", "\\\\cdkey\\\\",
		"\\\\unique\\\\", "\\x53\\x00\\x00\\x00", "\\x4a\\x00\\x00\\x00", "ver\\x00", "\\xff\\xff", "GZ" })
		dict += std::string("\"") + key + "\"\n";
	writeFile(g_dir + "/fuzz_connect.dict", dict);

	dict.clear();
	for (const char* key : { "TSource Engine Query\\x00", "details\\x00", "players\\x00", "getchallenge",
		"challenge", "connect", "\\xff\\xff\\xff\\xff" })
		dict += std::string("\"") + key + "\"\n";
	writeFile(g_dir + "/fuzz_query.dict", dict);

	printf("seeds written to %s\n", g_dir.c_str());
	return 0;
}
