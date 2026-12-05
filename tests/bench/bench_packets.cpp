// Packet benchmark: replays a packet mix through the PreprocessPacket hook and the connect hooks on the
// fake engine, and counts the time and the heap allocations per packet. Under callgrind
// (bench-linux.sh) only the measured loops are instrumented, so Ir / packets is the cost of the plugin.
// Usage: bench_packets [scenario...]   scenarios: game queries flood bans connect (default: all)
#include "fake_engine.h"
#include "tickets.h"

#include <time.h>
#include <valgrind/callgrind.h>

// Heap allocations of the whole process: operator new and malloc.
static size_t g_allocs;
extern "C" void* __libc_malloc(size_t);
extern "C" void* malloc(size_t n) { g_allocs++; return __libc_malloc(n); }
void* operator new(size_t n) { return malloc(n); }
void* operator new[](size_t n) { return malloc(n); }
void operator delete(void* p) noexcept { free(p); }
void operator delete[](void* p) noexcept { free(p); }

namespace {

typedef bool (*preprocess_t)(IRehldsHook_PreprocessPacket*, uint8*, unsigned int, const netadr_t&);

struct PassChain : IRehldsHook_PreprocessPacket {
	size_t passed = 0;
	bool callNext(uint8*, unsigned int, const netadr_t&) override { passed++; return true; }
	bool callOriginal(uint8*, unsigned int, const netadr_t&) override { return true; }
};

PassChain g_chain;
preprocess_t g_preprocess;

double now()
{
	timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec * 1e-9;
}

struct Measure {
	const char* name;
	size_t units = 0;
	size_t allocs0;
	size_t sent0;
	size_t passed0;
	double t0;

	explicit Measure(const char* n) : name(n)
	{
		allocs0 = g_allocs;
		sent0 = fake::sentCount;
		passed0 = g_chain.passed;
		t0 = now();
		CALLGRIND_ZERO_STATS;
		CALLGRIND_START_INSTRUMENTATION;
	}

	void done()
	{
		CALLGRIND_STOP_INSTRUMENTATION;
		CALLGRIND_DUMP_STATS_AT(name);
		double t = now() - t0;
		printf("%-8s %8zu units  %9.1f ns/unit  %6.3f allocs/unit  %7zu answers  %7zu to the engine\n",
			name, units, t * 1e9 / units, double(g_allocs - allocs0) / units, fake::sentCount - sent0, g_chain.passed - passed0);
	}
};

inline void packet(uint8* data, unsigned len, const netadr_t& from)
{
	g_preprocess(&g_chain, data, len, from);
}

netadr_t ipFrom(uint32_t n, uint16_t port = 27005)
{
	netadr_t a{};
	a.type = NA_IP;
	a.ip[0] = 11 + (n >> 24) % 100;	// 11 to 110: no loopback, no 10/8
	a.ip[1] = n >> 16;
	a.ip[2] = n >> 8;
	a.ip[3] = n;
	a.port = htons(port);
	return a;
}

// A 20-slot server with 20 RevEmu2013 players, each from its own address.
void server()
{
	fake::reset(fake::liveConfig());
	char key[32];
	for (int i = 0; i < 20; i++) {
		fake::ConnectArgs a;
		snprintf(key, sizeof key, "WD-WCC4N%07d", i);
		a.ticket = tickets::revEmu2013(key);
		a.slot = i;
		char ip[32];
		snprintf(ip, sizeof ip, "198.51.100.%d", i + 1);
		a.ip = ip;
		fake::connect(a);
	}
	fake::recordPackets = false;
	fake::frame(0.0);
	g_preprocess = static_cast<FakeRegistry<IRehldsHookRegistry_PreprocessPacket>*>(g_RehldsHookchains->PreprocessPacket())->hook;
}

uint8 g_game[] = { 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 'g', 'a', 'm', 'e', 0, 0, 0, 0, 0, 0, 0, 0 };
uint8 g_info[] = "\xFF\xFF\xFF\xFFTSource Engine Query";	// 25 bytes with the NUL

// 100 000 game packets of the 20 players, a server frame every 2 packets (1000 fps, 2000 pps).
void game()
{
	server();
	netadr_t players[20];
	for (int i = 0; i < 20; i++)
		players[i] = fake::clients[i].chan.adr;

	Measure m("game");
	for (int i = 0; i < 100000; i++) {
		packet(g_game, sizeof g_game, players[i % 20]);
		if (i & 1)
			fake::frame(0.001);
	}
	m.units = 100000;
	m.done();
}

// 20 000 queries of 40 browsers and monitors: A2S_INFO, and A2S_PLAYER and A2S_RULES with and without
// a challenge, with the game packets of the players between them.
void queries()
{
	server();
	uint8 player[9] = { 0xFF, 0xFF, 0xFF, 0xFF, 'U', 0xFF, 0xFF, 0xFF, 0xFF };
	uint8 playerOk[9] = { 0xFF, 0xFF, 0xFF, 0xFF, 'U' };
	uint8 rules[9] = { 0xFF, 0xFF, 0xFF, 0xFF, 'V', 0xFF, 0xFF, 0xFF, 0xFF };
	uint8 rulesOk[9] = { 0xFF, 0xFF, 0xFF, 0xFF, 'V' };
	memcpy(playerOk + 5, &fake::challenge, 4);
	memcpy(rulesOk + 5, &fake::challenge, 4);

	Measure m("queries");
	for (int i = 0; i < 20000; i++) {
		netadr_t from = ipFrom(1000 + i % 40);
		switch (i % 6) {
		case 0: case 1: case 2: packet(g_info, sizeof g_info, from); break;
		case 3: packet((i / 6) & 1 ? playerOk : player, 9, from); break;
		case 4: packet((i / 6) & 1 ? rulesOk : rules, 9, from); break;
		case 5: packet(g_game, sizeof g_game, fake::clients[i % 20].chan.adr); break;
		}
		if (i % 40 == 39)
			fake::frame(0.3);
	}
	m.units = 20000;
	m.done();
}

// A flood of A2S_INFO from 200 000 spoofed addresses, 4 000 per server check interval, with a game
// packet after every 10 flood packets.
void flood()
{
	server();
	Measure m("flood");
	for (int i = 0; i < 220000; i++) {
		if (i % 11 == 10)
			packet(g_game, sizeof g_game, fake::clients[i % 20].chan.adr);
		else
			packet(g_info, sizeof g_info, ipFrom(i * 2654435761u));
		if (i % 4000 == 3999)
			fake::frame(0.26);
	}
	m.units = 220000;
	m.done();
}

// Game packets while BENCH_BANS (5 000) addresses are banned, as after a flood with spoofed sources.
void bans()
{
	const int count = getenv("BENCH_BANS") ? atoi(getenv("BENCH_BANS")) : 5000;
	const int packets = getenv("BENCH_PACKETS") ? atoi(getenv("BENCH_PACKETS")) : 20000;
	server();
	char ip[32];
	for (int i = 0; i < count; i++) {
		netadr_t a = ipFrom(500000 + i);
		snprintf(ip, sizeof ip, "%u.%u.%u.%u", a.ip[0], a.ip[1], a.ip[2], a.ip[3]);
		fake::command({ "reu_ban", ip, "10" });
	}
	fake::console.clear();
	fake::frame(0.3);

	Measure m("bans");
	for (int i = 0; i < packets; i++) {
		packet(g_game, sizeof g_game, fake::clients[i % 20].chan.adr);
		if (i & 1)
			fake::frame(0.001);
	}
	m.units = packets;
	m.done();
}

// 2 000 connects and disconnects of RevEmu2013, SC2009, RevEmu, SteamEmu and Steam clients.
void connects()
{
	server();
	fake::disconnect(19);
	fake::ConnectArgs kinds[5];
	kinds[0].ticket = tickets::revEmu2013("WD-WCC4N9999999");
	kinds[1].ticket = tickets::steamClient2009("S2R6NX0H123456");
	kinds[2].ticket = tickets::revEmu("5VMJQXYZ1234");
	kinds[3].ticket = tickets::steamEmu(0xCAFEBABE);
	kinds[4].ticket = tickets::steam();
	kinds[4].steamValid = true;
	kinds[4].steamId = CSteamID(22202, k_EUniversePublic, k_EAccountTypeIndividual).ConvertToUint64();
	for (auto& k : kinds) {
		k.slot = 19;
		k.ip = "203.0.113.50";
	}

	Measure m("connect");
	for (int i = 0; i < 2000; i++) {
		fake::connect(kinds[i % 5]);
		fake::disconnect(19);
	}
	m.units = 2000;
	m.done();
}

} // namespace

int main(int argc, char** argv)
{
	struct { const char* name; void (*fn)(); } all[] = {
		{ "game", game }, { "queries", queries }, { "flood", flood }, { "bans", bans }, { "connect", connects },
	};
	for (auto& s : all) {
		bool run = argc < 2;
		for (int i = 1; i < argc; i++)
			run |= !strcmp(argv[i], s.name);
		if (run)
			s.fn();
	}
	return 0;
}
