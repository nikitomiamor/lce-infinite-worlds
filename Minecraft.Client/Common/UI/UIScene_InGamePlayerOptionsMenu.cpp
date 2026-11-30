#include "stdafx.h"
#include "UI.h"
#include "UIScene_InGamePlayerOptionsMenu.h"
#include "../../Minecraft.h"
#include "../../MultiPlayerLocalPlayer.h"
#include "../../ClientConnection.h"
#include "../../../Minecraft.World/net.minecraft.network.packet.h"
#include "../../../Minecraft.World/net.minecraft.commands.common.h"

static const int s_playerGameModeTitles[3] =
{
	IDS_GAMEMODE_SURVIVAL,
	IDS_GAMEMODE_CREATIVE,
	IDS_GAMEMODE_ADVENTURE
};

UIScene_InGamePlayerOptionsMenu::UIScene_InGamePlayerOptionsMenu(int iPad, void *_initData, UILayer *parentLayer) : UIScene(iPad, parentLayer)
{
	initialiseMovie();

	m_bShouldNavBack = false;
	m_bNeedsMultiListPopulate = true;
	m_bInitialPopulateDone = false;
	m_bPendingSliderUpdate = false;
	m_iPendingSliderValue = 0;
	m_bPendingCheatRefresh = false;

	InGamePlayerOptionsInitData *initData = static_cast<InGamePlayerOptionsInitData *>(_initData);
	m_networkSmallId = initData->networkSmallId;
	m_playerPrivileges = initData->playerPrivileges;

	INetworkPlayer *localPlayer = g_NetworkManager.GetLocalPlayerByUserIndex( m_iPad );
	INetworkPlayer *editingPlayer = g_NetworkManager.GetPlayerBySmallId(m_networkSmallId);
	m_editingSelf = (localPlayer != nullptr && localPlayer == editingPlayer);

	for (int i = 0; i < eControl_Count; ++i)
	{
		m_bChecked[i] = false;
		m_bPresent[i] = false;
	}

	m_bChecked[eControl_BuildAndMine] = !privilege(Player::ePlayerGamePrivilege_CannotMine) && !privilege(Player::ePlayerGamePrivilege_CannotBuild);
	m_bChecked[eControl_UseDoorsAndSwitches] = privilege(Player::ePlayerGamePrivilege_CanUseDoorsAndSwitches);
	m_bChecked[eControl_UseContainers] = privilege(Player::ePlayerGamePrivilege_CanUseContainers);
	m_bChecked[eControl_AttackPlayers] = !privilege(Player::ePlayerGamePrivilege_CannotAttackPlayers);
	m_bChecked[eControl_AttackAnimals] = !privilege(Player::ePlayerGamePrivilege_CannotAttackAnimals);
	m_bChecked[eControl_Op] = privilege(Player::ePlayerGamePrivilege_Op);
	if (m_editingSelf)
	{
		bool canInvisible = privilege(Player::ePlayerGamePrivilege_CanToggleInvisible);
		m_bChecked[eControl_HostInvisible] = canInvisible && privilege(Player::ePlayerGamePrivilege_Invisible) && privilege(Player::ePlayerGamePrivilege_Invulnerable);
		m_bChecked[eControl_HostFly] = privilege(Player::ePlayerGamePrivilege_CanToggleFly) && privilege(Player::ePlayerGamePrivilege_CanFly);
		m_bChecked[eControl_HostHunger] = privilege(Player::ePlayerGamePrivilege_CanToggleClassicHunger) && privilege(Player::ePlayerGamePrivilege_ClassicHunger);
	}
	else
	{
		m_bChecked[eControl_HostInvisible] = privilege(Player::ePlayerGamePrivilege_CanToggleInvisible);
		m_bChecked[eControl_HostFly] = privilege(Player::ePlayerGamePrivilege_CanToggleFly);
		m_bChecked[eControl_HostHunger] = privilege(Player::ePlayerGamePrivilege_CanToggleClassicHunger);
		m_bChecked[eControl_CheatTeleport] = privilege(Player::ePlayerGamePrivilege_CanTeleport);
	}

	m_iGameType = 0;
	if (privilege(Player::ePlayerGamePrivilege_AdventureMode)) m_iGameType = 2;
	else if (privilege(Player::ePlayerGamePrivilege_CreativeMode)) m_iGameType = 1;
	m_iStartGameType = m_iGameType;

	doHorizontalResizeCheck();

	g_NetworkManager.RegisterPlayerChangedCallback(m_iPad, &UIScene_InGamePlayerOptionsMenu::OnPlayerChanged, this);
}

wstring UIScene_InGamePlayerOptionsMenu::getMoviePath()
{
	if(app.GetLocalPlayerCount() > 1)
	{
		return L"MultilistMenuSplit";
	}
	else
	{
		return L"MultilistMenu";
	}
}

bool UIScene_InGamePlayerOptionsMenu::privilege(int priv)
{
	return Player::getPlayerGamePrivilege(m_playerPrivileges, static_cast<Player::EPlayerGamePrivileges>(priv)) != 0;
}

bool UIScene_InGamePlayerOptionsMenu::isCreative()
{
	return privilege(Player::ePlayerGamePrivilege_CreativeMode);
}

wstring UIScene_InGamePlayerOptionsMenu::gameModeLabel(int value)
{
	if (value < 0 || value > 2) value = 0;
	return app.GetString(s_playerGameModeTitles[value]);
}

void UIScene_InGamePlayerOptionsMenu::updateTooltips()
{
	ui.SetTooltips( m_iPad, IDS_TOOLTIPS_SELECT,IDS_TOOLTIPS_BACK);
}

void UIScene_InGamePlayerOptionsMenu::addCheckbox(int id, int stringId, bool enabled)
{
	m_multiList.AddNewCheckbox(app.GetString(stringId), id, m_bChecked[id]);
	if (!enabled) m_multiList.EnableItem(id, false);
	m_bPresent[id] = true;
}

void UIScene_InGamePlayerOptionsMenu::populateList()
{
	bool alreadyRegistered = false;
	for (size_t i = 0; i < m_controls.size(); ++i)
	{
		if (m_controls[i] == &m_multiList) alreadyRegistered = true;
	}
	m_multiList.setupControl(this, m_rootPath, "MultiList");
	if (!alreadyRegistered) m_controls.push_back(&m_multiList);
	m_multiList.clearList();
	m_multiList.init(eControl_MultiList);
	for (int i = 0; i < eControl_Count; ++i) m_bPresent[i] = false;

	INetworkPlayer *localPlayer = g_NetworkManager.GetLocalPlayerByUserIndex( m_iPad );
	INetworkPlayer *editingPlayer = g_NetworkManager.GetPlayerBySmallId(m_networkSmallId);
	bool trustPlayers = app.GetGameHostOption(eGameHostOption_TrustPlayers) != 0;
	bool cheats = app.GetGameHostOption(eGameHostOption_CheatsEnabled) != 0;
	int firstId = -1;

	if (editingPlayer != nullptr)
	{
		m_multiList.AddNewLabel(editingPlayer->GetDisplayName());
	}

	if (m_editingSelf)
	{
		if (cheats)
		{
			addCheckbox(eControl_HostInvisible, IDS_INVISIBLE, privilege(Player::ePlayerGamePrivilege_CanToggleInvisible));
			if (!isCreative())
			{
				addCheckbox(eControl_HostFly, IDS_CAN_FLY, privilege(Player::ePlayerGamePrivilege_CanToggleFly));
				addCheckbox(eControl_HostHunger, IDS_DISABLE_EXHAUSTION, privilege(Player::ePlayerGamePrivilege_CanToggleClassicHunger));
			}
			if (app.GetGameHostOption(eGameHostOption_Hardcore) == 0)
			{
				m_multiList.AddNewSlider(gameModeLabel(m_iGameType), eControl_GameMode, 0, 2, 1, m_iGameType);
				m_bPresent[eControl_GameMode] = true;
			}
			m_multiList.AddNewButton(app.GetString(IDS_SET_PLAYER_SPAWN), eControl_SetSpawn);
			m_bPresent[eControl_SetSpawn] = true;
			firstId = eControl_HostInvisible;
		}
	}
	else
	{
		if (!trustPlayers && editingPlayer != nullptr && !editingPlayer->IsHost())
		{
			addCheckbox(eControl_BuildAndMine, IDS_CAN_BUILD_AND_MINE);
			addCheckbox(eControl_UseDoorsAndSwitches, IDS_CAN_USE_DOORS_AND_SWITCHES);
			addCheckbox(eControl_UseContainers, IDS_CAN_OPEN_CONTAINERS);
			addCheckbox(eControl_AttackPlayers, IDS_CAN_ATTACK_PLAYERS);
			addCheckbox(eControl_AttackAnimals, IDS_CAN_ATTACK_ANIMALS);
			firstId = eControl_BuildAndMine;
		}

		if (localPlayer != nullptr && localPlayer->IsHost())
		{
			addCheckbox(eControl_Op, IDS_MODERATOR);
			if (firstId < 0) firstId = eControl_Op;
			if (cheats)
			{
				addCheckbox(eControl_HostInvisible, IDS_CAN_INVISIBLE);
				if (!isCreative())
				{
					addCheckbox(eControl_HostFly, IDS_CAN_FLY);
					addCheckbox(eControl_HostHunger, IDS_CAN_DISABLE_EXHAUSTION);
				}
				addCheckbox(eControl_CheatTeleport, IDS_ENABLE_TELEPORT);
				if (app.GetGameHostOption(eGameHostOption_Hardcore) == 0)
				{
					m_multiList.AddNewSlider(gameModeLabel(m_iGameType), eControl_GameMode, 0, 2, 1, m_iGameType);
					m_bPresent[eControl_GameMode] = true;
				}
				m_multiList.AddNewButton(app.GetString(IDS_SET_PLAYER_SPAWN), eControl_SetSpawn);
				m_bPresent[eControl_SetSpawn] = true;
			}
		}

		if (editingPlayer != nullptr && editingPlayer->IsLocal() != TRUE && editingPlayer->IsSameSystem(g_NetworkManager.GetHostPlayer()) != TRUE)
		{
			m_multiList.AddNewButton(app.GetString(IDS_KICK_PLAYER), eControl_Kick);
			m_bPresent[eControl_Kick] = true;
			if (firstId < 0) firstId = eControl_Kick;
		}
	}

	IggyName funcDoVert = registerFastName(L"DoVerticalResizeCheck");
	IggyName funcHideDesc = registerFastName(L"HideDescription");
	IggyDataValue result;
	IggyPlayerCallMethodRS(getMovie(), &result, m_rootPath, funcDoVert, 0, nullptr);
	doHorizontalResizeCheck();
	IggyPlayerCallMethodRS(getMovie(), &result, m_rootPath, funcHideDesc, 0, nullptr);

	resetCheatCheckboxes();
	if (firstId >= 0) m_multiList.HighlightItem(firstId);
}

void UIScene_InGamePlayerOptionsMenu::resetCheatCheckboxes()
{
	if (m_editingSelf || !m_bPresent[eControl_Op]) return;
	bool isModerator = m_bChecked[eControl_Op];
	const int cheatIds[4] = { eControl_HostInvisible, eControl_HostFly, eControl_HostHunger, eControl_CheatTeleport };
	for (int i = 0; i < 4; ++i)
	{
		int id = cheatIds[i];
		if (!m_bPresent[id]) continue;
		if (!isModerator && m_bChecked[id])
		{
			m_bChecked[id] = false;
			m_multiList.SetCheckboxValue(id, false);
		}
		m_multiList.EnableItem(id, isModerator);
	}
}

void UIScene_InGamePlayerOptionsMenu::handleReload()
{
	UIScene::handleReload();
	m_bNeedsMultiListPopulate = true;
}

void UIScene_InGamePlayerOptionsMenu::handleGainFocus(bool navBack)
{
	if (navBack) m_bNeedsMultiListPopulate = true;
}

void UIScene_InGamePlayerOptionsMenu::tick()
{
	if (m_bNeedsMultiListPopulate)
	{
		m_bNeedsMultiListPopulate = false;
		m_bInitialPopulateDone = false;
		populateList();
	}

	if (m_bPendingSliderUpdate)
	{
		m_bPendingSliderUpdate = false;
		m_iGameType = m_iPendingSliderValue;
		m_multiList.SetSliderValue(eControl_GameMode, m_iGameType);
		m_multiList.SetSliderLabel(eControl_GameMode, gameModeLabel(m_iGameType));
	}

	if (m_bPendingCheatRefresh)
	{
		m_bPendingCheatRefresh = false;
		resetCheatCheckboxes();
	}

	UIScene::tick();
	m_bInitialPopulateDone = true;

	if(m_bShouldNavBack)
	{
		m_bShouldNavBack = false;
		ui.NavigateBack(m_iPad);
	}
}

void UIScene_InGamePlayerOptionsMenu::handleDestroy()
{
	g_NetworkManager.UnRegisterPlayerChangedCallback(m_iPad, &UIScene_InGamePlayerOptionsMenu::OnPlayerChanged, this);
}

void UIScene_InGamePlayerOptionsMenu::sendPacket(shared_ptr<Packet> packet)
{
	Minecraft *pMinecraft = Minecraft::GetInstance();
	shared_ptr<MultiplayerLocalPlayer> player = pMinecraft->localplayers[m_iPad];
	if (player != nullptr && player->connection && packet != nullptr)
	{
		player->connection->send(packet);
	}
}

void UIScene_InGamePlayerOptionsMenu::applyAndClose()
{
	for (int id = eControl_BuildAndMine; id <= eControl_CheatTeleport; ++id)
	{
		if (m_bPresent[id]) m_bChecked[id] = m_multiList.GetCheckboxValue(id);
	}

	bool trustPlayers = app.GetGameHostOption(eGameHostOption_TrustPlayers) != 0;
	bool cheats = app.GetGameHostOption(eGameHostOption_CheatsEnabled) != 0;
	INetworkPlayer *localPlayer = g_NetworkManager.GetLocalPlayerByUserIndex( m_iPad );
	INetworkPlayer *editingPlayer = g_NetworkManager.GetPlayerBySmallId(m_networkSmallId);
	bool gameModeChanged = m_bPresent[eControl_GameMode] && m_iGameType != m_iStartGameType;

	if (m_editingSelf)
	{
		if (cheats)
		{
			if (privilege(Player::ePlayerGamePrivilege_CanToggleInvisible))
			{
				Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_Invisible, m_bChecked[eControl_HostInvisible]);
				Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_Invulnerable, m_bChecked[eControl_HostInvisible]);
			}
			if (!isCreative())
			{
				if (privilege(Player::ePlayerGamePrivilege_CanToggleFly)) Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CanFly, m_bChecked[eControl_HostFly]);
				if (privilege(Player::ePlayerGamePrivilege_CanToggleClassicHunger)) Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_ClassicHunger, m_bChecked[eControl_HostHunger]);
			}
			if (gameModeChanged)
			{
				Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CreativeMode, m_iGameType == 1);
				Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_AdventureMode, m_iGameType == 2);
			}
		}
	}
	else
	{
		if (m_bPresent[eControl_BuildAndMine] && !trustPlayers && editingPlayer != nullptr && !editingPlayer->IsHost())
		{
			Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CannotMine, !m_bChecked[eControl_BuildAndMine]);
			Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CannotBuild, !m_bChecked[eControl_BuildAndMine]);
			Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CannotAttackPlayers, !m_bChecked[eControl_AttackPlayers]);
			Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CannotAttackAnimals, !m_bChecked[eControl_AttackAnimals]);
			Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CanUseDoorsAndSwitches, m_bChecked[eControl_UseDoorsAndSwitches]);
			Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CanUseContainers, m_bChecked[eControl_UseContainers]);
		}

		if (localPlayer != nullptr && localPlayer->IsHost())
		{
			if (cheats)
			{
				Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CanToggleInvisible, m_bChecked[eControl_HostInvisible]);
				if (m_bPresent[eControl_HostFly])
				{
					Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CanToggleFly, m_bChecked[eControl_HostFly]);
					Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CanToggleClassicHunger, m_bChecked[eControl_HostHunger]);
				}
				Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_CanTeleport, m_bChecked[eControl_CheatTeleport]);

				if (gameModeChanged && editingPlayer != nullptr)
				{
					sendPacket(GameModeCommand::preparePacket(editingPlayer->GetUID(), m_iGameType));
				}
			}
			Player::setPlayerGamePrivilege(m_playerPrivileges, Player::ePlayerGamePrivilege_Op, m_bChecked[eControl_Op]);
		}
	}

	unsigned int originalPrivileges = app.GetPlayerPrivileges(m_networkSmallId);
	if (originalPrivileges != m_playerPrivileges)
	{
		sendPacket(std::make_shared<PlayerInfoPacket>(m_networkSmallId, -1, m_playerPrivileges));
	}
	navigateBack();
}

void UIScene_InGamePlayerOptionsMenu::handleInput(int iPad, int key, bool repeat, bool pressed, bool released, bool &handled)
{
	ui.AnimateKeyPress(iPad, key, repeat, pressed, released);
	switch(key)
	{
	case ACTION_MENU_CANCEL:
		if(pressed)
		{
			applyAndClose();
			handled = true;
		}
		break;
	case ACTION_MENU_OK:
#ifdef __ORBIS__
	case ACTION_MENU_TOUCHPAD_PRESS:
#endif
	case ACTION_MENU_UP:
	case ACTION_MENU_DOWN:
	case ACTION_MENU_LEFT:
	case ACTION_MENU_RIGHT:
	case ACTION_MENU_PAGEUP:
	case ACTION_MENU_PAGEDOWN:
		sendInputToMovie(key, repeat, pressed, released);
		break;
	}
}

void UIScene_InGamePlayerOptionsMenu::handlePress(F64 controlId, F64 childId)
{
	ui.PlayUISFX(eSFX_Press);
	switch(static_cast<int>(childId))
	{
	case eControl_Kick:
		{
			BYTE *smallId = new BYTE();
			*smallId = m_networkSmallId;
			UINT uiIDA[2];
			uiIDA[0]=IDS_CONFIRM_OK;
			uiIDA[1]=IDS_CONFIRM_CANCEL;

			ui.RequestAlertMessage(IDS_UNLOCK_KICK_PLAYER_TITLE, IDS_UNLOCK_KICK_PLAYER, uiIDA, 2, m_iPad,&UIScene_InGamePlayerOptionsMenu::KickPlayerReturned,smallId);
		}
		break;
	case eControl_SetSpawn:
		{
			INetworkPlayer *editingPlayer = g_NetworkManager.GetPlayerBySmallId(m_networkSmallId);
			if (editingPlayer != nullptr)
			{
				sendPacket(SetSpawnpointCommand::preparePacket(editingPlayer->GetUID()));
			}
		}
		break;
	};
}

void UIScene_InGamePlayerOptionsMenu::handleSliderMove(F64 sliderId, F64 currentValue)
{
	int id = static_cast<int>(sliderId);
	int value = static_cast<int>(currentValue);
	m_multiList.handleSliderMove(id, value);
	if (id == eControl_GameMode)
	{
		int prevValue = m_bPendingSliderUpdate ? m_iPendingSliderValue : m_iGameType;
		if (value != prevValue)
		{
			if (m_bInitialPopulateDone) ui.PlayUISFX(eSFX_Scroll);
			m_bPendingSliderUpdate = true;
			m_iPendingSliderValue = value;
		}
	}
}

void UIScene_InGamePlayerOptionsMenu::handleCheckboxToggled(F64 controlId, bool selected)
{
	if (m_bInitialPopulateDone) ui.PlayUISFX(eSFX_Press);
	int id = static_cast<int>(controlId);
	if (id > eControl_MultiList && id < eControl_Count)
	{
		m_bChecked[id] = selected;
		if (id == eControl_Op) m_bPendingCheatRefresh = true;
	}
}

int UIScene_InGamePlayerOptionsMenu::KickPlayerReturned(void *pParam,int iPad,C4JStorage::EMessageResult result)
{
	BYTE smallId = *static_cast<BYTE *>(pParam);
	delete pParam;

	if(result==C4JStorage::EMessage_ResultAccept)
	{
		Minecraft *pMinecraft = Minecraft::GetInstance();
		shared_ptr<MultiplayerLocalPlayer> localPlayer = pMinecraft->localplayers[iPad];
		if(localPlayer->connection)
		{
			localPlayer->connection->send(std::make_shared<KickPlayerPacket>(smallId));
		}
	}

	return 0;
}

void UIScene_InGamePlayerOptionsMenu::OnPlayerChanged(void *callbackParam, INetworkPlayer *pPlayer, bool leaving)
{
	app.DebugPrintf("UIScene_InGamePlayerOptionsMenu::OnPlayerChanged");
	UIScene_InGamePlayerOptionsMenu *scene = static_cast<UIScene_InGamePlayerOptionsMenu *>(callbackParam);

	UIScene_InGameInfoMenu *infoScene = static_cast<UIScene_InGameInfoMenu *>(scene->getBackScene());
	if(infoScene != nullptr) UIScene_InGameInfoMenu::OnPlayerChanged(infoScene,pPlayer,leaving);

	if(leaving && pPlayer != nullptr && pPlayer->GetSmallId() == scene->m_networkSmallId)
	{
		scene->m_bShouldNavBack = true;
	}
}
