#include "precompiled.h"

void CQueryBanlist::add(uint32_t ip, uint32_t time, int pps)
{
	uint32_t end = (uint32_t)g_ServerInfo->getRealTime() + time * 60;
	if (end < m_firstEnd)
		m_firstEnd = end;

	auto it = m_bans.find(ntohl(ip));
	if (it == m_bans.end()) {
		m_bans[ntohl(ip)] = { end, pps };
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

	if (m_banLines >= MAX_FLOOD_BAN_LINES) {
		m_bansNotLogged++;
		return;
	}

	m_banLines++;
	const char* ipstr = util_adr_to_string(ip);
	LCPrintf(true, "ip %s banned for %i minutes for query flooding (PPS: %i)\n", ipstr, time, pps);
}

void CQueryBanlist::flushLog(double realtime)
{
	if (realtime - m_logStart < QUERY_FLOOD_LOG_INTERVAL)
		return;

	if (m_bansNotLogged)
		LCPrintf(true, "%u more ips banned for query flooding\n", m_bansNotLogged);

	m_logStart = realtime;
	m_banLines = 0;
	m_bansNotLogged = 0;
}

void CQueryBanlist::addBan(uint32_t ip, uint32_t time)
{
	add(ip, time, 0);
	util_console_print("ReuBans: ip %s banned for %i minutes from console\n", util_adr_to_string(ip), time);
}

bool CQueryBanlist::removeBan(uint32_t ip)
{
	if (m_bans.erase(ntohl(ip))) {
		util_console_print("ReuBans: removed ban of %s\n", util_adr_to_string(ip));
		return true;
	}

	util_console_print("ReuBans: ip %s is not banned\n", util_adr_to_string(ip));
	return false;
}

void CQueryBanlist::removeExpired(uint32_t realtime)
{
	if (realtime <= m_firstEnd)
		return;

	m_firstEnd = UINT32_MAX;
	for (auto it = m_bans.begin(); it != m_bans.end(); ) {
		if (it->second.end < realtime) {
			it = m_bans.erase(it);
			continue;
		}
		if (it->second.end < m_firstEnd)
			m_firstEnd = it->second.end;
		++it;
	}
}

void CQueryBanlist::print()
{
	util_console_print("%-16s\t%-8s\tExpire time\n", "IP", "pps");

	for (auto& b : m_bans) {
		uint32_t exp = b.second.end - (uint32_t)g_ServerInfo->getRealTime();
		util_console_print("%-16s\t%-8u\t%u:%.2u\n", util_adr_to_string(htonl(b.first)), b.second.pps, exp / 60, exp % 60);
	}
}
