// A fake ReHLDS engine for the tests, the fuzzers and the benchmark. The plugin code runs unchanged on it:
// the fake gives the engine tables, records what the plugin sends and lets a test drive the hooks.
#pragma once

#include "precompiled.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

// A hook registry that keeps the last registered hook (see tests/tools/gen_fakes.py).
template<class T>
struct FakeRegistry : T {
	typename T::hookfunc_t hook = nullptr;
	void registerHook(typename T::hookfunc_t h, int) override { hook = h; }
	void unregisterHook(typename T::hookfunc_t) override { hook = nullptr; }
};

#include "fakes_gen.h"

template<typename R, typename... A>
struct FakeChain : IHookChain<R, A...> {
	std::function<R(A...)> next;
	explicit FakeChain(std::function<R(A...)> f) : next(f) {}
	R callNext(A... a) override { return next(a...); }
	R callOriginal(A... a) override { return next(a...); }
};

template<typename... A>
struct FakeVoidChain : IVoidHookChain<A...> {
	std::function<void(A...)> next;
	explicit FakeVoidChain(std::function<void(A...)> f) : next(f) {}
	void callNext(A... a) override { next(a...); }
	void callOriginal(A... a) override { next(a...); }
};

class FakeNetChan : public INetChanBase {
public:
	netadr_t adr{};
	const netadr_t* GetRemoteAdr() override { return &adr; }
};

class FakeClient : public IGameClientBase {
public:
	int id = 0;
	bool connected = false;
	bool fakeClient = false;
	char name[32] = "";
	USERID_t userid{};
	FakeNetChan chan;

	int GetId() override { return id; }
	bool IsConnected() override { return connected; }
	void SetConnected(bool c) override { connected = c; }
	const char* GetName() override { return name; }
	bool IsFakeClient() override { return fakeClient; }
	USERID_t* GetNetworkUserID() override { return &userid; }
	INetChan* GetNetChan() override { return &chan; }
};

namespace fake {

struct Sent {
	netadr_t to;
	std::vector<uint8_t> data;
};

// Engine state. A test reads and changes it directly.
extern double time;								// GetRealTime
extern int challenge;							// SV_GetChallenge answers it, CheckChallenge accepts only it
extern std::vector<Sent> sent;					// NET_SendPacket, while recordPackets
extern bool recordPackets;						// false: NET_SendPacket only counts (benchmark)
extern size_t sentCount;						// NET_SendPacket calls
extern std::vector<std::string> rejects;		// RejectConnection
extern std::vector<std::string> console;		// pfnServerPrint
extern std::vector<std::string> logged;			// pfnAlertMessage(at_logged), formatted like the engine does
extern std::vector<std::string> commands;		// pfnServerCommand
extern std::vector<USERID_t> bannedIds;			// FilterUser
extern std::vector<uint64> steamDisconnects;	// ISteamGameServer::SendUserDisconnect
extern FakeClient clients[MAX_PLAYERS];
extern edict_t edicts[MAX_PLAYERS + 1];
extern IReunionApi* api;
extern bool nullPluginPath;						// pfnGetPluginPath gives NULL

// Once per process: the engine tables and the plugin init (Reunion_Load without the engine lookup).
void boot();

// A fresh server: a new reunion.cfg, new players, a new CServerInfo, all engine records cleared.
// Returns the result of Reunion_Cfg_LoadDefault; on false the old config stays.
bool reset(const std::string& cfgText, int maxPlayers = 20);

// The config text of the live server (salt replaced by a test salt), plus extra lines.
std::string liveConfig(const std::string& extra = "");

netadr_t adr(const char* ip, uint16 port = 27005);
std::string hex(const void* data, size_t len);
std::string hex(const std::vector<uint8_t>& v);

void setCvar(const char* name, const char* value, int flags = FCVAR_SERVER);

struct ConnectArgs {
	int protocol = 48;
	std::string ip = "10.1.2.3";
	uint16 port = 27005;
	std::string protinfo = "\\prot\\3\\unique\\-1\\raw\\steam\\cdkey\\00000000000000000000000000000000";
	std::string userinfo = "\\name\\Player\\model\\gign";
	std::vector<uint8_t> ticket;
	bool steamValid = false;		// what the Steam check of the engine says
	uint64 steamId = 0;				// the SteamID that Steam gives when steamValid
	int slot = 0;
};

struct ConnectResult {
	bool accepted = false;
	std::string reject;				// RejectConnection text or the kick reason
	std::string id;					// SV_GetIDString answer
	USERID_t userid{};
	client_auth_kind authKind = CA_UNKNOWN;
};

// Runs the connect hooks in the order of SV_ConnectClient. The ticket is copied to a heap buffer of its exact size.
ConnectResult connect(const ConnectArgs& args);
void disconnect(int slot);

// One incoming packet through the PreprocessPacket hook. Returns the hook result; *passed is true when
// the plugin handed the packet on to the engine. The data is copied to a heap buffer of its exact size.
bool packet(const void* data, size_t len, const netadr_t& from, bool* passed = nullptr);
bool packet(const std::string& data, const netadr_t& from, bool* passed = nullptr);

// Advances the time and runs the SV_Frame hook.
void frame(double dt);

// Runs a server command of the plugin (reu_ban, reu_unban, reu_bans, dp_clientinfo).
void command(const std::vector<std::string>& argv);

} // namespace fake

// Hooks of the plugin (client_auth.cpp, server_info.cpp). They have no header.
void SV_ConnectClient_hook(IRehldsHook_SV_ConnectClient* chain);
int SV_CheckProtocol_hook(IRehldsHook_SV_CheckProtocol* chain, netadr_t* adr, int nProtocol);
int SV_CheckKeyInfo_hook(IRehldsHook_SV_CheckKeyInfo* chain, netadr_t* adr, char* protinfo, short unsigned int* port, int* pAuthProtocol, char* pszRaw, char* cdkey);
int SV_FinishCertificateCheck_hook(IRehldsHook_SV_FinishCertificateCheck* chain, netadr_t* adr, int nAuthProtocol, char* szRawCertificate, char* userinfo);
qboolean Steam_NotifyClientConnect_hook(IRehldsHook_Steam_NotifyClientConnect* chain, IGameClient* cl, const void* pvSteam2Key, unsigned int ucbSteam2Key);
char* SV_GetIDString_hook(IRehldsHook_SV_GetIDString* chain, USERID_t* id);
void Steam_NotifyClientDisconnect_hook(IRehldsHook_Steam_NotifyClientDisconnect* chain, IGameClient* cl);
void SV_Frame_hook(IRehldsHook_SV_Frame* chain);
bool Reunion_PreprocessPacket(IRehldsHook_PreprocessPacket* chain, uint8* data, unsigned int len, const netadr_t& from);
