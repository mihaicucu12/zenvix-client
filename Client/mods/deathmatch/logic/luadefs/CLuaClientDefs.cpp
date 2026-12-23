/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        mods/deathmatch/logic/luadefs/CLuaClientDefs.cpp
 *  PURPOSE:     Lua client definitions class
 *
 *  Multi Theft Auto is available from https://multitheftauto.com/
 *
 *****************************************************************************/

#include "StdInc.h"
#include "CLuaClientDefs.h"
#include "lua/CLuaFunctionParser.h"

void CLuaClientDefs::LoadFunctions()
{
    constexpr static const std::pair<const char*, lua_CFunction> functions[]{{"setTransferBoxVisible", ArgumentParser<SetTransferBoxVisible>},
                                                                             {"isTransferBoxVisible", ArgumentParser<IsTransferBoxVisible>},
                                                                             {"isTransferBoxAlwaysVisible", ArgumentParser<IsTransferBoxAlwaysVisible>},
                                                                             {"showChat", ArgumentParserWarn<false, ShowChat>},
                                                                             {"isChatVisible", ArgumentParserWarn<false, IsChatVisible>},
                                                                             {"isChatInputBlocked", ArgumentParser<IsChatInputBlocked>},
                                                                             {"clearDebugBox", ArgumentParser<ClearDebug>},
                                                                             {"isMTAWindowFocused", ArgumentParser<IsMTAWindowFocused>},
                                                                             {"isCapsLockEnabled", ArgumentParser<IsCapsLockEnabled>},
                                                                             {"zenvixGetSettings", ArgumentParser<ZenvixGetSettings>},
                                                                             {"zenvixSetSetting", ArgumentParser<ZenvixSetSetting>},
                                                                             {"zenvixSaveSettings", ArgumentParser<ZenvixSaveSettings>},
                                                                             {"zenvixBindControl", ArgumentParser<ZenvixBindControl>},
                                                                             {"zenvixQuit", ArgumentParser<ZenvixQuit>}};

    for (const auto& [name, func] : functions)
        CLuaCFunctions::AddFunction(name, func);
}

bool CLuaClientDefs::SetTransferBoxVisible(bool visible)
{
    return g_pClientGame->GetTransferBox()->SetClientVisibility(visible);
}

bool CLuaClientDefs::IsTransferBoxVisible()
{
    return g_pClientGame->GetTransferBox()->IsVisible();
}

bool CLuaClientDefs::IsTransferBoxAlwaysVisible()
{
    return g_pClientGame->GetTransferBox()->IsAlwaysVisible();
}

bool CLuaClientDefs::ShowChat(bool bVisible, std::optional<bool> optInputBlocked)
{
    // Keep old behaviour: input is blocked when chat is hidden
    bool bInputBlocked = !bVisible;
    if (optInputBlocked.has_value())
        bInputBlocked = optInputBlocked.value();

    g_pCore->SetChatVisible(bVisible, bInputBlocked);
    return true;
}

bool CLuaClientDefs::IsChatVisible()
{
    return g_pCore->IsChatVisible();
}

bool CLuaClientDefs::IsChatInputBlocked()
{
    return g_pCore->IsChatInputBlocked();
}

bool CLuaClientDefs::ClearDebug()
{
    g_pCore->DebugClear();
    return true;
}

bool CLuaClientDefs::IsMTAWindowFocused()
{
    return m_pClientGame->IsWindowFocused();
}

bool CLuaClientDefs::IsCapsLockEnabled()
{
    return ((::GetKeyState(VK_CAPITAL) & 0x0001) != 0);
}

// Zenvix: meniul de pauza al serverului schimba setarile clientului, tastele si inchide jocul
std::string CLuaClientDefs::ZenvixGetSettings()
{
    return g_pCore->ZenvixGetSettings();
}

int CLuaClientDefs::ZenvixSetSetting(std::string key, std::string value)
{
    return g_pCore->ZenvixSetSetting(key, value);
}

bool CLuaClientDefs::ZenvixSaveSettings()
{
    g_pCore->ZenvixSaveSettings();
    return true;
}

bool CLuaClientDefs::ZenvixBindControl(std::string control, std::string key)
{
    CKeyBindsInterface*  binds = g_pCore->GetKeyBinds();
    SBindableGTAControl* bindable = binds->GetBindableFromControl(control.c_str());
    if (!bindable || !binds->GetBindableFromKey(key.c_str()))
        return false;

    // scoatem tastele vechi ale comenzii, apoi o punem pe cea noua
    std::list<CGTAControlBind*> old;
    std::vector<std::string>    keys;
    binds->GetBoundControls(bindable, old);
    for (CGTAControlBind* bind : old)
        keys.emplace_back(bind->boundKey->szKey);
    for (const std::string& k : keys)
        binds->RemoveGTAControl(k.c_str(), bindable->szControl);
    return binds->AddGTAControl(key.c_str(), bindable->szControl);
}

bool CLuaClientDefs::ZenvixQuit()
{
    g_pCore->Quit(false);
    return true;
}
