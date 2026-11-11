#pragma once

#include "UIScene.h"
#include "UIControl_MultiList.h"

class UIScene_SettingsPostProcessingMenu : public UIScene
{
private:
	enum EControls
	{
		eControl_MultiList = 0,
		eControl_DynamicLighting_Toggle = 2,

		eControl_FXAA_Toggle = 3,
		eControl_FXAA_Strength = 4,

		eControl_MipMap_Toggle = 5,
		eControl_MipMap_Strength = 6,
	};

	UIControl_MultiList m_multiList;
	bool m_bNeedsMultiListPopulate;
	bool m_bInitialPopulateDone;
	bool m_bPendingSliderUpdate;
	int m_iPendingSliderId;
	int m_iPendingSliderValue;

	bool m_bNotInGame;

	UI_BEGIN_MAP_ELEMENTS_AND_NAMES(UIScene)
	UI_END_MAP_ELEMENTS_AND_NAMES()

public:
	UIScene_SettingsPostProcessingMenu(int iPad, void* initData, UILayer* parentLayer);
	virtual ~UIScene_SettingsPostProcessingMenu();

	virtual EUIScene getSceneType() { return eUIScene_SettingsPostProcessingMenu; }

	virtual void tick();
	virtual void updateTooltips();
	virtual void updateComponents();

protected:
	// TODO: This should be pure virtual in this class
	virtual wstring getMoviePath();

public:
	// INPUT
	virtual void handleInput(int iPad, int key, bool repeat, bool pressed, bool released, bool& handled);

	virtual void handleSliderMove(F64 sliderId, F64 currentValue);
	virtual void handleCheckboxToggled(F64 controlId, bool selected);
	virtual void handlePress(F64 controlId, F64 childId);
	virtual void handleGainFocus(bool navBack);

	void applyChangedSettings();
};
