#include "fake_engine.h"

#include <stdarg.h>
#include <unistd.h>

// Plugin entry points and globals without a header.
C_DLLEXPORT void WINAPI GiveFnptrsToDll(enginefuncs_t* pengfuncsFromEngine, globalvars_t* pGlobals);
C_DLLEXPORT int Meta_Query(char* ifvers, plugin_info_t** pPlugInfo, mutil_funcs_t* pMetaUtilFuncs);
C_DLLEXPORT int GetEntityAPI2(DLL_FUNCTIONS* pFunctionTable, int* interfaceVersion);
extern bool Reunion_Init_ServerInfo();
extern meta_globals_t* gpMetaGlobals;
extern gamedll_funcs_t* gpGamedllFuncs;

namespace fake {

double time;
int challenge;
std::vector<Sent> sent;
bool recordPackets = true;
size_t sentCount;
std::vector<std::string> rejects;
std::vector<std::string> console;
std::vector<std::string> logged;
std::vector<std::string> commands;
std::vector<USERID_t> bannedIds;
std::vector<uint64> steamDisconnects;
FakeClient clients[MAX_PLAYERS];
edict_t edicts[MAX_PLAYERS + 1];
IReunionApi* api;
bool nullPluginPath;

namespace {

class FakeSteamGameServer : public ISteamGameServerBase {
public:
	uint32 nextAnonId = 1000;
	CSteamID CreateUnauthenticatedUserConnection() override {
		return CSteamID(nextAnonId++, k_EUniversePublic, k_EAccountTypeAnonGameServer);
	}
	void SendUserDisconnect(CSteamID steamIDUser) override {
		steamDisconnects.push_back(steamIDUser.ConvertToUint64());
	}
};

class FakeServerStatic : public IRehldsServerStaticBase {
public:
	int maxClients = 20;
	bool logActive = false;
	int GetMaxClients() override { return maxClients; }
	int GetMaxClientsLimit() override { return MAX_PLAYERS; }
	bool IsLogActive() override { return logActive; }
	IGameClient* GetClient(int id) override { return &clients[id]; }
};

FakeSteamGameServer g_steam;
FakeServerStatic g_svs;
IRehldsHookchainsBase g_hookchains;
RehldsFuncs_t g_funcs;

class FakeServerData : public IRehldsServerDataBase {
public:
	ISteamGameServer* GetSteamGameServer() override { return &g_steam; }
} g_serverData;

class FakeApi : public IRehldsApiBase {
public:
	int GetMajorVersion() override { return REHLDS_API_VERSION_MAJOR; }
	int GetMinorVersion() override { return REHLDS_API_VERSION_MINOR; }
	const RehldsFuncs_t* GetFuncs() override { return &g_funcs; }
	IRehldsHookchains* GetHookchains() override { return &g_hookchains; }
	IRehldsServerStatic* GetServerStatic() override { return &g_svs; }
	IRehldsServerData* GetServerData() override { return &g_serverData; }
} g_api;

enginefuncs_t g_eng;
globalvars_t g_globals;
char g_stringBase[64] = "\0de_dust2";
meta_globals_t g_metaGlobals;
mutil_funcs_t g_mutil;
DLL_FUNCTIONS g_gameDll;
gamedll_funcs_t g_gameDllFuncs = { &g_gameDll, nullptr };
std::string g_pluginPath;
std::map<std::string, cvar_t*> g_cvars;
std::map<std::string, std::string> g_cvarStrings;	// the string of each cvar; no strdup per change
cvar_t* g_cvarList;
std::map<std::string, void (*)()> g_serverCommands;
std::vector<std::string> g_argv;
sizebuf_t g_netMessage;
uint8 g_netMessageData[4096];
int g_msgReadCount;

std::string vformat(const char* fmt, va_list ap)
{
	char buf[4096];
	vsnprintf(buf, sizeof buf, fmt, ap);
	return buf;
}

// Info_ValueForKey of the engine: "\key\value" pairs, keys and values cut at 127 chars, 4 rotating buffers.
char* InfoKeyValue(char* s, const char* key)
{
	const int MAX_KV_LEN = 127;
	static char value[4][MAX_KV_LEN + 1];
	static int valueIndex;
	char pkey[MAX_KV_LEN + 1];

	if (!s)
		return (char *)"";

	while (*s) {
		if (*s == '\\')
			s++;

		int n = 0;
		while (*s != '\\') {
			if (!*s)
				return (char *)"";
			if (n < MAX_KV_LEN)
				pkey[n++] = *s;
			s++;
		}
		pkey[n] = '\0';
		s++;

		char* v = value[valueIndex];
		n = 0;
		while (*s && *s != '\\') {
			if (n < MAX_KV_LEN)
				v[n++] = *s;
			s++;
		}
		v[n] = '\0';

		if (!strcmp(key, pkey)) {
			valueIndex = (valueIndex + 1) % 4;
			return v;
		}
	}

	return (char *)"";
}

void ServerPrint(const char* msg) { console.push_back(msg); }

void AlertMessage(ALERT_TYPE atype, const char* fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	std::string s = vformat(fmt, ap);
	va_end(ap);
	if (atype == at_logged)
		logged.push_back(s);
}

void RegisterCvar(cvar_t* var)
{
	if (g_cvars.count(var->name))
		return;
	g_cvars[var->name] = var;
	var->next = g_cvarList;
	g_cvarList = var;
}

cvar_t* CVarGetPointer(const char* name)
{
	auto it = g_cvars.find(name);
	return it == g_cvars.end() ? nullptr : it->second;
}

const char* CVarGetString(const char* name)
{
	cvar_t* v = CVarGetPointer(name);
	return v ? v->string : "";
}

void setString(cvar_t* var, const char* value)
{
	std::string& s = g_cvarStrings[var->name];
	s = value;
	var->string = (char *)s.c_str();
}

void CvarDirectSet(cvar_t* var, const char* value) { setString(var, value); }
void GetGameDir(char* dir) { strcpy(dir, "cstrike"); }
int GetPlayerUserId(edict_t* e) { return int(e - edicts) + 100; }
void ServerCommand(const char* cmd) { commands.push_back(cmd); }
void ServerExecute() {}
int CmdArgc() { return int(g_argv.size()); }
const char* CmdArgv(int i) { return i < int(g_argv.size()) ? g_argv[i].c_str() : ""; }
void AddServerCommand(const char* name, void (*fn)()) { g_serverCommands[name] = fn; }

void RejectConnection(netadr_t* adr, char* fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	rejects.push_back(vformat(fmt, ap));
	va_end(ap);
}

sizebuf_t* GetNetMessage() { return &g_netMessage; }
int* GetMsgReadCount() { return &g_msgReadCount; }

qboolean FilterUser(USERID_t* id)
{
	for (auto& b : bannedIds) {
		if (b.idtype == id->idtype && b.m_SteamID == id->m_SteamID)
			return TRUE;
	}
	return FALSE;
}

void NetSendPacket(unsigned int length, void* data, const netadr_t& to)
{
	sentCount++;
	if (!recordPackets)
		return;

	Sent s;
	s.to = to;
	s.data.assign((uint8_t *)data, (uint8_t *)data + length);
	sent.push_back(s);
}

bool CheckChallenge(const netadr_t& adr, int c) { return c == challenge; }
int GetChallenge(const netadr_t& adr) { return challenge; }
bool GSBSecure() { return true; }
double GetRealTime() { return time; }
cvar_t* GetCvarVars() { return g_cvarList; }
void RegisterPluginApi(const char* name, void* impl) { if (!strcmp(name, "reunion")) api = (IReunionApi *)impl; }
void MSG_WriteByte(sizebuf_t* sb, int c) {}
void MSG_WriteString(sizebuf_t* sb, const char* s) {}

const char* GetPluginPath(plid_t) { return nullPluginPath ? nullptr : g_pluginPath.c_str(); }
void LogError(plid_t, const char* fmt, ...) {}
void GetHookTables(plid_t, enginefuncs_t** peng, DLL_FUNCTIONS** pdll, NEW_DLL_FUNCTIONS** pnewdll)
{
	if (peng) *peng = &g_eng;
	if (pdll) *pdll = &g_gameDll;
	if (pnewdll) *pnewdll = nullptr;
}
const char* GetGameDescription() { return "Counter-Strike"; }

template<class T>
typename T::hookfunc_t hookOf(T* registry)
{
	return static_cast<FakeRegistry<T>*>(registry)->hook;
}

void writeConfig(const std::string& text)
{
	// the fuzzers reset the server for each input; most inputs keep the config
	static std::string written;
	if (text == written)
		return;
	written = text;

	std::string path = g_pluginPath.substr(0, g_pluginPath.rfind('/') + 1) + REUNION_CFG_FILE;
	FILE* f = fopen(path.c_str(), "w");
	fwrite(text.data(), 1, text.size(), f);
	fclose(f);
}

void addEngineCvar(const char* name, const char* value, int flags)
{
	cvar_t* v = new cvar_t();
	v->name = strdup(name);
	v->flags = flags;
	setString(v, value);
	RegisterCvar(v);
}

} // namespace

void setCvar(const char* name, const char* value, int flags)
{
	cvar_t* v = CVarGetPointer(name);
	if (!v) {
		addEngineCvar(name, value, flags);
		return;
	}
	setString(v, value);
}

void boot()
{
	static bool booted;
	if (booted)
		return;
	booted = true;

	char dir[] = "/tmp/reunion-test-XXXXXX";
	if (!mkdtemp(dir))
		abort();
	g_pluginPath = std::string(dir) + "/reunion_mm_i386.so";

	g_eng.pfnInfoKeyValue = InfoKeyValue;
	g_eng.pfnServerPrint = ServerPrint;
	g_eng.pfnAlertMessage = AlertMessage;
	g_eng.pfnCvar_RegisterVariable = RegisterCvar;
	g_eng.pfnCVarGetPointer = CVarGetPointer;
	g_eng.pfnCVarGetString = CVarGetString;
	g_eng.pfnCvar_DirectSet = CvarDirectSet;
	g_eng.pfnGetGameDir = GetGameDir;
	g_eng.pfnGetPlayerUserId = GetPlayerUserId;
	g_eng.pfnServerCommand = ServerCommand;
	g_eng.pfnServerExecute = ServerExecute;
	g_eng.pfnCmd_Argc = CmdArgc;
	g_eng.pfnCmd_Argv = CmdArgv;
	g_eng.pfnAddServerCommand = AddServerCommand;

	g_funcs.RejectConnection = RejectConnection;
	g_funcs.GetNetMessage = GetNetMessage;
	g_funcs.GetMsgReadCount = GetMsgReadCount;
	g_funcs.FilterUser = FilterUser;
	g_funcs.NET_SendPacket = NetSendPacket;
	g_funcs.CheckChallenge = CheckChallenge;
	g_funcs.SV_GetChallenge = GetChallenge;
	g_funcs.GSBSecure = GSBSecure;
	g_funcs.GetRealTime = GetRealTime;
	g_funcs.GetCvarVars = GetCvarVars;
	g_funcs.RegisterPluginApi = RegisterPluginApi;
	g_funcs.MSG_WriteByte = MSG_WriteByte;
	g_funcs.MSG_WriteString = MSG_WriteString;

	g_mutil.pfnGetPluginPath = GetPluginPath;
	g_mutil.pfnLogError = LogError;
	g_mutil.pfnGetHookTables = GetHookTables;
	g_gameDll.pfnGetGameDescription = GetGameDescription;

	g_globals.pStringBase = g_stringBase;
	g_globals.mapname = 1;

	addEngineCvar("hostname", "Test Server | DM", FCVAR_SERVER);
	addEngineCvar("sv_tags", "", 0);
	addEngineCvar("sv_visiblemaxplayers", "-1", 0);
	addEngineCvar("sv_password", "", FCVAR_SERVER | FCVAR_PROTECTED);
	addEngineCvar("net_address", "192.0.2.10:27015", 0);
	addEngineCvar("hostport", "27015", 0);
	addEngineCvar("sv_contact", "", FCVAR_SERVER);
	addEngineCvar("mp_logecho", "1", 0);
	addEngineCvar("mp_timelimit", "10", FCVAR_SERVER);
	addEngineCvar("mp_friendlyfire", "0", FCVAR_SERVER);

	for (int i = 0; i < MAX_PLAYERS; i++)
		clients[i].id = i;

	// what Meta_Query, GiveFnptrsToDll and Reunion_Load do, without the engine module lookup
	plugin_info_t* info;
	Meta_Query((char *)META_INTERFACE_VERSION, &info, &g_mutil);
	GiveFnptrsToDll(&g_eng, &g_globals);
	gpMetaGlobals = &g_metaGlobals;
	gpGamedllFuncs = &g_gameDllFuncs;

	Reunion_Utils_Init();
	writeConfig(liveConfig());
	if (!Reunion_Cfg_LoadDefault())
		abort();

	g_RehldsApi = &g_api;
	g_RehldsFuncs = g_api.GetFuncs();
	g_RehldsHookchains = g_api.GetHookchains();
	g_RehldsSvs = g_api.GetServerStatic();

	Reunion_Init_Players();
	Reunion_Init_Authorizers();
	Reunion_Init_ServerInfo();
	Reunion_Auth_Init();
	Reunion_Api_Init();
}

std::string liveConfig(const std::string& extra)
{
	// reunion.cfg.example of the server repo with a test salt; never the live salt
	return
		"cid_Steam = 1\n"
		"cid_SteamPending = 5\n"
		"cid_HLTV = 5\n"
		"cid_NoSteam47 = 5\n"
		"cid_NoSteam48 = 5\n"
		"cid_RevEmu = 1\n"
		"cid_RevEmu2013 = 1\n"
		"cid_SC2009 = 1\n"
		"cid_OldRevEmu = 1\n"
		"cid_SteamEmu = 1\n"
		"cid_AVSMP = 1\n"
		"cid_Setti = 3\n"
		"cid_SXEI = 1\n"
		"AuthVersion = 4\n"
		"SteamIdHashSalt = test-salt-0123456789abcdef-not-live\n"
		"SC2009_RevCompatMode = 1\n"
		"EnableSXEIdGeneration = 0\n"
		"EnableGenPrefix2 = 0\n"
		"HLTVExcept_IP = 127.0.0.1\n"
		"GamerzKeyPrefix = GZ\n"
		"GamerzIdPrefix = 9\n"
		"GamerzTrusted_IP =\n"
		"IPGen_Prefix1 = 0\n"
		"IPGen_Prefix2 = 4\n"
		"Native_Prefix1 = 0\n"
		"RevEmu_Prefix1 = 1\n"
		"RevEmu2013_Prefix1 = 1\n"
		"SC2009_Prefix1 = 1\n"
		"OldRevEmu_Prefix1 = 2\n"
		"SteamEmu_Prefix1 = 3\n"
		"AVSMP_Prefix1 = 4\n"
		"Setti_Prefix1 = 5\n"
		"SXEI_Prefix1 = 6\n"
		"ServerInfoAnswerType = 0\n"
		"FixBuggedQuery = 1\n"
		"EnableQueryLimiter = 1\n"
		"QueryFloodBanLevel = 400\n"
		"QueryFloodBanTime = 10\n"
		"[QueryLimiterExceptIP]\n"
		"\n"
		"AllowSplitPackets = 0\n"
		"IDClientsLimit = 1\n"
		"LoggingMode = 0\n"
		+ extra;
}

bool reset(const std::string& cfgText, int maxPlayers)
{
	boot();

	time = 1000.0;
	challenge = 0x12345678;
	recordPackets = true;
	sent.clear();
	rejects.clear();
	console.clear();
	logged.clear();
	commands.clear();
	bannedIds.clear();
	steamDisconnects.clear();
	g_svs.maxClients = maxPlayers;
	g_svs.logActive = false;

	writeConfig(cfgText);
	bool loaded = Reunion_Cfg_LoadDefault();

	for (int i = 0; i < MAX_PLAYERS; i++) {
		FakeClient& c = clients[i];
		c.connected = false;
		c.fakeClient = false;
		c.name[0] = '\0';
		c.userid = USERID_t();
		c.chan.adr = netadr_t();
	}
	memset(edicts, 0, sizeof edicts);

	Reunion_Init_Players();

	delete g_ServerInfo;
	srand(1);
	g_ServerInfo = new CServerInfo();

	DLL_FUNCTIONS dll;
	int version = INTERFACE_VERSION;
	GetEntityAPI2(&dll, &version);
	dll.pfnServerActivate(edicts, MAX_PLAYERS + 1, maxPlayers);

	return loaded;
}

netadr_t adr(const char* ip, uint16 port)
{
	netadr_t a{};
	a.type = NA_IP;
	uint32 addr = inet_addr(ip);
	memcpy(a.ip, &addr, 4);
	a.port = htons(port);
	return a;
}

std::string hex(const void* data, size_t len)
{
	static const char digits[] = "0123456789abcdef";
	std::string s;
	for (size_t i = 0; i < len; i++) {
		uint8_t b = ((const uint8_t *)data)[i];
		s += digits[b >> 4];
		s += digits[b & 15];
	}
	return s;
}

std::string hex(const std::vector<uint8_t>& v)
{
	return hex(v.data(), v.size());
}

ConnectResult connect(const ConnectArgs& args)
{
	ConnectResult res;
	FakeClient& cl = clients[args.slot];
	netadr_t from = adr(args.ip.c_str(), args.port);
	size_t rejectsBefore = rejects.size();
	size_t consoleBefore = console.size();

	// the engine keeps these in its own buffers
	std::vector<char> protinfo(args.protinfo.begin(), args.protinfo.end());
	protinfo.push_back('\0');
	std::vector<char> userinfo(args.userinfo.begin(), args.userinfo.end());
	userinfo.push_back('\0');

	FakeChain<int, netadr_t*, int> protocolChain([](netadr_t*, int) { return TRUE; });
	FakeChain<int, netadr_t*, char*, uint16*, int*, char*, char*> keyInfoChain(
		[](netadr_t*, char*, uint16*, int*, char*, char*) { return TRUE; });
	FakeChain<int, netadr_t*, int, char*, char*> certChain([](netadr_t*, int, char*, char*) { return TRUE; });
	FakeChain<qboolean, IGameClient*, const void*, unsigned int> steamChain(
		[&args](IGameClient* c, const void*, unsigned int) -> qboolean {
			if (!args.steamValid)
				return FALSE;
			USERID_t* id = c->GetNetworkUserID();
			id->idtype = AUTH_IDTYPE_STEAM;
			id->m_SteamID = args.steamId;
			return TRUE;
		});

	FakeVoidChain<> connectChain([&]() {
		if (!SV_CheckProtocol_hook(&protocolChain, &from, args.protocol))
			return;

		uint16 port = 0;
		int authProtocol = 0;
		char raw[512] = "";
		char cdkey[64] = "";
		if (!SV_CheckKeyInfo_hook(&keyInfoChain, &from, protinfo.data(), &port, &authProtocol, raw, cdkey))
			return;

		g_netMessage.data = g_netMessageData;
		g_netMessage.maxsize = sizeof g_netMessageData;
		g_netMessage.cursize = 100;
		g_msgReadCount = 100;
		if (!SV_FinishCertificateCheck_hook(&certChain, &from, authProtocol, raw, userinfo.data()))
			return;

		cl.userid = USERID_t();
		uint8_t* ticket = args.ticket.empty() ? nullptr : new uint8_t[args.ticket.size()];
		if (ticket)
			memcpy(ticket, args.ticket.data(), args.ticket.size());

		if (Steam_NotifyClientConnect_hook(&steamChain, &cl, ticket, (unsigned int)args.ticket.size())) {
			res.accepted = true;
			cl.connected = true;
			cl.chan.adr = from;
			strncpy(cl.name, InfoKeyValue(userinfo.data(), "name"), sizeof cl.name - 1);
		}
		delete[] ticket;
	});

	hookOf(g_hookchains.SV_ConnectClient())(&connectChain);

	if (rejects.size() > rejectsBefore)
		res.reject = rejects.back();
	else if (!res.accepted && console.size() > consoleBefore)
		res.reject = console.back();

	if (res.accepted) {
		FakeChain<char*, USERID_t*> idChain([](USERID_t*) -> char* { return (char *)"ENGINE"; });
		res.id = hookOf(g_hookchains.SV_GetIDString())(&idChain, cl.GetNetworkUserID());
		res.userid = *cl.GetNetworkUserID();
		res.authKind = g_Players[args.slot]->GetAuthKind();
	}

	return res;
}

void disconnect(int slot)
{
	FakeClient& cl = clients[slot];
	FakeVoidChain<IGameClient*> chain([](IGameClient*) {});
	hookOf(g_hookchains.Steam_NotifyClientDisconnect())(&chain, &cl);
	cl.connected = false;
	cl.name[0] = '\0';
}

bool packet(const void* data, size_t len, const netadr_t& from, bool* passed)
{
	bool handedOn = false;
	FakeChain<bool, uint8*, unsigned int, const netadr_t&> chain(
		[&handedOn](uint8*, unsigned int, const netadr_t&) { handedOn = true; return true; });

	uint8_t* buf = new uint8_t[len ? len : 1];
	if (len)
		memcpy(buf, data, len);
	bool r = hookOf(g_hookchains.PreprocessPacket())(&chain, buf, (unsigned int)len, from);
	delete[] buf;

	if (passed)
		*passed = handedOn;
	return r;
}

bool packet(const std::string& data, const netadr_t& from, bool* passed)
{
	return packet(data.data(), data.size(), from, passed);
}

void frame(double dt)
{
	time += dt;
	FakeVoidChain<> chain([]() {});
	hookOf(g_hookchains.SV_Frame())(&chain);
}

void command(const std::vector<std::string>& argv)
{
	g_argv = argv;
	auto it = g_serverCommands.find(argv[0]);
	if (it != g_serverCommands.end())
		it->second();
	g_argv.clear();
}

} // namespace fake
