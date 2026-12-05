#include "precompiled.h"
#include "tickets.h"

namespace tickets {

namespace {

const char* const REVEMU_CRYPT_KEY = "_YOU_SERIOUSLY_NEED_TO_GET_LAID_";
const uint32_t REV_SIGNATURE = ('r' << 16) + ('e' << 8) + 'v';

void put32(bytes& b, size_t off, uint32_t v) { memcpy(&b[off], &v, 4); }
void put64(bytes& b, size_t off, uint64_t v) { memcpy(&b[off], &v, 8); }

uint64_t individualSteamId(uint32_t accountId)
{
	return CSteamID(accountId, k_EUniversePublic, k_EAccountTypeIndividual).ConvertToUint64();
}

bytes revEmu2009to2013(const std::string& authString, size_t extra)
{
	// Version, Hash, RevSignature, Signature2, SteamID, [extra], EncryptedData, EncryptedKey, Digest
	const size_t dataOff = 24 + extra;
	bytes t(dataOff + 96, 0);

	char data[32] = {};
	memcpy(data, authString.data(), std::min<size_t>(authString.size(), sizeof data));

	char key[32];
	for (int i = 0; i < 32; i++)
		key[i] = char('A' + (i * 7) % 26);

	CRijndael keyCrypt;
	keyCrypt.MakeKey(REVEMU_CRYPT_KEY, CRijndael::sm_chain0, 32, 32);
	keyCrypt.EncryptBlock(key, (char *)&t[dataOff + 32]);

	CRijndael dataCrypt;
	dataCrypt.MakeKey(key, CRijndael::sm_chain0, 32, 32);
	dataCrypt.EncryptBlock(data, (char *)&t[dataOff]);

	sha2 sha;
	sha.Init(sha2::enuSHA256);
	sha.Update((sha_byte *)data, sizeof data);
	sha.End();
	int shaLen;
	memcpy(&t[dataOff + 64], sha.RawHash(shaLen), 32);

	char terminated[33] = {};
	memcpy(terminated, data, 32);
	uint32_t hash = revHash(terminated);

	put32(t, 0, 0x53);
	put32(t, 4, hash);
	put32(t, 8, REV_SIGNATURE);
	put32(t, 12, 0);
	put64(t, 16, individualSteamId(hash << 1));
	return t;
}

} // namespace

uint32_t revHash(const char* str)
{
	uint32_t hash = 0x4E67C6A7;
	for (int cc = *str; cc; cc = *++str)
		hash ^= (hash >> 2) + cc + 32 * hash;
	return hash;
}

bytes steam()
{
	return bytes(16, 0);
}

bytes revEmu2013(const std::string& authString)
{
	bytes t = revEmu2009to2013(authString, 16);
	put32(t, 24, 0x7FFFFFFF);	// ExpireTime
	return t;
}

bytes steamClient2009(const std::string& authString)
{
	return revEmu2009to2013(authString, 0);
}

bytes revEmu(const std::string& authString)
{
	bytes t(24 + 128, 0);
	memcpy(&t[24], authString.data(), std::min<size_t>(authString.size(), 127));
	uint32_t hash = revHash((const char *)&t[24]);

	put32(t, 0, 0x4A);
	put32(t, 4, hash);
	put32(t, 8, REV_SIGNATURE);
	put32(t, 12, 0);
	put64(t, 16, individualSteamId(hash << 1));
	return t;
}

bytes oldRevEmu(uint32_t volumeId)
{
	bytes t(10, 0);
	t[0] = 0xFF;
	t[1] = 0xFF;
	put32(t, 4, volumeId);
	return t;
}

bytes steamEmu(uint32_t accountId)
{
	bytes t(0x300, 0);
	put32(t, 80, 0xFFFFFFFF);
	put32(t, 84, accountId);
	return t;
}

bytes avsmp(uint32_t accountId)
{
	bytes t(28, 0);
	put32(t, 0, 0x14);
	put64(t, 12, individualSteamId(accountId));
	return t;
}

bytes setti()
{
	bytes t(0x300, 0);
	put32(t, 0, 0xD4CA7F7B);
	return t;
}

} // namespace tickets
