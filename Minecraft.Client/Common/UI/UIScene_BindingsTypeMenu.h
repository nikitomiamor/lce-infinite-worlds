#pragma once

#include "UIScene.h"
#include "UIControl_MultiList.h"

class UIScene_BindingsTypeMenu : public UIScene
{
private:
	enum EControls
	{
		eControl_MultiList = 0,
		eControl_Keyboard = 1,
		eControl_Controller = 2,
	};

	UIControl_MultiList m_multiList;
	bool m_bNeedsMultiListPopulate;
	int m_iNavigateMode;

	UI_BEGIN_MAP_ELEMENTS_AND_NAMES(UIScene)
	UI_END_MAP_ELEMENTS_AND_NAMES()

public:
	UIScene_BindingsTypeMenu(int iPad, void *initData, UILayer *parentLayer);

	virtual EUIScene getSceneType() { return eUIScene_BindingsTypeMenu; }

	virtual void tick();
	virtual void updateTooltips();
	virtual void updateComponents();
	virtual void handleGainFocus(bool navBack);

protected:
	virtual wstring getMoviePath();

public:
	virtual void handleInput(int iPad, int key, bool repeat, bool pressed, bool released, bool &handled);
	virtual void handlePress(F64 controlId, F64 childId);
};
