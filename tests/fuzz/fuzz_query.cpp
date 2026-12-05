// Fuzzes the packet handling: queries, the limiter, the ban list and split answers.
// Input: [config] then records [op][arg][len][payload...] until the end.
#include "fake_engine.h"

namespace {

const char* const SOURCES[] = {
	"198.51.100.7", "198.51.100.8", "203.0.113.66", "127.0.0.1", "10.0.0.1", "192.0.2.200", "0.0.0.0", "255.255.255.255",
};

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size < 1)
		return 0;

	char extra[256];
	snprintf(extra, sizeof extra,
		"ServerInfoAnswerType = %d\nAllowSplitPackets = %d\nEnableQueryLimiter = %d\nFixBuggedQuery = %d\nQueryFloodBanTime = %d\n",
		data[0] % 3, (data[0] >> 2) & 1, (data[0] >> 3) & 1, (data[0] >> 4) & 1, (data[0] >> 5) & 1 ? 10 : 0);
	std::string cfg = fake::liveConfig(extra);
	cfg.replace(cfg.find("[QueryLimiterExceptIP]\n"), 23, "[QueryLimiterExceptIP]\n198.51.100.8\n");
	fake::reset(cfg);
	fake::clients[0].connected = true;
	strcpy(fake::clients[0].name, "Player");
	fake::clients[0].chan.adr = fake::adr("198.51.100.7");
	fake::frame(0.0);

	size_t i = 1;
	while (i + 3 <= size) {
		uint8_t op = data[i], arg = data[i + 1];
		size_t len = std::min<size_t>(data[i + 2] * ((op & 0x40) ? 8 : 1), size - i - 3);
		const uint8_t* payload = data + i + 3;
		i += 3 + len;
		const netadr_t from = fake::adr(SOURCES[arg % 8], 27005 + (arg >> 3));

		switch (op & 3) {
		case 0: {
			std::vector<uint8_t> p;
			if (op & 0x80)
				p.assign(4, 0xFF);
			p.insert(p.end(), payload, payload + len);
			if (op & 0x20 && p.size() >= 9)
				memcpy(&p[5], &fake::challenge, 4);
			fake::packet(p.data(), p.size(), from);
			break;
		}
		case 1:
			fake::frame(arg / 64.0);
			break;
		case 2: {
			std::string ip(SOURCES[arg % 8]);
			if (op & 4)
				fake::command({ "reu_ban", ip, std::to_string(arg >> 3) });
			else if (op & 8)
				fake::command({ "reu_unban", ip });
			else
				fake::command({ "reu_bans" });
			break;
		}
		case 3: {
			std::string value((const char *)payload, len);
			fake::setCvar((op & 4) ? "hostname" : "sv_tags", value.c_str());
			fake::clients[arg % 20].connected = (op & 8) != 0;
			break;
		}
		}
		fake::sent.clear();
	}

	fake::setCvar("hostname", "Test Server | DM");
	fake::setCvar("sv_tags", "");
	fake::console.clear();
	fake::logged.clear();
	return 0;
}
