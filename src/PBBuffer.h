#pragma once

class CPBBuffer
{
public:
	CPBBuffer(void);
	~CPBBuffer(void);
	CPBBuffer(const CPBBuffer&) = delete;
	CPBBuffer& operator=(const CPBBuffer&) = delete;
protected:
	BYTE *m_Buffer;
	BYTE *m_PBuffer;
	int m_BufferLength;
public:
	BYTE * CreateBuffer(DWORD BufferSize);
	void DeleteBuffer(void);
	BYTE * GetBuffer(void);
	DWORD GetBufferSize(void);
};
