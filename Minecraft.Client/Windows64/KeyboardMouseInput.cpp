#include "stdafx.h"

#ifdef _WINDOWS64

#include "KeyboardMouseInput.h"
#include <cmath>

KeyboardMouseInput g_KBMInput;

extern HWND g_hWnd;

// Forward declaration
static void ClipCursorToWindow(HWND hWnd);

static bool IsModifierKeyDown(const bool* keyState, int vkCode)
{
	switch (vkCode)
	{
	case VK_SHIFT:
		return keyState[VK_LSHIFT] || keyState[VK_RSHIFT];
	case VK_CONTROL:
		return keyState[VK_LCONTROL] || keyState[VK_RCONTROL];
	case VK_MENU:
		return keyState[VK_LMENU] || keyState[VK_RMENU];
	default:
		return false;
	}
}

void KeyboardMouseInput::Init()
{
	memset(m_keyDown, 0, sizeof(m_keyDown));
	memset(m_keyDownPrev, 0, sizeof(m_keyDownPrev));
	memset(m_keyPressedAccum, 0, sizeof(m_keyPressedAccum));
	memset(m_keyReleasedAccum, 0, sizeof(m_keyReleasedAccum));
	memset(m_keyPressed, 0, sizeof(m_keyPressed));
	memset(m_keyReleased, 0, sizeof(m_keyReleased));
	memset(m_mouseButtonDown, 0, sizeof(m_mouseButtonDown));
	memset(m_mouseButtonDownPrev, 0, sizeof(m_mouseButtonDownPrev));
	memset(m_mouseBtnPressedAccum, 0, sizeof(m_mouseBtnPressedAccum));
	memset(m_mouseBtnReleasedAccum, 0, sizeof(m_mouseBtnReleasedAccum));
	memset(m_mouseBtnPressed, 0, sizeof(m_mouseBtnPressed));
	memset(m_mouseBtnReleased, 0, sizeof(m_mouseBtnReleased));
	m_mouseX = 0;
	m_mouseY = 0;
	m_mouseDeltaX = 0;
	m_mouseDeltaY = 0;
	m_mouseDeltaAccumX = 0;
	m_mouseDeltaAccumY = 0;
	m_mouseWheelAccum = 0;
	m_mouseWheelConsumed = false;
	m_mouseGrabbed = false;
	m_cursorHiddenForUI = false;
	m_windowFocused = true;
	m_hasInput = false;
	m_kbmActive = true;
	m_screenWantsCursorHidden = false;
	m_charBufferHead = 0;
	m_charBufferTail = 0;
	m_bindCapture = false;
	ResetBinds();
	LoadBinds();

	RAWINPUTDEVICE rid;
	rid.usUsagePage = 0x01; // HID_USAGE_PAGE_GENERIC
	rid.usUsage = 0x02;     // HID_USAGE_GENERIC_MOUSE
	rid.dwFlags = 0;
	rid.hwndTarget = g_hWnd;
	RegisterRawInputDevices(&rid, 1, sizeof(rid));
}

void KeyboardMouseInput::ClearAllState()
{
	memset(m_keyDown, 0, sizeof(m_keyDown));
	memset(m_keyDownPrev, 0, sizeof(m_keyDownPrev));
	memset(m_keyPressedAccum, 0, sizeof(m_keyPressedAccum));
	memset(m_keyReleasedAccum, 0, sizeof(m_keyReleasedAccum));
	memset(m_keyPressed, 0, sizeof(m_keyPressed));
	memset(m_keyReleased, 0, sizeof(m_keyReleased));
	memset(m_mouseButtonDown, 0, sizeof(m_mouseButtonDown));
	memset(m_mouseButtonDownPrev, 0, sizeof(m_mouseButtonDownPrev));
	memset(m_mouseBtnPressedAccum, 0, sizeof(m_mouseBtnPressedAccum));
	memset(m_mouseBtnReleasedAccum, 0, sizeof(m_mouseBtnReleasedAccum));
	memset(m_mouseBtnPressed, 0, sizeof(m_mouseBtnPressed));
	memset(m_mouseBtnReleased, 0, sizeof(m_mouseBtnReleased));
	m_mouseDeltaX = 0;
	m_mouseDeltaY = 0;
	m_mouseDeltaAccumX = 0;
	m_mouseDeltaAccumY = 0;
	m_mouseWheelAccum = 0;
	m_mouseWheelConsumed = false;
}

void KeyboardMouseInput::Tick()
{
	memcpy(m_keyDownPrev, m_keyDown, sizeof(m_keyDown));
	memcpy(m_mouseButtonDownPrev, m_mouseButtonDown, sizeof(m_mouseButtonDown));

	memcpy(m_keyPressed, m_keyPressedAccum, sizeof(m_keyPressedAccum));
	memcpy(m_keyReleased, m_keyReleasedAccum, sizeof(m_keyReleasedAccum));
	memset(m_keyPressedAccum, 0, sizeof(m_keyPressedAccum));
	memset(m_keyReleasedAccum, 0, sizeof(m_keyReleasedAccum));

	memcpy(m_mouseBtnPressed, m_mouseBtnPressedAccum, sizeof(m_mouseBtnPressedAccum));
	memcpy(m_mouseBtnReleased, m_mouseBtnReleasedAccum, sizeof(m_mouseBtnReleasedAccum));
	memset(m_mouseBtnPressedAccum, 0, sizeof(m_mouseBtnPressedAccum));
	memset(m_mouseBtnReleasedAccum, 0, sizeof(m_mouseBtnReleasedAccum));

	m_mouseDeltaX = m_mouseDeltaAccumX;
	m_mouseDeltaY = m_mouseDeltaAccumY;
	m_mouseDeltaAccumX = 0;
	m_mouseDeltaAccumY = 0;
	m_mouseWheelConsumed = false;

	m_hasInput = (m_mouseDeltaX != 0 || m_mouseDeltaY != 0 || m_mouseWheelAccum != 0);
	if (!m_hasInput)
	{
		for (int i = 0; i < MAX_KEYS; i++)
		{
			if (m_keyDown[i]) { m_hasInput = true; break; }
		}
	}
	if (!m_hasInput)
	{
		for (int i = 0; i < MAX_MOUSE_BUTTONS; i++)
		{
			if (m_mouseButtonDown[i]) { m_hasInput = true; break; }
		}
	}

	if ((m_mouseGrabbed || m_cursorHiddenForUI) && m_windowFocused && g_hWnd)
	{
		RECT rc;
		GetClientRect(g_hWnd, &rc);
		POINT center;
		center.x = (rc.right - rc.left) / 2;
		center.y = (rc.bottom - rc.top) / 2;
		ClientToScreen(g_hWnd, &center);
		SetCursorPos(center.x, center.y);
	}
}

void KeyboardMouseInput::OnKeyDown(int vkCode)
{
	if (vkCode >= 0 && vkCode < MAX_KEYS)
	{
		if (!m_keyDown[vkCode])
			m_keyPressedAccum[vkCode] = true;
		m_keyDown[vkCode] = true;
	}
}

void KeyboardMouseInput::OnKeyUp(int vkCode)
{
	if (vkCode >= 0 && vkCode < MAX_KEYS)
	{
		if (m_keyDown[vkCode])
			m_keyReleasedAccum[vkCode] = true;
		m_keyDown[vkCode] = false;
	}
}

void KeyboardMouseInput::OnMouseButtonDown(int button)
{
	if (button >= 0 && button < MAX_MOUSE_BUTTONS)
	{
		if (!m_mouseButtonDown[button])
			m_mouseBtnPressedAccum[button] = true;
		m_mouseButtonDown[button] = true;
	}
}

void KeyboardMouseInput::OnMouseButtonUp(int button)
{
	if (button >= 0 && button < MAX_MOUSE_BUTTONS)
	{
		if (m_mouseButtonDown[button])
			m_mouseBtnReleasedAccum[button] = true;
		m_mouseButtonDown[button] = false;
	}
}

void KeyboardMouseInput::OnMouseMove(int x, int y)
{
	m_mouseX = x;
	m_mouseY = y;
}

void KeyboardMouseInput::OnMouseWheel(int delta)
{
	// Normalize from raw Windows delta (multiples of WHEEL_DELTA=120) to discrete notch counts
	m_mouseWheelAccum += delta / WHEEL_DELTA;
}

int KeyboardMouseInput::GetMouseWheel()
{
	int val = m_mouseWheelAccum;
	if (val != 0)
		m_mouseWheelConsumed = true;
	m_mouseWheelAccum = 0;
	return val;
}

void KeyboardMouseInput::OnRawMouseDelta(int dx, int dy)
{
	m_mouseDeltaAccumX += dx;
	m_mouseDeltaAccumY += dy;
}

static int MouseButtonForVk(int vkCode)
{
	if (vkCode == VK_LBUTTON) return KeyboardMouseInput::MOUSE_LEFT;
	if (vkCode == VK_RBUTTON) return KeyboardMouseInput::MOUSE_RIGHT;
	if (vkCode == VK_MBUTTON) return KeyboardMouseInput::MOUSE_MIDDLE;
	return -1;
}

bool KeyboardMouseInput::IsKeyDown(int vkCode) const
{
	if (MouseButtonForVk(vkCode) >= 0)
		return IsMouseButtonDown(MouseButtonForVk(vkCode));
	if (vkCode == VK_SHIFT || vkCode == VK_CONTROL || vkCode == VK_MENU)
		return IsModifierKeyDown(m_keyDown, vkCode);

	if (vkCode >= 0 && vkCode < MAX_KEYS)
		return m_keyDown[vkCode];
	return false;
}

bool KeyboardMouseInput::IsKeyPressed(int vkCode) const
{
	if (MouseButtonForVk(vkCode) >= 0)
		return IsMouseButtonPressed(MouseButtonForVk(vkCode));
	if (vkCode == VK_SHIFT || vkCode == VK_CONTROL || vkCode == VK_MENU)
		return IsModifierKeyDown(m_keyPressed, vkCode);

	if (vkCode >= 0 && vkCode < MAX_KEYS)
		return m_keyPressed[vkCode];
	return false;
}

bool KeyboardMouseInput::IsKeyReleased(int vkCode) const
{
	if (MouseButtonForVk(vkCode) >= 0)
		return IsMouseButtonReleased(MouseButtonForVk(vkCode));
	if (vkCode == VK_SHIFT || vkCode == VK_CONTROL || vkCode == VK_MENU)
		return IsModifierKeyDown(m_keyReleased, vkCode);

	if (vkCode >= 0 && vkCode < MAX_KEYS)
		return m_keyReleased[vkCode];
	return false;
}

int KeyboardMouseInput::GetPressedKey() const
{
	for (int i = 0; i < MAX_KEYS; ++i)
		if (m_keyPressed[i]) return i;
	if (m_mouseBtnPressed[MOUSE_MIDDLE]) return VK_MBUTTON;
	if (m_mouseBtnPressed[MOUSE_RIGHT]) return VK_RBUTTON;
	return 0;
}

bool KeyboardMouseInput::IsMouseButtonDown(int button) const
{
	if (button >= 0 && button < MAX_MOUSE_BUTTONS)
		return m_mouseButtonDown[button];
	return false;
}

bool KeyboardMouseInput::IsMouseButtonPressed(int button) const
{
	if (button >= 0 && button < MAX_MOUSE_BUTTONS)
		return m_mouseBtnPressed[button];
	return false;
}

bool KeyboardMouseInput::IsMouseButtonReleased(int button) const
{
	if (button >= 0 && button < MAX_MOUSE_BUTTONS)
		return m_mouseBtnReleased[button];
	return false;
}

void KeyboardMouseInput::ConsumeMouseDelta(float &dx, float &dy)
{
	dx = static_cast<float>(m_mouseDeltaAccumX);
	dy = static_cast<float>(m_mouseDeltaAccumY);
	m_mouseDeltaAccumX = 0;
	m_mouseDeltaAccumY = 0;
}

void KeyboardMouseInput::SetMouseGrabbed(bool grabbed)
{
	if (m_mouseGrabbed == grabbed)
		return;

	m_mouseGrabbed = grabbed;
	if (grabbed && g_hWnd)
	{
		while (ShowCursor(FALSE) >= 0) {}
		ClipCursorToWindow(g_hWnd);

		RECT rc;
		GetClientRect(g_hWnd, &rc);
		POINT center;
		center.x = (rc.right - rc.left) / 2;
		center.y = (rc.bottom - rc.top) / 2;
		ClientToScreen(g_hWnd, &center);
		SetCursorPos(center.x, center.y);

		m_mouseDeltaAccumX = 0;
		m_mouseDeltaAccumY = 0;
	}
	else if (!grabbed && !m_cursorHiddenForUI && g_hWnd)
	{
		while (ShowCursor(TRUE) < 0) {}
		ClipCursor(nullptr);
	}
}

void KeyboardMouseInput::SetCursorHiddenForUI(bool hidden)
{
	if (m_cursorHiddenForUI == hidden)
		return;

	m_cursorHiddenForUI = hidden;
	if (hidden && g_hWnd)
	{
		while (ShowCursor(FALSE) >= 0) {}
		ClipCursorToWindow(g_hWnd);

		RECT rc;
		GetClientRect(g_hWnd, &rc);
		POINT center;
		center.x = (rc.right - rc.left) / 2;
		center.y = (rc.bottom - rc.top) / 2;
		ClientToScreen(g_hWnd, &center);
		SetCursorPos(center.x, center.y);

		m_mouseDeltaAccumX = 0;
		m_mouseDeltaAccumY = 0;
	}
	else if (!hidden && !m_mouseGrabbed && g_hWnd)
	{
		while (ShowCursor(TRUE) < 0) {}
		ClipCursor(nullptr);
	}
}

static void ClipCursorToWindow(HWND hWnd)
{
	if (!hWnd) return;
	RECT rc;
	GetClientRect(hWnd, &rc);
	POINT topLeft = { rc.left, rc.top };
	POINT bottomRight = { rc.right, rc.bottom };
	ClientToScreen(hWnd, &topLeft);
	ClientToScreen(hWnd, &bottomRight);
	RECT clipRect = { topLeft.x, topLeft.y, bottomRight.x, bottomRight.y };
	ClipCursor(&clipRect);
}

void KeyboardMouseInput::SetWindowFocused(bool focused)
{
	m_windowFocused = focused;
	if (focused)
	{
		if (m_mouseGrabbed || m_cursorHiddenForUI)
		{
			while (ShowCursor(FALSE) >= 0) {}
			ClipCursorToWindow(g_hWnd);
		}
		else
		{
			while (ShowCursor(TRUE) < 0) {}
			ClipCursor(nullptr);
		}
	}
	else
	{
		while (ShowCursor(TRUE) < 0) {}
		ClipCursor(nullptr);
	}
}

float KeyboardMouseInput::GetMoveX() const
{
	float x = 0.0f;
	if (IsBindDown(KB_LEFT))  x += 1.0f;
	if (IsBindDown(KB_RIGHT)) x -= 1.0f;
	return x;
}

float KeyboardMouseInput::GetMoveY() const
{
	float y = 0.0f;
	if (IsBindDown(KB_FORWARD))  y += 1.0f;
	if (IsBindDown(KB_BACKWARD)) y -= 1.0f;
	return y;
}

static const int s_defaultBinds[KeyboardMouseInput::KB_COUNT] =
{
	'W', 'S', 'A', 'D',
	VK_SPACE, VK_LSHIFT, VK_CONTROL,
	'E', 'Q', 'C', 'R', 'T',
	VK_F5, VK_MBUTTON,
	'1', '2', '3', '4', '5', '6', '7', '8', '9',
	VK_F1, VK_F2, VK_F3, VK_F11,
};

static const char* s_bindIds[KeyboardMouseInput::KB_COUNT] =
{
	"forward", "back", "left", "right",
	"jump", "sneak", "sprint",
	"inventory", "drop", "crafting", "crafting_alt", "chat",
	"perspective", "pick_block",
	"hotbar1", "hotbar2", "hotbar3", "hotbar4", "hotbar5", "hotbar6", "hotbar7", "hotbar8", "hotbar9",
	"toggle_hud", "screenshot", "debug_info", "fullscreen",
};

int KeyboardMouseInput::GetDefaultBind(int bind)
{
	return (bind >= 0 && bind < KB_COUNT) ? s_defaultBinds[bind] : 0;
}

const char* KeyboardMouseInput::GetBindId(int bind)
{
	return (bind >= 0 && bind < KB_COUNT) ? s_bindIds[bind] : "";
}

void KeyboardMouseInput::SetBind(int bind, int vkCode)
{
	if (bind < 0 || bind >= KB_COUNT || vkCode < 0 || vkCode >= MAX_KEYS)
		return;
	if (vkCode == VK_LCONTROL || vkCode == VK_RCONTROL) vkCode = VK_CONTROL;
	else if (vkCode == VK_LMENU || vkCode == VK_RMENU) vkCode = VK_MENU;
	m_binds[bind] = vkCode;
}

void KeyboardMouseInput::ResetBinds()
{
	for (int i = 0; i < KB_COUNT; ++i)
		m_binds[i] = s_defaultBinds[i];
}

static void GetBindsPath(char* out, size_t outLen)
{
	char exePath[MAX_PATH] = {};
	GetModuleFileNameA(nullptr, exePath, MAX_PATH);
	char* lastSlash = strrchr(exePath, '\\');
	if (lastSlash)
		*(lastSlash + 1) = '\0';
	_snprintf_s(out, outLen, _TRUNCATE, "%skeybinds.txt", exePath);
}

void KeyboardMouseInput::LoadBinds()
{
	char path[MAX_PATH] = {};
	GetBindsPath(path, sizeof(path));
	FILE* f = nullptr;
	if (fopen_s(&f, path, "r") != 0 || !f)
		return;
	char line[128];
	while (fgets(line, sizeof(line), f))
	{
		char* eq = strchr(line, '=');
		if (!eq)
			continue;
		*eq = '\0';
		int vk = atoi(eq + 1);
		for (int i = 0; i < KB_COUNT; ++i)
		{
			if (strcmp(line, s_bindIds[i]) == 0)
			{
				if (vk > 0 && vk < MAX_KEYS)
					m_binds[i] = vk;
				break;
			}
		}
	}
	fclose(f);
}

void KeyboardMouseInput::SaveBinds() const
{
	char path[MAX_PATH] = {};
	GetBindsPath(path, sizeof(path));
	FILE* f = nullptr;
	if (fopen_s(&f, path, "w") != 0 || !f)
		return;
	for (int i = 0; i < KB_COUNT; ++i)
		fprintf(f, "%s=%d\n", s_bindIds[i], m_binds[i]);
	fclose(f);
}

const wchar_t* KeyboardMouseInput::GetKeyIconName(int vkCode, bool* wide)
{
	static const wchar_t* s_letters[26] =
	{
		L"Key_A", L"Key_B", L"Key_C", L"Key_D", L"Key_E", L"Key_F", L"Key_G", L"Key_H", L"Key_I",
		L"Key_J", L"Key_K", L"Key_L", L"Key_M", L"Key_N", L"Key_O", L"Key_P", L"Key_Q", L"Key_R",
		L"Key_S", L"Key_T", L"Key_U", L"Key_V", L"Key_W", L"Key_X", L"Key_Y", L"Key_Z",
	};
	static const wchar_t* s_digits[10] =
	{
		L"Key_0", L"Key_1", L"Key_2", L"Key_3", L"Key_4", L"Key_5", L"Key_6", L"Key_7", L"Key_8", L"Key_9",
	};
	static const wchar_t* s_functions[12] =
	{
		L"Key_F1", L"Key_F2", L"Key_F3", L"Key_F4", L"Key_F5", L"Key_F6",
		L"Key_F7", L"Key_F8", L"Key_F9", L"Key_F10", L"Key_F11", L"Key_F12",
	};

	if (wide)
		*wide = false;

	if (vkCode >= 'A' && vkCode <= 'Z')
		return s_letters[vkCode - 'A'];
	if (vkCode >= '0' && vkCode <= '9')
		return s_digits[vkCode - '0'];
	if (vkCode >= VK_F1 && vkCode <= VK_F12)
		return s_functions[vkCode - VK_F1];

	const wchar_t* wideName = nullptr;
	switch (vkCode)
	{
	case VK_UP: return L"Key_UP";
	case VK_DOWN: return L"Key_DOWN";
	case VK_LEFT: return L"Key_LEFT";
	case VK_RIGHT: return L"Key_RIGHT";
	case VK_OEM_1: return L"Key_Semicolon";
	case VK_OEM_PLUS: return L"Key_Equals";
	case VK_OEM_COMMA: return L"Key_Comma";
	case VK_OEM_MINUS: return L"Key_Minus";
	case VK_OEM_PERIOD: return L"Key_Period";
	case VK_OEM_3: return L"Key_Grave";
	case VK_OEM_4: return L"Key_LBracket";
	case VK_OEM_6: return L"Key_RBracket";
	case VK_OEM_5: return L"Key_Backslash";
	case VK_OEM_7: return L"Key_Apostrophe";
	case VK_SPACE: wideName = L"Key_Space"; break;
	case VK_RETURN: wideName = L"Key_Enter"; break;
	case VK_ESCAPE: wideName = L"Key_Esc"; break;
	case VK_TAB: wideName = L"Key_Tab"; break;
	case VK_BACK: wideName = L"Key_Backspace"; break;
	case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: wideName = L"Key_Shift"; break;
	case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: wideName = L"Key_Ctrl"; break;
	}
	if (wideName && wide)
		*wide = true;
	return wideName;
}

void KeyboardMouseInput::GetKeyName(int vkCode, wchar_t* out, int outLen)
{
	if (!out || outLen <= 0)
		return;
	out[0] = L'\0';
	switch (vkCode)
	{
	case 0: wcsncpy_s(out, outLen, L"None", _TRUNCATE); return;
	case VK_LBUTTON: wcsncpy_s(out, outLen, L"Left Mouse", _TRUNCATE); return;
	case VK_RBUTTON: wcsncpy_s(out, outLen, L"Right Mouse", _TRUNCATE); return;
	case VK_MBUTTON: wcsncpy_s(out, outLen, L"Middle Mouse", _TRUNCATE); return;
	case VK_CONTROL: wcsncpy_s(out, outLen, L"Ctrl", _TRUNCATE); return;
	case VK_MENU: wcsncpy_s(out, outLen, L"Alt", _TRUNCATE); return;
	case VK_SHIFT: wcsncpy_s(out, outLen, L"Shift", _TRUNCATE); return;
	case VK_LSHIFT: wcsncpy_s(out, outLen, L"Left Shift", _TRUNCATE); return;
	case VK_RSHIFT: wcsncpy_s(out, outLen, L"Right Shift", _TRUNCATE); return;
	}
	UINT scan = MapVirtualKeyW(vkCode, MAPVK_VK_TO_VSC);
	switch (vkCode)
	{
	case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN:
	case VK_PRIOR: case VK_NEXT: case VK_END: case VK_HOME:
	case VK_INSERT: case VK_DELETE: case VK_DIVIDE: case VK_NUMLOCK:
		scan |= 0x100;
		break;
	}
	if (scan == 0 || GetKeyNameTextW(static_cast<LONG>(scan << 16), out, outLen) == 0)
		_snwprintf_s(out, outLen, _TRUNCATE, L"Key %d", vkCode);
}

float KeyboardMouseInput::GetLookX(float sensitivity) const
{
	return static_cast<float>(m_mouseDeltaX) * sensitivity;
}

float KeyboardMouseInput::GetLookY(float sensitivity) const
{
	return static_cast<float>(-m_mouseDeltaY) * sensitivity;
}

void KeyboardMouseInput::SetCursorIcon(LPCWSTR cursorName) 
{
	HCURSOR hCursor = LoadCursorW(nullptr, cursorName);
	if (hCursor)
	{
		SetCursor(hCursor);

		if (g_hWnd)
		{
			SetClassLongPtrW(g_hWnd, GCLP_HCURSOR, (LONG_PTR)hCursor);
		}
	}
}

void KeyboardMouseInput::OnChar(wchar_t c)
{
	int next = (m_charBufferHead + 1) % CHAR_BUFFER_SIZE;
	if (next != m_charBufferTail)
	{
		m_charBuffer[m_charBufferHead] = c;
		m_charBufferHead = next;
	}
}

bool KeyboardMouseInput::ConsumeChar(wchar_t &outChar)
{
	if (m_charBufferTail == m_charBufferHead)
		return false;
	outChar = m_charBuffer[m_charBufferTail];
	m_charBufferTail = (m_charBufferTail + 1) % CHAR_BUFFER_SIZE;
	return true;
}

void KeyboardMouseInput::ClearCharBuffer()
{
	m_charBufferHead = 0;
	m_charBufferTail = 0;
}

#endif // _WINDOWS64
