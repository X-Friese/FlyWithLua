#include "FWLModernXPLM.h"
#include "FlyWithLua.h"
#include "ImgWindow.h"

#include "ImgWindow/contrib/DynaXPLM/dyna_XPLMDataAccess.h"
#include "ImgWindow/contrib/DynaXPLM/dyna_XPLMDisplay.h"
#include "ImgWindow/contrib/DynaXPLM/dyna_XPLMNavigation.h"
#include "ImgWindow/contrib/DynaXPLM/dyna_XPLMUtilities.h"
#include "ImgWindow/contrib/DynaXPLM/dyna_XPLMWeather.h"

#include <cstring>
#include <string>
#include <vector>

namespace flywithlua {
namespace {

constexpr int kMaxDataRefPageCount = 262144;

// ---------------------------------------------------------------------------
// Runtime Symbol & Version Queries
// ---------------------------------------------------------------------------

int LuaXPLMHasSymbol(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    lua_pushboolean(L, (name != nullptr && name[0] != '\0' && XPLMFindSymbol(name) != nullptr) ? 1 : 0);
    return 1;
}

int LuaXPLMGetVersions(lua_State* L) {
    int xpVer = 0;
    int xplmVer = 0;
    XPLMHostApplicationID hostId = 0;
    XPLMGetVersions(&xpVer, &xplmVer, &hostId);
    lua_pushinteger(L, xpVer);
    lua_pushinteger(L, xplmVer);
    lua_pushinteger(L, static_cast<lua_Integer>(hostId));
    return 3;
}

// ---------------------------------------------------------------------------
// XPLMDataAccess (XPLM 400 -- Dynamic via DynaXPLM)
// ---------------------------------------------------------------------------

int LuaXPLMCountDataRefs(lua_State* L) {
    if (!dyna::Has_XPLMCountDataRefs()) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushinteger(L, dyna::XPLMCountDataRefs());
    return 1;
}

// XPLMGetDataRefsByIndex(offset, count) -> 1-based table of XPLMDataRef lightuserdata (or nil on XP11)
int LuaXPLMGetDataRefsByIndex(lua_State* L) {
    if (!dyna::Has_XPLMGetDataRefsByIndex() || !dyna::Has_XPLMCountDataRefs()) {
        lua_pushnil(L);
        return 1;
    }
    if (!(lua_isnumber(L, 1) && lua_isnumber(L, 2))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMGetDataRefsByIndex.");
        LuaIsRunning = false;
        return 0;
    }

    const int offset = static_cast<int>(lua_tointeger(L, 1));
    const int count  = static_cast<int>(lua_tointeger(L, 2));
    if (offset < 0 || count < 0 || count > kMaxDataRefPageCount) {
        logMsg(logToDevCon, "FlyWithLua Error: Invalid offset or count in function XPLMGetDataRefsByIndex.");
        LuaIsRunning = false;
        return 0;
    }

    const int total = dyna::XPLMCountDataRefs();
    if (count == 0 || total <= 0 || offset >= total) {
        lua_createtable(L, 0, 0);
        return 1;
    }

    int toRead = count;
    const int avail = total - offset;
    if (toRead > avail) toRead = avail;

    std::vector<XPLMDataRef> refs(static_cast<size_t>(toRead), nullptr);
    dyna::XPLMGetDataRefsByIndex(offset, toRead, refs.data());

    lua_createtable(L, toRead, 0);
    for (int i = 0; i < toRead; ++i) {
        if (refs[static_cast<size_t>(i)] != nullptr) {
            lua_pushlightuserdata(L, refs[static_cast<size_t>(i)]);
        } else {
            lua_pushnil(L);
        }
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}

// XPLMGetDataRefInfo(ref) -> { name=str, type=int, writable=bool, owner=int } (or nil on XP11 / invalid)
int LuaXPLMGetDataRefInfo(lua_State* L) {
    if (!dyna::Has_XPLMGetDataRefInfo()) {
        lua_pushnil(L);
        return 1;
    }
    if (lua_isnoneornil(L, 1)) {
        lua_pushnil(L);
        return 1;
    }
    if (!lua_islightuserdata(L, 1)) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong argument to function XPLMGetDataRefInfo.");
        LuaIsRunning = false;
        return 0;
    }
    XPLMDataRef ref = lua_touserdata(L, 1);
    if (ref == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    dyna::XPLMDataRefInfo_t info;
    if (!dyna::GetDataRefInfoSafe(ref, &info)) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 4);
    lua_pushstring(L, info.name ? info.name : "");
    lua_setfield(L, -2, "name");
    lua_pushinteger(L, static_cast<lua_Integer>(info.type));
    lua_setfield(L, -2, "type");
    lua_pushboolean(L, info.writable != 0 ? 1 : 0);
    lua_setfield(L, -2, "writable");
    lua_pushinteger(L, static_cast<lua_Integer>(info.owner));
    lua_setfield(L, -2, "owner");
    return 1;
}

// ---------------------------------------------------------------------------
// XPLMWeather (XPLM 400 / 420 / 440 -- Dynamic & Version-Safe via DynaXPLM)
// ---------------------------------------------------------------------------

int LuaXPLMGetMETARForAirport(lua_State* L) {
    if (!dyna::Has_XPLMGetMETARForAirport()) {
        lua_pushnil(L);
        return 1;
    }
    const char* airportId = luaL_checkstring(L, 1);
    dyna::XPLMFixedString150_t metar;
    std::memset(&metar, 0, sizeof(metar));
    dyna::XPLMGetMETARForAirport(airportId, &metar);
    metar.buffer[sizeof(metar.buffer) - 1] = '\0';
    lua_pushstring(L, metar.buffer);
    return 1;
}

int LuaXPLMGetWeatherAtLocation(lua_State* L) {
    if (!dyna::Has_XPLMGetWeatherAtLocation()) {
        lua_pushnil(L);
        return 1;
    }
    if (!(lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMGetWeatherAtLocation.");
        LuaIsRunning = false;
        return 0;
    }

    const double lat  = lua_tonumber(L, 1);
    const double lon  = lua_tonumber(L, 2);
    const double altM = lua_tonumber(L, 3);

    dyna::XPLMWeatherInfo_t_440 wx;
    dyna::InitWeatherInfo(&wx);
    if (dyna::XPLMGetWeatherAtLocation(lat, lon, altM, &wx) == 0) {
        lua_pushnil(L);
        return 1;
    }

    auto setNum = [&](const char* k, double v) {
        lua_pushnumber(L, v);
        lua_setfield(L, -2, k);
    };
    auto setInt = [&](const char* k, int v) {
        lua_pushinteger(L, v);
        lua_setfield(L, -2, k);
    };

    lua_createtable(L, 0, 26);
    setNum("temperature_alt",  wx.temperature_alt);
    setNum("dewpoint_alt",     wx.dewpoint_alt);
    setNum("pressure_alt",     wx.pressure_alt);
    setNum("precip_rate_alt",  wx.precip_rate_alt);
    setNum("wind_dir_alt",     wx.wind_dir_alt);
    setNum("wind_spd_alt",     wx.wind_spd_alt);
    setNum("turbulence_alt",   wx.turbulence_alt);
    setNum("wave_height",      wx.wave_height);
    setNum("wave_length",      wx.wave_length);
    setInt("wave_dir",         wx.wave_dir);
    setNum("wave_speed",       wx.wave_speed);
    setNum("visibility",       wx.visibility);
    setNum("precip_rate",      wx.precip_rate);
    setNum("thermal_climb",    wx.thermal_climb);
    setNum("pressure_sl",      wx.pressure_sl);

    // wind_layers (1-based array of 13 layers)
    lua_createtable(L, dyna::kNumWindLayers, 0);
    for (int i = 0; i < dyna::kNumWindLayers; ++i) {
        const auto& w = wx.wind_layers[i];
        lua_createtable(L, 0, 6);
        setNum("alt_msl",    w.alt_msl);
        setNum("speed",      w.speed);
        setNum("direction",  w.direction);
        setNum("gust_speed", w.gust_speed);
        setNum("shear",      w.shear);
        setNum("turbulence", w.turbulence);
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "wind_layers");

    // cloud_layers (1-based array of 3 layers)
    lua_createtable(L, dyna::kNumCloudLayers, 0);
    for (int i = 0; i < dyna::kNumCloudLayers; ++i) {
        const auto& c = wx.cloud_layers[i];
        lua_createtable(L, 0, 4);
        setNum("cloud_type", c.cloud_type);
        setNum("coverage",   c.coverage);
        setNum("alt_top",    c.alt_top);
        setNum("alt_base",   c.alt_base);
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "cloud_layers");

    if (dyna::Has420()) {
        lua_createtable(L, dyna::kNumTemperatureLayers, 0);
        for (int i = 0; i < dyna::kNumTemperatureLayers; ++i) {
            lua_pushnumber(L, wx.temp_layers[i]);
            lua_rawseti(L, -2, i + 1);
        }
        lua_setfield(L, -2, "temp_layers");

        lua_createtable(L, dyna::kNumTemperatureLayers, 0);
        for (int i = 0; i < dyna::kNumTemperatureLayers; ++i) {
            lua_pushnumber(L, wx.dewp_layers[i]);
            lua_rawseti(L, -2, i + 1);
        }
        lua_setfield(L, -2, "dewp_layers");

        setNum("troposphere_alt",     wx.troposphere_alt);
        setNum("troposphere_temp",    wx.troposphere_temp);
        setNum("age",                 wx.age);
        setNum("radius_nm",           wx.radius_nm);
        setNum("max_altitude_msl_ft", wx.max_altitude_msl_ft);
    }

    if (dyna::Has440()) {
        setNum("snow_coverage_pct", wx.snow_coverage_pct);
    }

    return 1;
}

// ---------------------------------------------------------------------------
// XPLMNavigation -- Multi-Device FMS Flight Plans (XPLM 410 via DynaXPLM)
// ---------------------------------------------------------------------------

int LuaXPLMCountFMSFlightPlanEntries(lua_State* L) {
    if (!dyna::Has_XPLMCountFMSFlightPlanEntries()) {
        lua_pushnil(L);
        return 1;
    }
    if (!lua_isnumber(L, 1)) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong argument to function XPLMCountFMSFlightPlanEntries.");
        LuaIsRunning = false;
        return 0;
    }
    lua_pushinteger(L, dyna::XPLMCountFMSFlightPlanEntries(static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1))));
    return 1;
}

int LuaXPLMGetDisplayedFMSFlightPlanEntry(lua_State* L) {
    if (!dyna::Has_XPLMGetDisplayedFMSFlightPlanEntry()) {
        lua_pushnil(L);
        return 1;
    }
    if (!lua_isnumber(L, 1)) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong argument to function XPLMGetDisplayedFMSFlightPlanEntry.");
        LuaIsRunning = false;
        return 0;
    }
    lua_pushinteger(L, dyna::XPLMGetDisplayedFMSFlightPlanEntry(static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1))));
    return 1;
}

int LuaXPLMGetDestinationFMSFlightPlanEntry(lua_State* L) {
    if (!dyna::Has_XPLMGetDestinationFMSFlightPlanEntry()) {
        lua_pushnil(L);
        return 1;
    }
    if (!lua_isnumber(L, 1)) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong argument to function XPLMGetDestinationFMSFlightPlanEntry.");
        LuaIsRunning = false;
        return 0;
    }
    lua_pushinteger(L, dyna::XPLMGetDestinationFMSFlightPlanEntry(static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1))));
    return 1;
}

int LuaXPLMSetDisplayedFMSFlightPlanEntry(lua_State* L) {
    if (!dyna::Has_XPLMSetDisplayedFMSFlightPlanEntry()) return 0;
    if (!(lua_isnumber(L, 1) && lua_isnumber(L, 2))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMSetDisplayedFMSFlightPlanEntry.");
        LuaIsRunning = false;
        return 0;
    }
    dyna::XPLMSetDisplayedFMSFlightPlanEntry(
        static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1)),
        static_cast<int>(lua_tointeger(L, 2)));
    return 0;
}

int LuaXPLMSetDestinationFMSFlightPlanEntry(lua_State* L) {
    if (!dyna::Has_XPLMSetDestinationFMSFlightPlanEntry()) return 0;
    if (!(lua_isnumber(L, 1) && lua_isnumber(L, 2))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMSetDestinationFMSFlightPlanEntry.");
        LuaIsRunning = false;
        return 0;
    }
    dyna::XPLMSetDestinationFMSFlightPlanEntry(
        static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1)),
        static_cast<int>(lua_tointeger(L, 2)));
    return 0;
}

int LuaXPLMSetDirectToFMSFlightPlanEntry(lua_State* L) {
    if (!dyna::Has_XPLMSetDirectToFMSFlightPlanEntry()) return 0;
    if (!(lua_isnumber(L, 1) && lua_isnumber(L, 2))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMSetDirectToFMSFlightPlanEntry.");
        LuaIsRunning = false;
        return 0;
    }
    dyna::XPLMSetDirectToFMSFlightPlanEntry(
        static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1)),
        static_cast<int>(lua_tointeger(L, 2)));
    return 0;
}

int LuaXPLMGetFMSFlightPlanEntryInfo(lua_State* L) {
    if (!dyna::Has_XPLMGetFMSFlightPlanEntryInfo()) {
        lua_pushnil(L);
        return 1;
    }
    if (!(lua_isnumber(L, 1) && lua_isnumber(L, 2))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMGetFMSFlightPlanEntryInfo.");
        LuaIsRunning = false;
        return 0;
    }
    XPLMNavType outType = xplm_Nav_Unknown;
    char outID[256] = {};
    XPLMNavRef outRef = XPLM_NAV_NOT_FOUND;
    int outAlt = 0;
    float outLat = 0.0f;
    float outLon = 0.0f;

    dyna::XPLMGetFMSFlightPlanEntryInfo(
        static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1)),
        static_cast<int>(lua_tointeger(L, 2)),
        &outType, outID, &outRef, &outAlt, &outLat, &outLon);
    outID[sizeof(outID) - 1] = '\0';

    lua_pushinteger(L, static_cast<lua_Integer>(outType));
    lua_pushstring(L, outID);
    lua_pushinteger(L, static_cast<lua_Integer>(outRef));
    lua_pushinteger(L, outAlt);
    lua_pushnumber(L, outLat);
    lua_pushnumber(L, outLon);
    return 6;
}

int LuaXPLMSetFMSFlightPlanEntryInfo(lua_State* L) {
    if (!dyna::Has_XPLMSetFMSFlightPlanEntryInfo()) return 0;
    if (!(lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3) && lua_isnumber(L, 4))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMSetFMSFlightPlanEntryInfo.");
        LuaIsRunning = false;
        return 0;
    }
    dyna::XPLMSetFMSFlightPlanEntryInfo(
        static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1)),
        static_cast<int>(lua_tointeger(L, 2)),
        static_cast<XPLMNavRef>(lua_tointeger(L, 3)),
        static_cast<int>(lua_tointeger(L, 4)));
    return 0;
}

int LuaXPLMSetFMSFlightPlanEntryLatLon(lua_State* L) {
    if (!dyna::Has_XPLMSetFMSFlightPlanEntryLatLon()) return 0;
    if (!(lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3) && lua_isnumber(L, 4) && lua_isnumber(L, 5))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMSetFMSFlightPlanEntryLatLon.");
        LuaIsRunning = false;
        return 0;
    }
    dyna::XPLMSetFMSFlightPlanEntryLatLon(
        static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1)),
        static_cast<int>(lua_tointeger(L, 2)),
        static_cast<float>(lua_tonumber(L, 3)),
        static_cast<float>(lua_tonumber(L, 4)),
        static_cast<int>(lua_tointeger(L, 5)));
    return 0;
}

int LuaXPLMSetFMSFlightPlanEntryLatLonWithId(lua_State* L) {
    if (!dyna::Has_XPLMSetFMSFlightPlanEntryLatLonWithId()) return 0;
    if (!(lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3) && lua_isnumber(L, 4) &&
          lua_isnumber(L, 5) && lua_isstring(L, 6))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMSetFMSFlightPlanEntryLatLonWithId.");
        LuaIsRunning = false;
        return 0;
    }
    size_t idLen = 0;
    const char* idStr = lua_tolstring(L, 6, &idLen);
    dyna::XPLMSetFMSFlightPlanEntryLatLonWithId(
        static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1)),
        static_cast<int>(lua_tointeger(L, 2)),
        static_cast<float>(lua_tonumber(L, 3)),
        static_cast<float>(lua_tonumber(L, 4)),
        static_cast<int>(lua_tointeger(L, 5)),
        idStr ? idStr : "",
        static_cast<unsigned int>(idLen));
    return 0;
}

int LuaXPLMClearFMSFlightPlanEntry(lua_State* L) {
    if (!dyna::Has_XPLMClearFMSFlightPlanEntry()) return 0;
    if (!(lua_isnumber(L, 1) && lua_isnumber(L, 2))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMClearFMSFlightPlanEntry.");
        LuaIsRunning = false;
        return 0;
    }
    dyna::XPLMClearFMSFlightPlanEntry(
        static_cast<dyna::XPLMNavFlightPlan>(lua_tointeger(L, 1)),
        static_cast<int>(lua_tointeger(L, 2)));
    return 0;
}

int LuaXPLMLoadFMSFlightPlan(lua_State* L) {
    if (!dyna::Has_XPLMLoadFMSFlightPlan()) {
        lua_pushboolean(L, 0);
        return 1;
    }
    if (!(lua_isnumber(L, 1) && lua_isstring(L, 2))) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to function XPLMLoadFMSFlightPlan.");
        LuaIsRunning = false;
        return 0;
    }
    size_t bufLen = 0;
    const char* buf = lua_tolstring(L, 2, &bufLen);
    dyna::XPLMLoadFMSFlightPlan(
        static_cast<int>(lua_tointeger(L, 1)),
        buf ? buf : "",
        static_cast<unsigned int>(bufLen));
    lua_pushboolean(L, 1);
    return 1;
}

int LuaXPLMSaveFMSFlightPlan(lua_State* L) {
    if (!dyna::Has_XPLMSaveFMSFlightPlan()) {
        lua_pushnil(L);
        return 1;
    }
    if (!lua_isnumber(L, 1)) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong argument to function XPLMSaveFMSFlightPlan.");
        LuaIsRunning = false;
        return 0;
    }
    const int device = static_cast<int>(lua_tointeger(L, 1));
    const unsigned int needed = dyna::XPLMSaveFMSFlightPlan(device, nullptr, 0u);
    if (needed == 0u) {
        lua_pushlstring(L, "", 0);
        return 1;
    }
    std::vector<char> buf(static_cast<size_t>(needed) + 1u, '\0');
    const unsigned int written = dyna::XPLMSaveFMSFlightPlan(device, buf.data(), needed);
    const size_t outLen = (written > 0u && written <= needed) ? static_cast<size_t>(written) : 0u;
    lua_pushlstring(L, buf.data(), outLen);
    return 1;
}

// ---------------------------------------------------------------------------
// XPLMDisplay -- Live Hardware Modifier Keys (XPLM 440 via DynaXPLM + optional OS fallback)
// ---------------------------------------------------------------------------

// Shared helper:
//   - XPLMGetModifierKeys([fall_back])  -> default fall_back = false (strict XPLM 440; nil if absent)
//   - get_modifier_keys([fall_back])    -> default fall_back = true  (XPLM 440 + OS fallback)
static int QueryModifierKeysImpl(lua_State* L, bool defaultFallback) {
    const bool allowFallback = lua_isnoneornil(L, 1) ? defaultFallback : (lua_toboolean(L, 1) != 0);
    if (!allowFallback && !dyna::Has_XPLMGetModifierKeys()) {
        lua_pushnil(L);
        return 1;
    }
    bool isLive = false;
    const XPLMKeyFlags flags = allowFallback
        ? ImgWindow::GetModifierKeys(&isLive)
        : (isLive = true, dyna::XPLMGetModifierKeys());
    lua_pushinteger(L, static_cast<lua_Integer>(flags));
    lua_pushboolean(L, (flags & xplm_ShiftFlag) != 0);
    lua_pushboolean(L, (flags & xplm_ControlFlag) != 0);
    lua_pushboolean(L, (flags & xplm_OptionAltFlag) != 0);
    lua_pushboolean(L, isLive ? 1 : 0);
    return 5;
}

int LuaXPLMGetModifierKeys(lua_State* L) {
    return QueryModifierKeysImpl(L, false);
}

int LuaGetModifierKeysGlobal(lua_State* L) {
    return QueryModifierKeysImpl(L, true);
}

// ---------------------------------------------------------------------------
// XPLMUtilities (XPLM 440 via DynaXPLM)
// ---------------------------------------------------------------------------

int LuaXPLMGetProLicenseStatus(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(dyna::XPLMGetProLicenseStatus()));
    return 1;
}

} // namespace

void RegisterModernXPLMAPI(lua_State* L) {
    // Runtime helpers
    lua_register(L, "XPLMHasSymbol",                        LuaXPLMHasSymbol);
    lua_register(L, "XPLMGetVersions",                      LuaXPLMGetVersions);

    // XPLMDataAccess (XPLM 400)
    lua_register(L, "XPLMCountDataRefs",                    LuaXPLMCountDataRefs);
    lua_register(L, "XPLMGetDataRefsByIndex",               LuaXPLMGetDataRefsByIndex);
    lua_register(L, "XPLMGetDataRefInfo",                   LuaXPLMGetDataRefInfo);

    // XPLMWeather (XPLM 400 / 420 / 440)
    lua_register(L, "XPLMGetMETARForAirport",               LuaXPLMGetMETARForAirport);
    lua_register(L, "XPLMGetWeatherAtLocation",             LuaXPLMGetWeatherAtLocation);
    lua_pushinteger(L, dyna::kNumWindLayers);            lua_setglobal(L, "XPLM_NUM_WIND_LAYERS");
    lua_pushinteger(L, dyna::kNumCloudLayers);           lua_setglobal(L, "XPLM_NUM_CLOUD_LAYERS");
    lua_pushinteger(L, dyna::kNumTemperatureLayers);     lua_setglobal(L, "XPLM_NUM_TEMPERATURE_LAYERS");
    lua_pushinteger(L, dyna::kWindUndefinedLayer);       lua_setglobal(L, "XPLM_WIND_UNDEFINED_LAYER");
    lua_pushinteger(L, dyna::kTempUndefinedLayer);       lua_setglobal(L, "XPLM_TEMP_UNDEFINED_LAYER");

    // XPLMNavigation -- Multi-Device FMS Flight Plans (XPLM 410)
    lua_register(L, "XPLMCountFMSFlightPlanEntries",        LuaXPLMCountFMSFlightPlanEntries);
    lua_register(L, "XPLMGetDisplayedFMSFlightPlanEntry",   LuaXPLMGetDisplayedFMSFlightPlanEntry);
    lua_register(L, "XPLMGetDestinationFMSFlightPlanEntry", LuaXPLMGetDestinationFMSFlightPlanEntry);
    lua_register(L, "XPLMSetDisplayedFMSFlightPlanEntry",   LuaXPLMSetDisplayedFMSFlightPlanEntry);
    lua_register(L, "XPLMSetDestinationFMSFlightPlanEntry", LuaXPLMSetDestinationFMSFlightPlanEntry);
    lua_register(L, "XPLMSetDirectToFMSFlightPlanEntry",    LuaXPLMSetDirectToFMSFlightPlanEntry);
    lua_register(L, "XPLMGetFMSFlightPlanEntryInfo",        LuaXPLMGetFMSFlightPlanEntryInfo);
    lua_register(L, "XPLMSetFMSFlightPlanEntryInfo",        LuaXPLMSetFMSFlightPlanEntryInfo);
    lua_register(L, "XPLMSetFMSFlightPlanEntryLatLon",      LuaXPLMSetFMSFlightPlanEntryLatLon);
    lua_register(L, "XPLMSetFMSFlightPlanEntryLatLonWithId",LuaXPLMSetFMSFlightPlanEntryLatLonWithId);
    lua_register(L, "XPLMClearFMSFlightPlanEntry",          LuaXPLMClearFMSFlightPlanEntry);
    lua_register(L, "XPLMLoadFMSFlightPlan",                LuaXPLMLoadFMSFlightPlan);
    lua_register(L, "XPLMSaveFMSFlightPlan",                LuaXPLMSaveFMSFlightPlan);
    lua_pushinteger(L, dyna::xplm_Fpl_Pilot_Primary);    lua_setglobal(L, "xplm_Fpl_Pilot_Primary");
    lua_pushinteger(L, dyna::xplm_Fpl_CoPilot_Primary);  lua_setglobal(L, "xplm_Fpl_CoPilot_Primary");
    lua_pushinteger(L, dyna::xplm_Fpl_Pilot_Approach);   lua_setglobal(L, "xplm_Fpl_Pilot_Approach");
    lua_pushinteger(L, dyna::xplm_Fpl_CoPilot_Approach); lua_setglobal(L, "xplm_Fpl_CoPilot_Approach");
    lua_pushinteger(L, dyna::xplm_Fpl_Pilot_Temporary);  lua_setglobal(L, "xplm_Fpl_Pilot_Temporary");
    lua_pushinteger(L, dyna::xplm_Fpl_CoPilot_Temporary);lua_setglobal(L, "xplm_Fpl_CoPilot_Temporary");

    // XPLMDisplay -- Live Modifier Keys (XPLM 440 + optional OS fallback)
    lua_register(L, "XPLMGetModifierKeys",                  LuaXPLMGetModifierKeys);
    lua_register(L, "get_modifier_keys",                    LuaGetModifierKeysGlobal);
    lua_pushinteger(L, xplm_ShiftFlag);                   lua_setglobal(L, "xplm_ShiftFlag");
    lua_pushinteger(L, xplm_OptionAltFlag);               lua_setglobal(L, "xplm_OptionAltFlag");
    lua_pushinteger(L, xplm_ControlFlag);                 lua_setglobal(L, "xplm_ControlFlag");
    lua_pushinteger(L, dyna::xplm_CapsLockFlag);          lua_setglobal(L, "xplm_CapsLockFlag");

    // XPLMUtilities (XPLM 440)
    lua_register(L, "XPLMGetProLicenseStatus",              LuaXPLMGetProLicenseStatus);
    lua_pushinteger(L, dyna::xplm_ProLicense_Unknown);     lua_setglobal(L, "xplm_ProLicense_Unknown");
    lua_pushinteger(L, dyna::xplm_ProLicense_NotLicensed); lua_setglobal(L, "xplm_ProLicense_NotLicensed");
    lua_pushinteger(L, dyna::xplm_ProLicense_Licensed);    lua_setglobal(L, "xplm_ProLicense_Licensed");
}

} // namespace flywithlua
