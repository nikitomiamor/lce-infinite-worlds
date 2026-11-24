#pragma once

#include "UIScene.h"
#include "UIControl_MultiList.h"

class UIScene_KeybindsMenu : public UIScene
{
private:
	enum EControls
	{
		eControl_MultiList = 0,
		eControl_ResetToDefaults = 1,
		eControl_Layout = 2,
		eControl_InvertLook = 3,
		eControl_SouthPaw = 4,
		eControl_SafeSprint = 5,
		eControl_Swap = 6,
		eControl_Look = 7,
		eControl_Move = 8,
		eControl_BindBase = 100,
	};

	UIControl_MultiList m_multiList;
	bool m_bController;
	wstring m_padIconPrefix;
	bool m_bNeedsMultiListPopulate;
	bool m_bInitialPopulateDone;
	bool m_bChanged;
	int m_iCaptureBind;
	bool m_bCaptureArmed;
	bool m_bIgnoreInputUntilRelease;
	bool m_bPendingReset;
	unsigned int m_uiPrevPadButtons;

	UI_BEGIN_MAP_ELEMENTS_AND_NAMES(UIScene)
	UI_END_MAP_ELEMENTS_AND_NAMES()

	int getBindCount() const;
	wstring getBindLabel(int bind, bool waiting);
	void registerPadIcons();
	wstring registerKeyIcon(int vkCode);
	void setBindRow(int bind, bool waiting);
	void refreshBindLabels();
	void setStickRows();
	void beginCapture(int bind);
	void endCapture();
	bool anyInputHeld();
	int currentLayout();
	wstring getLayoutLabel(int layout);
	void setLayout(int layout);
	bool m_bPendingLayout;
	bool m_bPendingCheckboxes;
	int m_iPendingLayout;

public:
	UIScene_KeybindsMenu(int iPad, void *initData, UILayer *parentLayer);
	virtual ~UIScene_KeybindsMenu();

	virtual EUIScene getSceneType() { return eUIScene_KeybindsMenu; }

	virtual void tick();
	virtual void updateTooltips();
	virtual void updateComponents();
	virtual void handleGainFocus(bool navBack);
	virtual void handleDestroy();

protected:
	virtual wstring getMoviePath();

public:
	virtual void handleInput(int iPad, int key, bool repeat, bool pressed, bool released, bool &handled);
	virtual void handlePress(F64 controlId, F64 childId);
	virtual void handleCheckboxToggled(F64 controlId, bool selected);
	virtual void handleSliderMove(F64 sliderId, F64 currentValue);
};
