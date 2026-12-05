// Builders of the auth tickets that each emulator sends in the connect packet.
#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace tickets {

typedef std::vector<uint8_t> bytes;

uint32_t revHash(const char* str);

// A ticket that IsValidSteamTicket accepts; the Steam verdict comes from the fake engine.
bytes steam();

// RevEmu 2013 (version 0x53, 136 bytes) and SteamClient 2009 (120 bytes): the auth string is encrypted
// with a per-ticket key, the key with the public RevEmu key; a SHA-256 digest and revHash check it.
bytes revEmu2013(const std::string& authString);
bytes steamClient2009(const std::string& authString);

// RevEmu (version 0x4A, 152 bytes): the auth string in clear text.
bytes revEmu(const std::string& authString);

// Old RevEmu (10 bytes): the volume id of the first disk.
bytes oldRevEmu(uint32_t volumeId);

// SteamEmu (768 bytes) and AVSMP (28 bytes): an account id in clear text.
bytes steamEmu(uint32_t accountId);
bytes avsmp(uint32_t accountId);

// Setti server scanner (768 bytes).
bytes setti();

} // namespace tickets
