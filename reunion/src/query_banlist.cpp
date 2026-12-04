#include "precompiled.h"

void CQueryBanlist::add(uint32_t ip, uint32_t time, int pps)
{
	uint32_t end = (uint32_t)g_ServerInfo->getRealTime() + time * 60;
	auto it = m_bans.find(ip);
	if (it == m_bans.end()) {
		m_bans[ip] = { end, pps };
		return;
	}

	// a second ban of the address: the later end wins, as with the two list entries of before
	if (end > it->second.end)
		it->second.end = end;
	if (pps)
		it->second.pps = pps;
}

void CQueryBanlist::addBan(uint32_t ip, uint32_t time, int pps)
{
	add(ip, time, pps);
	const char* ipstr = util_adr_to_string(ip);
	LCPrintf(true, "ip %s banned for %i minutes for query flooding (PPS: %i)\n", ipstr, time, pps);
}

void CQueryBanlist::addBan(uint32_t ip, uint32_t time)
{
	add(ip, time, 0);
	util_console_print("ReuBans: ip %s banned for %i minutes from console\n", util_adr_to_string(ip), time);
}

bool CQueryBanlist::removeBan(uint32_t ip)
{
	if (m_bans.erase(ip)) {
		util_console_print("ReuBans: removed ban of %s\n", util_adr_to_string(ip));
		return true;
	}

	util_console_print("ReuBans: ip %s is not banned\n", util_adr_to_string(ip));
	return false;
}

bool CQueryBanlist::isBanned(uint32_t ip) const
{
	return !m_bans.empty() && m_bans.find(ip) != m_bans.end();
}

void CQueryBanlist::removeExpired(uint32_t realtime)
{
	for (auto it = m_bans.begin(); it != m_bans.end(); ) {
		if (it->second.end < realtime)
			it = m_bans.erase(it);
		else
			++it;
	}
}

void CQueryBanlist::print()
{
	// sorted by address: the map has no order
	std::vector<std::pair<uint32_t, ban_t>> bans(m_bans.begin(), m_bans.end());
	std::sort(bans.begin(), bans.end(), [](const std::pair<uint32_t, ban_t>& a, const std::pair<uint32_t, ban_t>& b) {
		return ntohl(a.first) < ntohl(b.first);
	});

	util_console_print("%-16s\t%-8s\tExpire time\n", "IP", "pps");

	for (auto& b : bans) {
		uint32_t exp = b.second.end - (uint32_t)g_ServerInfo->getRealTime();
		util_console_print("%-16s\t%-8u\t%u:%.2u\n", util_adr_to_string(b.first), b.second.pps, exp / 60, exp % 60);
	}
}
