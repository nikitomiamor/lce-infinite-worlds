#pragma once

#include "UIScene.h"

struct EditServerInitData
{
	wstring name;
	wstring address;
	int (*callback)(LPVOID lpParam, bool confirmed, const wstring &name, const wstring &ip, const wstring &port);
	LPVOID lpParam;

	EditServerInitData() : callback(nullptr), lpParam(nullptr) {}
};

class UIScene_EditServerMenu : public UIScene
{
private:
	enum EControls
	{
		eControl_Name = 0,
		eControl_Address = 1,
		eControl_Cancel = 2,
		eControl_OK = 3,
	};

	UIControl_Label m_title;
	UIControl_Label m_labelName;
	UIControl_Label m_labelAddress;
	UIControl_TextInput m_editName;
	UIControl_TextInput m_editAddress;
	UIControl_Button m_buttonCancel;
	UIControl_Button m_buttonOK;
	IggyName m_funcSetOKEnabled;

	UI_BEGIN_MAP_ELEMENTS_AND_NAMES(UIScene)
		UI_MAP_ELEMENT( m_title, "EditServerTitle")
		UI_MAP_ELEMENT( m_labelName, "ServerNameLabel")
		UI_MAP_ELEMENT( m_labelAddress, "ServerAddressLabel")
		UI_MAP_ELEMENT( m_editName, "ServerNameInput")
		UI_MAP_ELEMENT( m_editAddress, "ServerAddressInput")
		UI_MAP_ELEMENT( m_buttonCancel, "CancelButton")
		UI_MAP_ELEMENT( m_buttonOK, "OKButton")
		UI_MAP_NAME( m_funcSetOKEnabled, L"SetOKEnabled")
	UI_END_MAP_ELEMENTS_AND_NAMES()

	EditServerInitData m_data;
	wstring m_name;
	wstring m_address;
	int m_iOKEnabled;
	bool m_bIgnoreInput;
	bool m_bFinished;

	bool canConfirm();
	void syncOKButton();
	void openKeyboard(int control);
	void finish(bool confirmed);

	static int NameKeyboardCallback(LPVOID lpParam, const bool bRes);
	static int AddressKeyboardCallback(LPVOID lpParam, const bool bRes);
	static wstring ReadKeyboardText();

public:
	UIScene_EditServerMenu(int iPad, void *initData, UILayer *parentLayer);

	virtual EUIScene getSceneType() { return eUIScene_EditServerMenu; }

	virtual void tick();
	virtual void updateTooltips();
	virtual void updateComponents();

protected:
	virtual wstring getMoviePath();

public:
	virtual void handleInput(int iPad, int key, bool repeat, bool pressed, bool released, bool &handled);
	virtual void handlePress(F64 controlId, F64 childId);
#ifdef _WINDOWS64
	virtual void getDirectEditInputs(vector<UIControl_TextInput*> &inputs);
	virtual void onDirectEditFinished(UIControl_TextInput *input, UIControl_TextInput::EDirectEditResult result);
#endif
};
