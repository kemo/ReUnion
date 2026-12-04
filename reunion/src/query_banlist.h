#pragma once

#include <unordered_map>

// Addresses banned by the query limiter or by reu_ban. isBanned runs for every incoming packet, so the
// list is a hash map: a flood from spoofed sources can ban thousands of addresses.
class CQueryBanlist
{
public:
	void addBan(uint32_t ip, uint32_t time, int pps);
	void addBan(uint32_t ip, uint32_t time);
	bool removeBan(uint32_t ip);
	bool isBanned(uint32_t ip) const { return !m_bans.empty() && m_bans.find(ip) != m_bans.end(); }	// every packet
	void removeExpired(uint32_t realtime);
	void print();

private:
	struct ban_t
	{
		uint32_t end;
		int pps;
	};

	void add(uint32_t ip, uint32_t time, int pps);

	std::unordered_map<uint32_t, ban_t> m_bans;
};
