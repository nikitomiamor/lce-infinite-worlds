#pragma once

#include "UIScene.h"
#include "UIControl_SuperflatLists.h"
#include "../../../Minecraft.World/FlatGeneratorInfo.h"

class UIScene_SuperflatPresetsMenu : public UIScene
{
private:
	enum EControls
	{
		eControl_PresetsList = 0,
		eControl_Save = 100,
		eControl_PresetBase = 0,
		eControl_CustomBase = 200,
	};

	UIControl_Label m_title;
	UIControl_IconLeftButtonList m_list;

	UI_BEGIN_MAP_ELEMENTS_AND_NAMES(UIScene)
		UI_MAP_ELEMENT( m_title, "PresetsTitle")
		UI_MAP_ELEMENT( m_list, "PresetsList")
	UI_END_MAP_ELEMENTS_AND_NAMES()

	FlatGeneratorInfo *m_info;
	bool m_bNeedsPopulate;
	bool m_bPopulated;
	bool m_bIgnoreInput;
	int m_iFocusId;
	int m_iPendingPress;
	int m_iPendingDelete;
	bool m_bPendingSaveName;
	wstring m_pendingName;

	void populate();
	bool isCustomId(int id);
	static int KeyboardCompleteCallback(LPVOID lpParam, bool bRes);

public:
	UIScene_SuperflatPresetsMenu(int iPad, void *initData, UILayer *parentLayer);

	virtual EUIScene getSceneType() { return eUIScene_SuperflatPresetsMenu; }

	virtual void tick();
	virtual void updateTooltips();
	virtual void updateComponents();
	virtual void handleGainFocus(bool navBack);
	virtual void customDraw(IggyCustomDrawCallbackRegion *region);

protected:
	virtual wstring getMoviePath();

public:
	virtual void handleInput(int iPad, int key, bool repeat, bool pressed, bool released, bool &handled);
	virtual void handlePress(F64 controlId, F64 childId);
	virtual void handleFocusChange(F64 controlId, F64 childId);
};
