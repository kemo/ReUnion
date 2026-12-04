#pragma once

#include "reunion_shared.h"

class CSizeBuf {
private:
	uint8* m_Data;
	unsigned int m_MaxSize;
	unsigned int m_CurSize;
	unsigned int m_ReadCount;
	bool m_bOverflowed;
	bool m_bBadRead;

	template<typename T> inline bool WritePrimitive(T val) {
		T* buf = (T*)GetSpace(sizeof(T));
		if (!buf)
			return false;

		*buf = val;
		return true;
	}

	template<typename T> inline T ReadPrimitive() {
		T res;
		if (!m_bBadRead && m_ReadCount + sizeof(T) <= m_CurSize)
		{
			res = *(T *)(m_Data + m_ReadCount);
			m_ReadCount += sizeof(T);
		} else {
			m_bBadRead = true;
			res = (T) -1;
		}

		return res;
	}

public:
	CSizeBuf(const uint8* buf, unsigned int maxSize, unsigned int curSize = 0);

	uint8* GetSpace(unsigned int len);
	bool Write(const void *data, unsigned int length);

	bool WriteChar(int8 val);
	bool WriteByte(uint8 val);
	bool WriteShort(int16 val);
	bool WriteWord(uint16 val);
	bool WriteDWord(uint32 val);
	bool WriteUint64(uint64 val);
	bool WriteLong(int32 val);
	bool WriteFloat(float val);
	bool WriteString(const char* s);

	int8 ReadChar();
	uint8 ReadByte();
	int16 ReadShort();
	uint16 ReadWord();
	uint32 ReadDWord();
	uint64 ReadUint64();
	int32 ReadLong();

	void Clear();

	bool IsOverflowed() { return m_bOverflowed; }
	bool IsBadRead() { return m_bBadRead; }
	unsigned int GetCurSize() { return m_CurSize; }
	uint8* GetData() { return m_Data; }
	unsigned int GetMaxSize() { return m_MaxSize; }
	uint8* GetReadPtr() { return m_Data + m_ReadCount; }
	unsigned int GetReadPos() { return m_ReadCount; }
	unsigned int RemainingReadBytes() { return m_CurSize - m_ReadCount;  }
	bool HasSomethingToRead() { return m_ReadCount < m_CurSize; }
};
