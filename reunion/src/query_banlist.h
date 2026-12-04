#pragma once

#include <map>

// Addresses banned by the query limiter or by reu_ban. isBanned runs for every incoming packet, and a flood
// from spoofed sources can ban thousands of addresses: a map, keyed by the address in host order (the
// order of reu_bans). Not std::unordered_map: it needs GLIBCXX_3.4.18, and HLDS can load an older libstdc++.
class CQueryBanlist
{
public:
	void addBan(uint32_t ip, uint32_t time, int pps);
	void addBan(uint32_t ip, uint32_t time);
	bool removeBan(uint32_t ip);
	bool isBanned(uint32_t ip) const { return !m_bans.empty() && m_bans.find(ntohl(ip)) != m_bans.end(); }	// every packet
	void removeExpired(uint32_t realtime);
	void flushLog(double realtime);
	void print();

private:
	struct ban_t
	{
		uint32_t end;
		int pps;
	};

	void add(uint32_t ip, uint32_t time, int pps);

	std::map<uint32_t, ban_t> m_bans;
	uint32_t m_firstEnd = UINT32_MAX;	// no ban ends before this time: removeExpired skips the walk

	// A flood with forged sources can ban 64 addresses each check. Each ban line is critical (written in
	// LoggingMode 0 too), so log a few per QUERY_FLOOD_LOG_INTERVAL and then a count.
	enum { MAX_FLOOD_BAN_LINES = 8 };
	double m_logStart = 0.0;
	unsigned m_banLines = 0;
	unsigned m_bansNotLogged = 0;
};
