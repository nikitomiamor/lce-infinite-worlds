#include "stdafx.h"
#include "UI.h"
#include "UIScene_BindingsTypeMenu.h"

#ifdef _WINDOWS64

UIScene_BindingsTypeMenu::UIScene_BindingsTypeMenu(int iPad, void *initData, UILayer *parentLayer) : UIScene(iPad, parentLayer)
{
	initialiseMovie();
	m_bNeedsMultiListPopulate = true;
	m_iNavigateMode = -1;
	doHorizontalResizeCheck();
}

wstring UIScene_BindingsTypeMenu::getMoviePath()
{
	if (app.GetLocalPlayerCount() > 1)
		return L"MultilistMenuSplit";
	return L"MultilistMenu";
}

void UIScene_BindingsTypeMenu::tick()
{
	if (m_bNeedsMultiListPopulate)
	{
		m_bNeedsMultiListPopulate = false;
		m_multiList.setupControl(this, m_rootPath, "MultiList");
		m_controls.push_back(&m_multiList);
		m_multiList.clearList();
		m_multiList.init(eControl_MultiList);

		m_multiList.AddNewButton(L"Keyboard & Mouse", eControl_Keyboard);
		m_multiList.AddNewButton(L"Controller", eControl_Controller);

		IggyName funcDoVert = registerFastName(L"DoVerticalResizeCheck");
		IggyName funcHideDesc = registerFastName(L"HideDescription");
		IggyDataValue result;
		IggyPlayerCallMethodRS(getMovie(), &result, m_rootPath, funcDoVert, 0, nullptr);
		doHorizontalResizeCheck();
		IggyPlayerCallMethodRS(getMovie(), &result, m_rootPath, funcHideDesc, 0, nullptr);
		m_multiList.HighlightItem(app.GetGameSettings(m_iPad, eGameSetting_ControlType) == 0 ? eControl_Keyboard : eControl_Controller);
	}

	if (m_iNavigateMode >= 0)
	{
		int mode = m_iNavigateMode;
		m_iNavigateMode = -1;
		ui.NavigateToScene(m_iPad, eUIScene_KeybindsMenu, reinterpret_cast<void*>(static_cast<intptr_t>(mode)));
	}

	UIScene::tick();
}

void UIScene_BindingsTypeMenu::updateTooltips()
{
	ui.SetTooltips(m_iPad, IDS_TOOLTIPS_SELECT, IDS_TOOLTIPS_BACK);
}

void UIScene_BindingsTypeMenu::updateComponents()
{
	bool bNotInGame = (Minecraft::GetInstance()->level == nullptr);
	if (bNotInGame)
	{
		m_parentLayer->showComponent(m_iPad, eUIComponent_Panorama, true);
		m_parentLayer->showComponent(m_iPad, eUIComponent_Logo, true);
	}
	else
	{
		m_parentLayer->showComponent(m_iPad, eUIComponent_Panorama, false);
		m_parentLayer->showComponent(m_iPad, eUIComponent_Logo, app.GetLocalPlayerCount() == 1);
	}
}

void UIScene_BindingsTypeMenu::handleGainFocus(bool navBack)
{
	if (navBack)
		m_bNeedsMultiListPopulate = true;
}

void UIScene_BindingsTypeMenu::handleInput(int iPad, int key, bool repeat, bool pressed, bool released, bool &handled)
{
	ui.AnimateKeyPress(iPad, key, repeat, pressed, released);

	switch (key)
	{
	case ACTION_MENU_CANCEL:
		if (pressed)
			navigateBack();
		break;
	case ACTION_MENU_OK:
	case ACTION_MENU_UP:
	case ACTION_MENU_DOWN:
	case ACTION_MENU_LEFT:
	case ACTION_MENU_RIGHT:
		sendInputToMovie(key, repeat, pressed, released);
		break;
	}
}

void UIScene_BindingsTypeMenu::handlePress(F64 controlId, F64 childId)
{
	ui.PlayUISFX(eSFX_Press);

	switch (static_cast<int>(childId))
	{
	case eControl_Keyboard:
		m_iNavigateMode = 0;
		break;
	case eControl_Controller:
		m_iNavigateMode = 1;
		break;
	}
}

#endif
