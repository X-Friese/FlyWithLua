#ifndef FWL_MODERN_XPLM_H_
#define FWL_MODERN_XPLM_H_

#include <lua.hpp>

namespace flywithlua {

// Registers dynamic XPLM 400-440+ Lua wrappers powered by ImgWindow/contrib/DynaXPLM:
//   - Runtime helpers: XPLMHasSymbol, XPLMGetVersions
//   - XPLMDataAccess (400): XPLMCountDataRefs, XPLMGetDataRefsByIndex, XPLMGetDataRefInfo
//   - XPLMWeather (400/420/440): XPLMGetMETARForAirport, XPLMGetWeatherAtLocation + constants
//   - XPLMNavigation (410): all 13 XPLM*FMSFlightPlan* APIs + xplm_Fpl_* constants
//   - XPLMUtilities (440): XPLMGetProLicenseStatus + xplm_ProLicense_* constants
//
// Zero load-time dependency on XPLM 400+ symbols (100% XP11 + XP12 single-binary safe).
void RegisterModernXPLMAPI(lua_State* L);

} // namespace flywithlua

#endif // FWL_MODERN_XPLM_H_
