#pragma once

#include "UIControl_ButtonList.h"

class UIControl_IconButtonListBase : public UIControl_ButtonList
{
protected:
	IggyName m_funcUseIggyIcons;
	IggyName m_funcEnableItem;
	IggyName m_funcSetItemLabel;

	void callList(IggyName func, int argc, IggyDataValue *args);

public:
	virtual bool setupControl(UIScene *scene, IggyValuePath *parent, const string &controlName);

	void UseIggyIcons();
	void EnableListItem(int index, bool enable);
	void SetListItemLabel(int index, const wstring &label);
};

class UIControl_LayerIconButtonList : public UIControl_IconButtonListBase
{
private:
	IggyName m_funcSetLayerLabel;

public:
	virtual bool setupControl(UIScene *scene, IggyValuePath *parent, const string &controlName);

	void AddNewItem(const wstring &label, const wstring &secondary, int id);
	void SetLayerLabel(int index, const wstring &label);
};

class UIControl_CheckboxButtonList : public UIControl_IconButtonListBase
{
private:
	IggyName m_funcSetCheckBox;

public:
	virtual bool setupControl(UIScene *scene, IggyValuePath *parent, const string &controlName);

	void AddNewItem(const wstring &label, int id, bool checked);
	void SetCheckBox(int index, bool checked);
};

class UIControl_IconLeftButtonList : public UIControl_IconButtonListBase
{
public:
	void AddNewItem(const wstring &label, int id);
};
