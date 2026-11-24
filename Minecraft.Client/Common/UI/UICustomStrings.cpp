#include "stdafx.h"
#include "UICustomStrings.h"

#include <deque>

namespace
{
	std::deque<std::wstring> &Table()
	{
		static std::deque<std::wstring> s_table;
		return s_table;
	}
}

int UICustomStrings::Get(const wchar_t *text)
{
	if (text == nullptr)
		return -1;
	std::deque<std::wstring> &table = Table();
	for (size_t i = 0; i < table.size(); ++i)
	{
		if (table[i] == text)
			return BASE_ID + static_cast<int>(i);
	}
	table.push_back(text);
	return BASE_ID + static_cast<int>(table.size() - 1);
}

const wchar_t *UICustomStrings::Lookup(int id)
{
	if (id < BASE_ID)
		return nullptr;
	std::deque<std::wstring> &table = Table();
	size_t index = static_cast<size_t>(id - BASE_ID);
	if (index >= table.size())
		return nullptr;
	return table[index].c_str();
}
