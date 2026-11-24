#include "stdafx.h"
#include "UI.h"
#include "UIControl_SuperflatLists.h"

namespace
{
	void SetString(IggyDataValue &value, const wstring &text)
	{
		value.type = IGGY_DATATYPE_string_UTF16;
		value.string16.string = (IggyUTF16 *)text.c_str();
		value.string16.length = static_cast<S32>(text.length());
	}

	void SetNumber(IggyDataValue &value, double number)
	{
		value.type = IGGY_DATATYPE_number;
		value.number = number;
	}

	void SetBool(IggyDataValue &value, bool flag)
	{
		value.type = IGGY_DATATYPE_boolean;
		value.boolval = flag;
	}
}

bool UIControl_IconButtonListBase::setupControl(UIScene *scene, IggyValuePath *parent, const string &controlName)
{
	bool success = UIControl_ButtonList::setupControl(scene, parent, controlName);
	m_funcUseIggyIcons = registerFastName(L"UseIggyIcons");
	m_funcEnableItem = registerFastName(L"EnableItem");
	m_funcSetItemLabel = registerFastName(L"SetItemLabel");
	return success;
}

void UIControl_IconButtonListBase::callList(IggyName func, int argc, IggyDataValue *args)
{
	IggyDataValue result;
	IggyPlayerCallMethodRS(m_parentScene->getMovie(), &result, getIggyValuePath(), func, argc, args);
}

void UIControl_IconButtonListBase::UseIggyIcons()
{
	callList(m_funcUseIggyIcons, 0, nullptr);
}

void UIControl_IconButtonListBase::EnableListItem(int index, bool enable)
{
	IggyDataValue args[2];
	SetNumber(args[0], index);
	SetBool(args[1], enable);
	callList(m_funcEnableItem, 2, args);
}

void UIControl_IconButtonListBase::SetListItemLabel(int index, const wstring &label)
{
	IggyDataValue args[2];
	SetNumber(args[0], index);
	SetString(args[1], label);
	callList(m_funcSetItemLabel, 2, args);
}

bool UIControl_LayerIconButtonList::setupControl(UIScene *scene, IggyValuePath *parent, const string &controlName)
{
	bool success = UIControl_IconButtonListBase::setupControl(scene, parent, controlName);
	m_funcSetLayerLabel = registerFastName(L"SetLayerLabel");
	return success;
}

void UIControl_LayerIconButtonList::AddNewItem(const wstring &label, const wstring &secondary, int id)
{
	wstring empty;
	IggyDataValue args[4];
	SetString(args[0], label);
	SetString(args[1], secondary);
	SetNumber(args[2], id);
	SetString(args[3], empty);
	callList(m_addNewItemFunc, 4, args);
	++m_itemCount;
}

void UIControl_LayerIconButtonList::SetLayerLabel(int index, const wstring &label)
{
	IggyDataValue args[2];
	SetNumber(args[0], index);
	SetString(args[1], label);
	callList(m_funcSetLayerLabel, 2, args);
}

bool UIControl_CheckboxButtonList::setupControl(UIScene *scene, IggyValuePath *parent, const string &controlName)
{
	bool success = UIControl_IconButtonListBase::setupControl(scene, parent, controlName);
	m_funcSetCheckBox = registerFastName(L"SetCheckBox");
	return success;
}

void UIControl_CheckboxButtonList::AddNewItem(const wstring &label, int id, bool checked)
{
	wstring empty;
	IggyDataValue args[4];
	SetString(args[0], label);
	SetNumber(args[1], id);
	SetBool(args[2], checked);
	SetString(args[3], empty);
	callList(m_addNewItemFunc, 4, args);
	++m_itemCount;
}

void UIControl_CheckboxButtonList::SetCheckBox(int index, bool checked)
{
	IggyDataValue args[2];
	SetNumber(args[0], index);
	SetBool(args[1], checked);
	callList(m_funcSetCheckBox, 2, args);
}

void UIControl_IconLeftButtonList::AddNewItem(const wstring &label, int id)
{
	wstring empty;
	IggyDataValue args[4];
	SetString(args[0], label);
	SetNumber(args[1], id);
	SetString(args[2], empty);
	SetString(args[3], empty);
	callList(m_addNewItemFunc, 4, args);
	++m_itemCount;
}
