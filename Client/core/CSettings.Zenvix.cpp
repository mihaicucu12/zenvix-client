/*****************************************************************************
 *
 *  Zenvix: setarile clientului citite / schimbate din meniul de pauza al serverului
 *  (functiile Lua zenvixGetSettings, zenvixSetSetting, zenvixSaveSettings, zenvixBindControl, zenvixQuit)
 *
 *****************************************************************************/

#include "StdInc.h"
#include <algorithm>
#include <game/CGame.h>
#include <game/CSettings.h>
#include <game/CControllerConfigManager.h>

extern CCore* g_pCore;

namespace
{
    float Clamp01(float f) { return std::max(0.0f, std::min(1.0f, f)); }

    struct ZxMode
    {
        int id, w, h;
    };

    std::vector<ZxMode> ListModes(CGameSettings* gs)
    {
        std::vector<ZxMode> list;
        const int           count = static_cast<int>(gs->GetNumVideoModes());
        for (int i = 0; i < count; ++i)
        {
            VideoMode info;
            if (!gs->GetVideoModeInfo(&info, i))
                continue;
            if (info.width < 800 || info.height < 600 || info.depth != 32 || !(info.flags & rwVIDEOMODEEXCLUSIVE))
                continue;
            if (gs->IsUnsafeResolution(info.width, info.height))
                continue;
            bool dup = false;
            for (const auto& m : list)
                dup = dup || (m.w == info.width && m.h == info.height);
            if (!dup)
                list.push_back({i, info.width, info.height});
        }
        std::sort(list.begin(), list.end(), [](const ZxMode& a, const ZxMode& b) { return a.w != b.w ? a.w < b.w : a.h < b.h; });
        return list;
    }
}

std::string CSettings::ZenvixGet()
{
    CGameSettings* gs = CCore::GetSingleton().GetGame()->GetSettings();
    int            mode, style;
    bool           windowed, fsMinimize;
    GetVideoModeManager()->GetNextVideoMode(mode, windowed, fsMinimize, style);

    SString res;
    int     w = 0, h = 0;
    for (const auto& m : ListModes(gs))
        res += SString("%s\"%dx%d\"", res.empty() ? "" : ",", m.w, m.h);
    VideoMode cur;
    if (gs->GetVideoModeInfo(&cur, mode))
    {
        w = cur.width;
        h = cur.height;
    }

    auto b = [](const char* name) { return CVARS_GET_VALUE<bool>(name) ? "true" : "false"; };
    auto f = [](const char* name) { return CVARS_GET_VALUE<float>(name); };

    SString out("{\"brightness\":%.3f,\"drawdist\":%.3f,\"fx\":%d,\"aa\":%d,\"mip\":%s,\"aniso\":%d,\"anisoMax\":%d,\"fov\":%d,", gs->GetBrightness() / 384.0f,
                Clamp01((gs->GetDrawDistance() - 0.925f) / 0.875f), static_cast<int>(gs->GetFXQuality()), static_cast<int>(gs->GetAntiAliasing()),
                gs->IsMipMappingEnabled() ? "true" : "false", CVARS_GET_VALUE<int>("anisotropic"), m_iMaxAnisotropic, CVARS_GET_VALUE<int>("fov"));
    out += SString("\"res\":\"%dx%d\",\"resList\":[%s],\"winmode\":\"%s\",\"vsync\":%s,\"shadows\":%s,\"pedshadows\":%s,\"grass\":%s,\"blur\":%s,\"heat\":%s,", w, h,
                   res.c_str(), windowed ? "window" : (style == FULLSCREEN_STANDARD ? "full" : "borderless"), b("vsync"), b("volumetric_shadows"),
                   b("dynamic_ped_shadows"), b("grass"), b("blur"), b("heat_haze"));
    std::string look, sky;
    CVARS_GET("zenvix_look", look);
    CVARS_GET("zenvix_sky", sky);
    for (char& c : look)
        if (!isalnum(static_cast<unsigned char>(c)))
            c = '_';
    out += SString("\"look\":\"%s\",\"sky\":\"%s\",", look.c_str(), sky == "1" ? "1" : (sky == "0" ? "0" : ""));
    out += SString("\"hdveh\":%s,\"hdped\":%s,", b("high_detail_vehicles"), b("high_detail_peds"));
    out += SString("\"mouse\":%.3f,\"invert\":%s,\"steer\":%s,\"flymouse\":%s,", gs->GetMouseSensitivity(), b("invert_mouse"), b("steer_with_mouse"), b("fly_with_mouse"));
    out += SString("\"master\":%.3f,\"sfx\":%.3f,\"radio\":%.3f,\"mta\":%.3f,\"voice\":%.3f,\"mute\":%s}", f("mastervolume"), f("sfxvolume"), f("radiovolume"),
                   f("mtavolume"), f("voicevolume"), b("mute_master_when_minimized"));
    return out;
}

// intoarce: 0 = setare necunoscuta, 1 = aplicata, 2 = se aplica la urmatoarea pornire
int CSettings::ZenvixSet(const std::string& key, const std::string& value)
{
    CGameSettings*            gs = CCore::GetSingleton().GetGame()->GetSettings();
    CControllerConfigManager* pad = g_pCore->GetGame()->GetControllerConfigManager();
    const bool                on = value == "true" || value == "1";
    const float               num = static_cast<float>(atof(value.c_str()));
    const int                 n = atoi(value.c_str());

    if (key == "brightness")
        gs->SetBrightness(static_cast<unsigned int>(Clamp01(num) * 384.0f));
    else if (key == "drawdist")
        gs->SetDrawDistance(Clamp01(num) * 0.875f + 0.925f);
    else if (key == "fx")
        gs->SetFXQuality(static_cast<unsigned int>(std::max(0, std::min(3, n))));
    else if (key == "mip")
        gs->SetMipMappingEnabled(on);
    else if (key == "aniso")
        CVARS_SET("anisotropic", std::max(0, std::min(m_iMaxAnisotropic, n)));
    else if (key == "fov")
    {
        CVARS_SET("fov", std::max(70, std::min(90, n)));
        gs->UpdateFieldOfViewFromSettings();
    }
    else if (key == "vsync")
    {
        CVARS_SET("vsync", on);
        return 2;
    }
    else if (key == "shadows")
    {
        CVARS_SET("volumetric_shadows", on);
        gs->SetVolumetricShadowsEnabled(on);
    }
    else if (key == "pedshadows")
    {
        CVARS_SET("dynamic_ped_shadows", on);
        gs->SetDynamicPedShadowsEnabled(on);
    }
    else if (key == "grass")
    {
        CVARS_SET("grass", on);
        gs->SetGrassEnabled(on);
    }
    else if (key == "blur")
    {
        CVARS_SET("blur", on);
        gs->ResetBlurEnabled();
    }
    else if (key == "heat")
    {
        CVARS_SET("heat_haze", on);
        g_pCore->GetMultiplayer()->SetHeatHazeEnabled(on);
    }
    else if (key == "hdveh")
    {
        CVARS_SET("high_detail_vehicles", on);
        gs->ResetVehiclesLODDistance(false);
    }
    else if (key == "hdped")
    {
        CVARS_SET("high_detail_peds", on);
        gs->ResetPedsLODDistance(false);
    }
    else if (key == "aa")
    {
        gs->SetAntiAliasing(static_cast<unsigned int>(std::max(1, std::min(4, n))), true);
        return 2;
    }
    else if (key == "res" || key == "winmode")
    {
        int  mode, style;
        bool windowed, fsMinimize;
        GetVideoModeManager()->GetNextVideoMode(mode, windowed, fsMinimize, style);
        if (key == "res")
        {
            bool found = false;
            for (const auto& m : ListModes(gs))
            {
                if (value == std::string(SString("%dx%d", m.w, m.h)))
                {
                    mode = m.id;
                    found = true;
                }
            }
            if (!found)
                return 0;
        }
        else
        {
            windowed = value == "window";
            style = value == "borderless" ? FULLSCREEN_BORDERLESS : FULLSCREEN_STANDARD;
        }
        GetVideoModeManager()->SetVideoMode(mode, windowed, fsMinimize, style);
        return 2;
    }
    else if (key == "mouse")
        gs->SetMouseSensitivity(Clamp01(num));
    else if (key == "invert")
    {
        CVARS_SET("invert_mouse", on);
        pad->SetMouseInverted(on);
    }
    else if (key == "steer")
    {
        CVARS_SET("steer_with_mouse", on);
        pad->SetSteerWithMouse(on);
    }
    else if (key == "flymouse")
    {
        CVARS_SET("fly_with_mouse", on);
        pad->SetFlyWithMouse(on);
    }
    else if (key == "sfx")
    {
        CVARS_SET("sfxvolume", Clamp01(num));
        SetSFXVolume(Clamp01(num));
    }
    else if (key == "radio")
    {
        CVARS_SET("radiovolume", Clamp01(num));
        SetRadioVolume(Clamp01(num));
    }
    else if (key == "look")
        CVARS_SET("zenvix_look", value.substr(0, 16));
    else if (key == "sky")
        CVARS_SET("zenvix_sky", std::string(on ? "1" : "0"));
    else if (key == "master")
    {
        CVARS_SET("mastervolume", Clamp01(num));
        SetSFXVolume(CVARS_GET_VALUE<float>("sfxvolume"));
        SetRadioVolume(CVARS_GET_VALUE<float>("radiovolume"));
    }
    else if (key == "mta")
        CVARS_SET("mtavolume", Clamp01(num));
    else if (key == "voice")
        CVARS_SET("voicevolume", Clamp01(num));
    else if (key == "mute")
        CVARS_SET("mute_master_when_minimized", on);
    else
        return 0;
    return 1;
}

void CSettings::ZenvixSave()
{
    CClientVariables::GetSingleton().ValidateValues();
    CCore::GetSingleton().SaveConfig();
    CCore::GetSingleton().GetGame()->GetSettings()->Save();
}
