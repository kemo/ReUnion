#include "precompiled.h"

uint8* CSizeBuf::GetSpace(unsigned int len) {
	if (m_bOverflowed) {
		return NULL;
	}

	if (m_CurSize + len > m_MaxSize) {
		m_bOverflowed = true;
		return NULL;
	}

	uint8* res = m_Data + m_CurSize;
	m_CurSize += len;
	return res;
}

bool CSizeBuf::Write(const void *data, unsigned int length) {
	uint8* buf = GetSpace(length);
	if (!buf)
		return false;

	memcpy(buf, data, length);
	return true;
}

bool CSizeBuf::WriteChar(int8 val) {
	return WritePrimitive(val);
}

bool CSizeBuf::WriteByte(uint8 val) {
	return WritePrimitive(val);
}

bool CSizeBuf::WriteShort(int16 val) {
	return WritePrimitive(val);
}

bool CSizeBuf::WriteWord(uint16 val) {
	return WritePrimitive(val);
}

bool CSizeBuf::WriteDWord(uint32 val) {
	return WritePrimitive(val);
}

bool CSizeBuf::WriteUint64(uint64 val) {
	return WritePrimitive(val);
}

bool CSizeBuf::WriteLong(int32 val) {
	return WritePrimitive(val);
}

bool CSizeBuf::WriteFloat(float val) {
	return WritePrimitive(val);
}

bool CSizeBuf::WriteString(const char* s) {
	if (!s) s = "";
	return Write(s, strlen(s) + 1);
}

CSizeBuf::CSizeBuf(const uint8* buf, unsigned int maxSize, unsigned int curSize) {
	Clear();
	m_Data = (uint8_t *)buf;
	m_MaxSize = maxSize;
	m_CurSize = curSize;
}

void CSizeBuf::Clear() {
	m_CurSize = m_ReadCount = 0;
	m_bOverflowed = m_bBadRead = false;
}

uint32 CSizeBuf::ReadDWord() {
	return ReadPrimitive<uint32>();
}

uint64 CSizeBuf::ReadUint64() {
	return ReadPrimitive<uint64>();
}

int32 CSizeBuf::ReadLong() {
	return ReadPrimitive<int32>();
}

int8 CSizeBuf::ReadChar() {
	return ReadPrimitive<int8>();
}

uint8 CSizeBuf::ReadByte() {
	return ReadPrimitive<uint8>();
}

int16 CSizeBuf::ReadShort() {
	return ReadPrimitive<int16>();
}

uint16 CSizeBuf::ReadWord() {
	return ReadPrimitive<uint16>();
}
