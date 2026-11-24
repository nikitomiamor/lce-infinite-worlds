#pragma once

namespace UICustomStrings
{
	static const int BASE_ID = 0x40000000;

	int Get(const wchar_t *text);
	const wchar_t *Lookup(int id);
}
