#include "FWLDevConsole.h"

#include "FWLMacroBrowser.h"
#include "FlyWithLua.h"
#include "FlyWithLuaImGui.h"
#include "FWLSkunkCrafts.h"
#include "FWLWindowChrome.h"
#include "ImgWindow.h"
#include "contrib/imgee.h"
#include "imgui_internal.h"

#include <XPLMDataAccess.h>
#include <XPLMDisplay.h>
#include <XPLMMenus.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <iomanip>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace flywithlua {

// Defined in FlyWithLua.cpp
extern int DevModeCheckedPosition;
extern int DevConsoleCheckedPosition;
extern int dev_console_auto_open_on_error;
extern bool ReadAllQuarantinedScriptFiles();

namespace devcon {
namespace {

constexpr size_t kMaxLogEntries = 2500;
constexpr size_t kMaxReplHistory = 100;
constexpr double kQuarantineScanIntervalSec = 1.5;
constexpr const char* kReplHistoryFilePath = "./Resources/plugins/FlyWithLua/dev_console_history.txt";

std::string EscapeHistoryLine(const std::string& raw) {
    std::string out;
    out.reserve(raw.size() + 8);
    for (char c : raw) {
        if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') continue;
        else out.push_back(c);
    }
    return out;
}

std::string UnescapeHistoryLine(const std::string& escaped) {
    std::string out;
    out.reserve(escaped.size());
    for (size_t i = 0; i < escaped.size(); ++i) {
        if (escaped[i] == '\\' && i + 1 < escaped.size()) {
            char next = escaped[i + 1];
            if (next == 'n') {
                out.push_back('\n');
                ++i;
                continue;
            }
            if (next == '\\') {
                out.push_back('\\');
                ++i;
                continue;
            }
        }
        out.push_back(escaped[i]);
    }
    return out;
}

std::string CollapseNewlinesToSpaces(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    bool prevSpace = false;
    for (char c : s) {
        if (c == '\n' || c == '\r') {
            if (!prevSpace) {
                out.push_back(' ');
                prevSpace = true;
            }
        } else {
            out.push_back(c);
            prevSpace = (c == ' ');
        }
    }
    return out;
}

void LoadReplHistoryFromDisk(std::vector<std::string>& history) {
    history.clear();
    std::ifstream ifs(kReplHistoryFilePath, std::ios::in);
    if (ifs) {
        std::string line;
        while (std::getline(ifs, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string decoded = UnescapeHistoryLine(line);
            if (!decoded.empty()) {
                history.push_back(std::move(decoded));
                if (history.size() > kMaxReplHistory) {
                    history.erase(history.begin());
                }
            }
        }
    }
    // If no saved history exists yet (e.g. fresh install or wiped plugin folder),
    // seed with safe, runnable starter examples so users can immediately explore
    // Up/Down / mouse-wheel / VR-thumbstick history recall out of the box.
    if (history.empty()) {
        history = {
            ":help",
            ":qt",
            "print(\"Hello from FlyWithLua Dev Console!\")",
            "sim/aircraft/view/acf_descrip",
            "sim/flightmodel2/gear/on_ground[0]",
            "sim/time/total_running_time_sec",
            "=math.floor(get(\"sim/cockpit2/gauges/indicators/altitude_ft_pilot\")) .. \" ft\"",
            "=string.format(\"FPS: %.1f\", 1.0 / get(\"sim/time/framerate_period\"))",
        };
    }
}

void SaveReplHistoryToDisk(const std::vector<std::string>& history) {
    std::ofstream ofs(kReplHistoryFilePath, std::ios::out | std::ios::trunc);
    if (!ofs) return;
    for (const auto& item : history) {
        if (!item.empty()) {
            ofs << EscapeHistoryLine(item) << "\n";
        }
    }
}

enum class LogSeverity {
    Info = 0,
    Warning,
    Error,
    ReplInput,
    ReplOutput,
    Divider
};

struct LogEntry {
    std::string timestamp;
    std::string text;
    LogSeverity severity = LogSeverity::Info;
};

enum class PendingAction {
    None = 0,
    ReturnQuarantined,
    WriteDebugFile,
    StopLua,
    ResumeLua
};

// Shared console state (protected by gLogMutex for log buffer; UI/flight-loop
// fields live on the X-Plane main thread).
std::mutex gLogMutex;
std::deque<LogEntry> gEntries;
size_t gErrorCount = 0;
size_t gWarningCount = 0;
uint64_t gLogGeneration = 0;
bool gPendingAutoOpen = false;
bool gSuppressAutoOpen = false;

PendingAction gPendingAction = PendingAction::None;
std::string gPendingReplCommand;
char gPersistedSearchBuf[128] = {};

std::vector<std::string> gQuarantinedFiles;
double gLastQuarantineScanTime = -100.0;

// RAII guard so constructing an ImgWindow never leaks GImGui changes.
struct ScopedRestoreImGuiContext {
    ImGuiContext* prev;
    ScopedRestoreImGuiContext() : prev(ImGui::GetCurrentContext()) {}
    ~ScopedRestoreImGuiContext() {
        if (prev != nullptr && ImGui::GetCurrentContext() != prev) {
            ImGui::SetCurrentContext(prev);
        }
    }
};

std::string CurrentLocalTimestamp() {
    std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d",
                  tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec);
    return std::string(buf);
}

std::string Trim(const std::string& s) {
    size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

bool ContainsCaseInsensitive(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) {
        return true;
    }
    auto it = std::search(
        haystack.begin(), haystack.end(),
        needle.begin(), needle.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
        });
    return it != haystack.end();
}

LogSeverity ClassifyMessage(const std::string& msg) {
    if (ContainsCaseInsensitive(msg, "FlyWithLua Error:") ||
        ContainsCaseInsensitive(msg, "Lua stopped!") ||
        ContainsCaseInsensitive(msg, "stack traceback:") ||
        ContainsCaseInsensitive(msg, "Moved Bad Script to") ||
        ContainsCaseInsensitive(msg, "attempt to ") ||
        ContainsCaseInsensitive(msg, "syntax error")) {
        return LogSeverity::Error;
    }
    if (ContainsCaseInsensitive(msg, "FlyWithLua Warning:") ||
        ContainsCaseInsensitive(msg, "Warning:") ||
        ContainsCaseInsensitive(msg, "has been quarantined") ||
        ContainsCaseInsensitive(msg, "have been quarantined")) {
        return LogSeverity::Warning;
    }
    return LogSeverity::Info;
}

void AppendEntryInternal(const std::string& text, LogSeverity severity, bool allowAutoOpen) {
    std::string cleaned = text;
    while (!cleaned.empty() && (cleaned.back() == '\n' || cleaned.back() == '\r')) {
        cleaned.pop_back();
    }
    if (cleaned.empty()) {
        return;
    }

    std::lock_guard<std::mutex> lock(gLogMutex);
    if (gEntries.size() >= kMaxLogEntries) {
        const LogSeverity evicted = gEntries.front().severity;
        if (evicted == LogSeverity::Error && gErrorCount > 0) {
            --gErrorCount;
        } else if (evicted == LogSeverity::Warning && gWarningCount > 0) {
            --gWarningCount;
        }
        gEntries.pop_front();
    }

    LogEntry entry;
    entry.timestamp = CurrentLocalTimestamp();
    entry.text = std::move(cleaned);
    entry.severity = severity;

    if (severity == LogSeverity::Error) {
        ++gErrorCount;
    } else if (severity == LogSeverity::Warning) {
        ++gWarningCount;
    }

    gEntries.push_back(std::move(entry));
    ++gLogGeneration;

    if (allowAutoOpen &&
        !gSuppressAutoOpen &&
        severity == LogSeverity::Error &&
        flywithlua::dev_console_auto_open_on_error != 0) {
        gPendingAutoOpen = true;
    }
}

void AppendMultilineInternal(const std::string& text, LogSeverity severity, bool allowAutoOpen) {
    std::istringstream iss(text);
    std::string line;
    bool any = false;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (!line.empty()) {
            AppendEntryInternal(line, severity, allowAutoOpen);
            any = true;
        }
    }
    if (!any && !text.empty()) {
        AppendEntryInternal(text, severity, allowAutoOpen);
    }
}

void ClearEntriesInternal() {
    std::lock_guard<std::mutex> lock(gLogMutex);
    gEntries.clear();
    gErrorCount = 0;
    gWarningCount = 0;
    ++gLogGeneration;
}

void RefreshQuarantinedFiles(bool force) {
    double now = static_cast<double>(XPLMGetElapsedTime());
    if (!force && (now - gLastQuarantineScanTime) < kQuarantineScanIntervalSec) {
        return;
    }
    gLastQuarantineScanTime = now;
    gQuarantinedFiles.clear();

    if (flywithlua::quarantineDir.empty()) {
        return;
    }
    std::error_code ec;
    std::filesystem::path qPath(flywithlua::quarantineDir);
    if (!std::filesystem::exists(qPath, ec) || !std::filesystem::is_directory(qPath, ec)) {
        return;
    }

    for (auto it = std::filesystem::recursive_directory_iterator(
             qPath, std::filesystem::directory_options::skip_permission_denied, ec);
         !ec && it != std::filesystem::recursive_directory_iterator();
         it.increment(ec)) {
        if (!it->is_regular_file(ec)) {
            continue;
        }
        std::string fname = it->path().filename().string();
        if (fname.empty() || fname[0] == '.') {
            continue;
        }
        std::string ext = it->path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (ext == ".lua") {
            std::filesystem::path rel = std::filesystem::relative(it->path(), qPath, ec);
            if (!ec) {
                gQuarantinedFiles.push_back(rel.generic_string());
            } else {
                gQuarantinedFiles.push_back(it->path().filename().string());
            }
        }
    }
    std::sort(gQuarantinedFiles.begin(), gQuarantinedFiles.end());
}

void SyncDeveloperModeMenu() {
    if (flywithlua::FlyWithLuaMenuId != nullptr && flywithlua::DevModeCheckedPosition >= 0) {
        XPLMCheckMenuItem(
            flywithlua::FlyWithLuaMenuId,
            flywithlua::DevModeCheckedPosition,
            flywithlua::developer_mode != 0 ? xplm_Menu_Checked : xplm_Menu_Unchecked);
    }
}

// ----------------------------------------------------------------------------
// Protected Lua REPL & Direct XPLM DataRef Inspector
// ----------------------------------------------------------------------------

bool LooksLikeDataRefPath(const std::string& expr) {
    if (expr.empty() || expr.find('/') == std::string::npos) {
        return false;
    }
    for (unsigned char c : expr) {
        if (std::isspace(c) || c == '"' || c == '\'' || c == '(' || c == ')' ||
            c == '=' || c == '+' || c == '*' || c == ';') {
            return false;
        }
    }
    return true;
}

bool SplitDataRefIndex(const std::string& expr, std::string& outBase, int& outIndex) {
    outBase = expr;
    outIndex = -1;
    if (expr.size() < 4 || expr.back() != ']') {
        return false;
    }
    const size_t openPos = expr.rfind('[');
    if (openPos == std::string::npos || openPos == 0 || openPos + 1 >= expr.size() - 1) {
        return false;
    }
    for (size_t i = openPos + 1; i < expr.size() - 1; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(expr[i]))) {
            return false;
        }
    }
    outBase = expr.substr(0, openPos);
    outIndex = std::atoi(expr.c_str() + openPos + 1);
    return true;
}

std::string ToLowerAscii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

bool TryInspectDataRef(const std::string& rawExpr) {
    auto findDrCaseInsensitive = [](std::string& name) -> XPLMDataRef {
        XPLMDataRef found = XPLMFindDataRef(name.c_str());
        if (found != nullptr) {
            return found;
        }
        // Fallback for X-Plane's VR virtual keyboard auto-capitalizing the first letter (e.g. "Sim/...")
        std::string lower = ToLowerAscii(name);
        if (lower != name) {
            found = XPLMFindDataRef(lower.c_str());
            if (found != nullptr) {
                name = std::move(lower);
                return found;
            }
        }
        return nullptr;
    };

    std::string drName = rawExpr;
    int arrayIndex = -1;
    XPLMDataRef dr = findDrCaseInsensitive(drName);
    if (dr == nullptr) {
        std::string baseName;
        int parsedIdx = -1;
        if (SplitDataRefIndex(rawExpr, baseName, parsedIdx)) {
            dr = findDrCaseInsensitive(baseName);
            if (dr != nullptr) {
                drName = baseName;
                arrayIndex = parsedIdx;
            }
        }
    }
    if (dr == nullptr) {
        return false;
    }

    XPLMDataTypeID types = XPLMGetDataRefTypes(dr);
    bool writable = (XPLMCanWriteDataRef(dr) != 0);
    std::ostringstream oss;
    oss << drName;
    if (arrayIndex >= 0) {
        oss << "[" << arrayIndex << "]";
    }
    oss << " [" << (writable ? "rw" : "ro") << "] = ";

    bool first = true;
    auto sep = [&]() {
        if (!first) oss << " | ";
        first = false;
    };

    if (arrayIndex >= 0) {
        bool handledArray = false;
        if ((types & xplmType_IntArray) != 0) {
            handledArray = true;
            int count = XPLMGetDatavi(dr, nullptr, 0, 0);
            sep();
            if (arrayIndex < count) {
                int val = 0;
                XPLMGetDatavi(dr, &val, arrayIndex, 1);
                oss << "int(" << val << ") [len=" << count << "]";
            } else {
                oss << "<index " << arrayIndex << " out of range; len=" << count << ">";
            }
        }
        if ((types & xplmType_FloatArray) != 0) {
            handledArray = true;
            int count = XPLMGetDatavf(dr, nullptr, 0, 0);
            sep();
            if (arrayIndex < count) {
                float val = 0.0f;
                XPLMGetDatavf(dr, &val, arrayIndex, 1);
                oss << "float(" << std::setprecision(6) << val << ") [len=" << count << "]";
            } else {
                oss << "<index " << arrayIndex << " out of range; len=" << count << ">";
            }
        }
        if ((types & xplmType_Data) != 0) {
            handledArray = true;
            int count = XPLMGetDatab(dr, nullptr, 0, 0);
            sep();
            if (arrayIndex < count) {
                unsigned char b = 0;
                XPLMGetDatab(dr, &b, arrayIndex, 1);
                char hexBuf[16];
                std::snprintf(hexBuf, sizeof(hexBuf), "0x%02X", static_cast<unsigned int>(b));
                oss << "byte(" << static_cast<int>(b) << " / " << hexBuf;
                if (b >= 32 && b <= 126) {
                    oss << " '" << static_cast<char>(b) << "'";
                }
                oss << ") [len=" << count << "]";
            } else {
                oss << "<index " << arrayIndex << " out of range; len=" << count << ">";
            }
        }
        if (handledArray) {
            AppendEntryInternal(oss.str(), LogSeverity::ReplOutput, false);
            return true;
        }
    }

    if ((types & xplmType_Int) != 0) {
        sep();
        oss << "int(" << XPLMGetDatai(dr) << ")";
    }
    if ((types & xplmType_Float) != 0) {
        sep();
        oss << "float(" << std::setprecision(6) << XPLMGetDataf(dr) << ")";
    }
    if ((types & xplmType_Double) != 0) {
        sep();
        oss << "double(" << std::setprecision(9) << XPLMGetDatad(dr) << ")";
    }
    if ((types & xplmType_IntArray) != 0) {
        int count = XPLMGetDatavi(dr, nullptr, 0, 0);
        int show = std::min(count, 8);
        std::vector<int> vals(static_cast<size_t>(std::max(show, 0)));
        if (show > 0) {
            XPLMGetDatavi(dr, vals.data(), 0, show);
        }
        sep();
        oss << "int[" << count << "]={";
        for (int i = 0; i < show; ++i) {
            if (i > 0) oss << ", ";
            oss << vals[static_cast<size_t>(i)];
        }
        if (count > show) oss << ", ...";
        oss << "}";
    }
    if ((types & xplmType_FloatArray) != 0) {
        int count = XPLMGetDatavf(dr, nullptr, 0, 0);
        int show = std::min(count, 8);
        std::vector<float> vals(static_cast<size_t>(std::max(show, 0)));
        if (show > 0) {
            XPLMGetDatavf(dr, vals.data(), 0, show);
        }
        sep();
        oss << "float[" << count << "]={";
        for (int i = 0; i < show; ++i) {
            if (i > 0) oss << ", ";
            oss << std::setprecision(5) << vals[static_cast<size_t>(i)];
        }
        if (count > show) oss << ", ...";
        oss << "}";
    }
    if ((types & xplmType_Data) != 0) {
        int count = XPLMGetDatab(dr, nullptr, 0, 0);
        int show = std::min(count, 256);
        std::vector<char> bytes(static_cast<size_t>(std::max(show, 0)) + 1, '\0');
        if (show > 0) {
            XPLMGetDatab(dr, bytes.data(), 0, show);
        }
        // Extract printable C-string prefix if present
        std::string str;
        bool printable = true;
        for (int i = 0; i < show && bytes[static_cast<size_t>(i)] != '\0'; ++i) {
            unsigned char ch = static_cast<unsigned char>(bytes[static_cast<size_t>(i)]);
            if (ch < 32 || ch > 126) {
                printable = false;
                break;
            }
            str.push_back(static_cast<char>(ch));
        }
        sep();
        if (printable) {
            oss << "byte[" << count << "]=\"" << str << "\"";
        } else {
            oss << "byte[" << count << "]=<binary>";
        }
    }
    if (first) {
        oss << "<unknown type>";
    }
    if (arrayIndex >= 0) {
        oss << " (scalar; ignored [" << arrayIndex << "])";
    }

    AppendEntryInternal(oss.str(), LogSeverity::ReplOutput, false);
    return true;
}

std::string FormatLuaValue(lua_State* L, int idx, int depth) {
    int absIdx = (idx < 0) ? (lua_gettop(L) + idx + 1) : idx;
    int t = lua_type(L, absIdx);
    switch (t) {
        case LUA_TNIL:
            return "nil";
        case LUA_TBOOLEAN:
            return lua_toboolean(L, absIdx) ? "true" : "false";
        case LUA_TNUMBER: {
            double num = lua_tonumber(L, absIdx);
            char buf[64];
            if (std::floor(num) == num && std::fabs(num) < 1e15) {
                std::snprintf(buf, sizeof(buf), "%.0f", num);
            } else {
                std::snprintf(buf, sizeof(buf), "%.10g", num);
            }
            return std::string(buf);
        }
        case LUA_TSTRING: {
            size_t len = 0;
            const char* s = lua_tolstring(L, absIdx, &len);
            if (!s) return "\"\"";
            if (depth == 0) {
                return std::string(s, len);
            }
            std::string quoted = "\"";
            for (size_t i = 0; i < len && i < 80; ++i) {
                char c = s[i];
                if (c == '\n') quoted += "\\n";
                else if (c == '\r') quoted += "\\r";
                else if (c == '\t') quoted += "\\t";
                else if (c == '"') quoted += "\\\"";
                else quoted.push_back(c);
            }
            if (len > 80) quoted += "...";
            quoted += "\"";
            return quoted;
        }
        case LUA_TTABLE: {
            if (depth >= 1) {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "table(%p)", lua_topointer(L, absIdx));
                return std::string(buf);
            }
            std::ostringstream oss;
            oss << "{ ";
            constexpr int kMaxPreviewEntries = 24;
            int shown = 0;
            bool truncated = false;
            lua_pushnil(L);
            while (lua_next(L, absIdx) != 0) {
                if (shown >= kMaxPreviewEntries) {
                    truncated = true;
                    lua_pop(L, 2);
                    break;
                }
                if (shown > 0) {
                    oss << ", ";
                }
                std::string kStr = FormatLuaValue(L, -2, depth + 1);
                std::string vStr = FormatLuaValue(L, -1, depth + 1);
                oss << kStr << "=" << vStr;
                lua_pop(L, 1);
                ++shown;
            }
            if (truncated) {
                oss << ", ...";
            }
            oss << (shown > 0 ? " }" : "}");
            return oss.str();
        }
        default: {
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%s(%p)", lua_typename(L, t), lua_topointer(L, absIdx));
            return std::string(buf);
        }
    }
}

int ReplLuaPrintCapture(lua_State* L) {
    int n = lua_gettop(L);
    std::ostringstream oss;
    lua_getglobal(L, "tostring");
    for (int i = 1; i <= n; ++i) {
        if (i > 1) {
            oss << "\t";
        }
        lua_pushvalue(L, -1); // tostring
        lua_pushvalue(L, i);
        if (lua_pcall(L, 1, 1, 0) == 0) {
            const char* s = lua_tostring(L, -1);
            oss << (s ? s : "nil");
        } else {
            oss << "<tostring error>";
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1); // pop tostring
    AppendMultilineInternal(oss.str(), LogSeverity::ReplOutput, false);
    return 0;
}

int ReplTracebackHandler(lua_State* L) {
    const char* msg = lua_tostring(L, 1);
    if (!msg) {
        if (luaL_callmeta(L, 1, "__tostring") && lua_type(L, -1) == LUA_TSTRING) {
            return 1;
        }
        msg = "(error object is not a string)";
    }
    lua_getglobal(L, "debug");
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, "traceback");
        if (lua_isfunction(L, -1)) {
            lua_pushstring(L, msg);
            lua_pushinteger(L, 2);
            if (lua_pcall(L, 2, 1, 0) == 0) {
                lua_remove(L, -2); // remove debug table
                return 1;
            }
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    lua_pushstring(L, msg);
    return 1;
}

void PrintReplHelp() {
    AppendEntryInternal("Interactive Lua Prompt Commands & Shortcuts:", LogSeverity::ReplOutput, false);
    AppendEntryInternal("  =<expr>         Evaluate & pretty-print a Lua expression (e.g. =SCREEN_WIDTH, =1+2)", LogSeverity::ReplOutput, false);
    AppendEntryInternal("  path/to/dr[i]   Inspect any DataRef or array element (with or without =; works even if Lua is halted)", LogSeverity::ReplOutput, false);
    AppendEntryInternal("  <lua code>      Run any protected Lua statement (print() outputs directly here)", LogSeverity::ReplOutput, false);
    AppendEntryInternal("  :reload         Reload all Lua scripts cleanly", LogSeverity::ReplOutput, false);
    AppendEntryInternal("  :qt             List scripts currently in Scripts (Quarantine)/", LogSeverity::ReplOutput, false);
    AppendEntryInternal("  :clear          Clear the console log buffer", LogSeverity::ReplOutput, false);
    AppendEntryInternal("  :help           Show this help message", LogSeverity::ReplOutput, false);
}

void ExecuteReplCommand(const std::string& rawCmd) {
    std::string cmd = Trim(rawCmd);
    if (cmd.empty()) {
        return;
    }

    AppendEntryInternal("> " + cmd, LogSeverity::ReplInput, false);

    // Built-in meta-commands (case-insensitive -- X-Plane's VR virtual keyboard auto-capitalizes
    // typed words like ":Qt" / ":Help" / "Clear" -- and work even if Lua is halted)
    const std::string cmdLower = ToLowerAscii(cmd);
    if (cmdLower == ":help" || cmdLower == "help" || cmdLower == "?") {
        PrintReplHelp();
        return;
    }
    if (cmdLower == ":clear" || cmdLower == ":cls") {
        ClearEntriesInternal();
        return;
    }
    if (cmdLower == ":reload") {
        XPLMCommandOnce(flywithlua::MyReloadScriptsCommand);
        return;
    }
    if (cmdLower == ":qt" || cmdLower == ":quarantine") {
        RefreshQuarantinedFiles(true);
        if (gQuarantinedFiles.empty()) {
            AppendEntryInternal("Scripts (Quarantine)/ is empty.", LogSeverity::ReplOutput, false);
        } else {
            AppendEntryInternal("Quarantined scripts (" + std::to_string(gQuarantinedFiles.size()) + "):", LogSeverity::Warning, false);
            for (const auto& f : gQuarantinedFiles) {
                AppendEntryInternal("  - " + f, LogSeverity::Warning, false);
            }
        }
        return;
    }

    // Direct XPLM DataRef inspection shorthand: =sim/... or bare sim/... (works even when Lua is halted)
    bool explicitEval = (!cmd.empty() && cmd[0] == '=');
    if (explicitEval) {
        std::string rhs = Trim(cmd.substr(1));
        if (LooksLikeDataRefPath(rhs)) {
            if (TryInspectDataRef(rhs)) {
                return;
            }
            AppendEntryInternal("DataRef not found: " + rhs, LogSeverity::Error, false);
            return;
        }
    } else if (LooksLikeDataRefPath(cmd)) {
        if (TryInspectDataRef(cmd)) {
            return;
        }
    }

    lua_State* L = flywithlua::FWLLua;
    if (L == nullptr || !flywithlua::LuaIsRunning) {
        AppendEntryInternal(
            "Lua engine is currently HALTED. Click [Reload Scripts] or [Resume] first (or use =sim/... to inspect DataRefs).",
            LogSeverity::Error, false);
        return;
    }

    const int savedTop = lua_gettop(L);

    // Temporarily capture global print() into this console for the duration of this REPL call
    lua_getglobal(L, "print");
    const int savedPrintIdx = lua_gettop(L);
    lua_pushcfunction(L, ReplLuaPrintCapture);
    lua_setglobal(L, "print");

    // Suppress auto-open recursion during REPL execution
    gSuppressAutoOpen = true;

    // Compile: for `=expr`, always compile `return <expr>`. Otherwise try `return <cmd>`
    // first so bare expressions like `SCREEN_WIDTH` print their value, falling back to statement mode.
    int loadStatus = LUA_ERRSYNTAX;
    if (explicitEval) {
        std::string exprChunk = "return " + cmd.substr(1);
        loadStatus = luaL_loadbuffer(L, exprChunk.c_str(), exprChunk.size(), "=REPL");
    } else {
        std::string exprChunk = "return " + cmd;
        loadStatus = luaL_loadbuffer(L, exprChunk.c_str(), exprChunk.size(), "=REPL");
        if (loadStatus != 0) {
            lua_pop(L, 1); // pop expression syntax error
            loadStatus = luaL_loadbuffer(L, cmd.c_str(), cmd.size(), "=REPL");
        }
    }

    if (loadStatus != 0) {
        const char* err = lua_tostring(L, -1);
        AppendMultilineInternal(std::string("REPL Syntax Error: ") + (err ? err : "(unknown)"),
                                LogSeverity::Error, false);
    } else {
        // Push traceback handler underneath compiled chunk
        lua_pushcfunction(L, ReplTracebackHandler);
        const int errHandlerIdx = lua_gettop(L) - 1;
        lua_insert(L, errHandlerIdx);

        const int callBase = lua_gettop(L) - 1; // index of chunk (results start here)
        int callStatus = lua_pcall(L, 0, LUA_MULTRET, errHandlerIdx);
        if (callStatus != 0) {
            const char* err = lua_tostring(L, -1);
            AppendMultilineInternal(std::string("REPL Error: ") + (err ? err : "(unknown)"),
                                    LogSeverity::Error, false);
        } else {
            int nResults = lua_gettop(L) - callBase + 1;
            if (nResults > 0) {
                std::ostringstream oss;
                oss << "=> ";
                for (int i = 0; i < nResults; ++i) {
                    if (i > 0) oss << ", ";
                    oss << FormatLuaValue(L, callBase + i, 0);
                }
                AppendMultilineInternal(oss.str(), LogSeverity::ReplOutput, false);
            }
        }
    }

    gSuppressAutoOpen = false;

    // Restore original global print() and exact Lua stack height
    lua_pushvalue(L, savedPrintIdx);
    lua_setglobal(L, "print");
    lua_settop(L, savedTop);
}

// ----------------------------------------------------------------------------
// Native C++ ImGui Developer Console Window
// ----------------------------------------------------------------------------

WindowGeometry MakeDefaultConsoleGeometry() {
    int scrL = 0, scrT = 0, scrR = 1920, scrB = 1080;
    ImgWindow::GetMainMonitorBoundsGlobal(&scrL, &scrT, &scrR, &scrB);
    int w = 900;
    int h = 520;
    int cx = (scrL + scrR) / 2;
    int left = cx - w / 2;
    int bottom = scrB + 80;
    int top = bottom + h;
    if (top > scrT - 60) {
        top = scrT - 60;
        bottom = top - h;
    }
    return WindowGeometry(left, top, left + w, bottom);
}

class FWLDevConsoleWindow : public ImgWindow {
public:
    static constexpr int kMinConsoleWidth = 760;

    FWLDevConsoleWindow()
        : ImgWindow(
              flywithlua::LoadPersistedWindowGeometry("DevCon", MakeDefaultConsoleGeometry(), kMinConsoleWidth, 320),
              xplm_WindowDecorationSelfDecoratedResizable,
              xplm_WindowLayerFloatingWindows,
              flywithlua::imgui_mouse_cursors != 0) {
        SetWindowTitle("FlyWithLua -- Developer Console");
        flywithlua::DisableImGuiIniPersistence();
        SetWindowResizingLimits(kMinConsoleWidth, 320, 2400, 1600);
        SetUnscaledChrome(46, 187);
        SetCaptureKeyboardOnMouseFocus(!IsInVR());
        auto loadBoolPref = [](const char* key, bool& dst) {
            std::string val = flywithlua::ChromeDetail::ReadPrefFromIni(key);
            if (!val.empty()) {
                dst = (std::atoi(val.c_str()) != 0);
            }
        };
        loadBoolPref("DevConWrap", mWrapLines);
        loadBoolPref("DevConAutoScroll", mAutoScroll);
        loadBoolPref("DevConShowErrors", mShowErrors);
        loadBoolPref("DevConShowWarnings", mShowWarnings);
        loadBoolPref("DevConShowInfo", mShowInfo);
        loadBoolPref("DevConShowRepl", mShowRepl);
        loadBoolPref("DevConMultiline", mMultilineRepl);
        loadBoolPref("DevConCopyTimestamps", mCopyTimestamps);
        std::snprintf(mSearchBuf, sizeof(mSearchBuf), "%s", gPersistedSearchBuf);
        LoadReplHistoryFromDisk(mHistory);
        SetVisible(true);
    }

    ~FWLDevConsoleWindow() override = default;

    void SyncVR() {
        moveForVR();
    }

    void ProcessPendingChrome() {
        if (flywithlua::ProcessPendingWindowChromeActions("DevCon", *this, mChromeState)) {
            SetWindowTitle("FlyWithLua -- Developer Console");
        }
    }

    void SavePrefsBeforeClose() {
        std::snprintf(gPersistedSearchBuf, sizeof(gPersistedSearchBuf), "%s", mSearchBuf);
        flywithlua::SaveWindowGeometryNow("DevCon", mChromeState, *this);
    }

    void FocusPromptOnNextFrame() {
        // Never auto-capture keyboard focus in VR (avoids popping up X-Plane's giant VR keyboard)
        if (!IsInVR()) {
            mRefocusRepl = true;
        }
    }

protected:
    ImGuiWindowFlags_ beforeBegin() override {
        if (!mThemeApplied) {
            ImGui::StyleColorsCharcoal();
            mThemeApplied = true;
        }
        return flywithlua::ApplyWindowChromeStyle(*this, mChromeState);
    }

    void buildInterface() override {
        const bool inVRTop = IsInVR();
        SetCaptureKeyboardOnMouseFocus(!inVRTop);
        mVrWheelLatch.BeginFrame(inVRTop);

        ImFont* bodyFont = flywithlua::GetFontByName("Roboto-Regular-16");
        if (!bodyFont) bodyFont = flywithlua::GetFontByName("Roboto-Regular");
        if (!bodyFont) bodyFont = flywithlua::GetDefaultFont();

        ImFont* monoFont = flywithlua::GetFontByName("RobotoMono-Regular-13");
        if (!monoFont) monoFont = flywithlua::GetFontByName("RobotoMono-Regular-16");
        if (!monoFont) monoFont = flywithlua::GetFontByName("RobotoMono-Regular");
        if (!monoFont) monoFont = flywithlua::GetFontByName("ProggyForever");

        // Match 16px body chrome height so the lua> input box aligns pixel-for-pixel with lua> and [Run]/[Multi]/[Help]
        ImFont* replFont = flywithlua::GetFontByName("RobotoMono-Regular-16");
        if (!replFont) replFont = monoFont;

        if (bodyFont) {
            ImGui::PushFont(bodyFont);
        }

        ImFont* smallFont = flywithlua::GetFontByName("Roboto-Regular-13");

        // Single-click UX fix: while the lua> prompt (or Filter box) has keyboard focus,
        // ImGui keeps ActiveId set until that InputText runs later in the frame -- forcing
        // users to click TWICE on any button above it ([X], Reload, Clear, Copy, Zoom, etc.).
        // If the user left-clicks outside the focused input rect, clear ActiveId up front so
        // buttons above and beside the prompt fire immediately on the first click.
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const ImGuiID activeId = ImGui::GetActiveID();
            const ImVec2 mp = ImGui::GetMousePos();
            auto outsideRect = [&](const ImVec2& rMin, const ImVec2& rMax) {
                return (rMax.x > rMin.x && rMax.y > rMin.y) &&
                       (mp.x < rMin.x || mp.x > rMax.x || mp.y < rMin.y || mp.y > rMax.y);
            };
            if (activeId != 0 &&
                ((activeId == mReplItemId && outsideRect(mLastReplRectMin, mLastReplRectMax)) ||
                 (activeId == mSearchItemId && outsideRect(mLastSearchRectMin, mLastSearchRectMax)))) {
                ImGui::ClearActiveID();
            }
        }

        // Keep unscaled chrome dimensions exact for ImgWindow::ScaleWindowGeometry (1-line vs 4-line prompt)
        SetUnscaledChrome(46, mMultilineRepl ? 217 : 161);

        flywithlua::FWLWindowChromeConfig chromeCfg;
        chromeCfg.idPrefix = "DevCon";
        chromeCfg.title = "FlyWithLua Developer Console";
        chromeCfg.subtitle = "Live diagnostic log, quarantine control & protected Lua prompt";
        chromeCfg.showPopOut = true;
        chromeCfg.showGlass = true;
        chromeCfg.showZoom = true;
        chromeCfg.scaleWindowOnZoom = true;
        chromeCfg.compactTitleInDragBar = true;
        chromeCfg.compactInlineStatus = true;

        if (!flywithlua::BeginWindowChromeBody(
                *this,
                mChromeState,
                chromeCfg,
                []() {
                    if (flywithlua::LuaIsRunning) {
                        ImGui::Badge("LUA RUNNING", ImGui::ImGuiBadgeVariant_Success);
                    } else {
                        ImGui::Badge("LUA HALTED", ImGui::ImGuiBadgeVariant_Danger);
                    }
                    ImGui::TimedTooltip::TextMD(
                        flywithlua::LuaIsRunning
                            ? "**Lua Engine Active:** Scripts are running normally."
                            : "**Lua Engine Halted:** Fix the error below, then click **Reload Scripts** to restart cleanly.");
                },
                []() {
                    bool autoOpen = (flywithlua::dev_console_auto_open_on_error != 0);
                    if (ImGui::ToggleButton("Auto-open on error##DevConAutoOpen", &autoOpen)) {
                        flywithlua::dev_console_auto_open_on_error = autoOpen ? 1 : 0;
                        flywithlua::scu::UpdatePrefInIniFile("DevConsoleAutoOpenOnError", autoOpen ? "1" : "0");
                    }
                    ImGui::TimedTooltip::TextMD(
                        "**Auto-Open Console on Lua Error**\n\n"
                        "Automatically pops open the Developer Console whenever a `FlyWithLua Error` occurs.\n\n"
                        "*Saved as `DevConsoleAutoOpenOnError` in `fwl_prefs.ini`.*");

                    ImGui::SameLine(0.0f, 8.0f);
                    ImGui::TextDisabled("|");
                    ImGui::SameLine(0.0f, 8.0f);
                    const bool macrosOpen = flywithlua::macrobrowser::IsWindowOpen();
                    if (macrosOpen) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.40f, 0.64f, 0.85f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.26f, 0.50f, 0.78f, 0.95f));
                        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.46f, 0.72f, 1.0f, 0.85f));
                    }
                    if (ImGui::ButtonLink("Macros##DevConOpenMacros")) {
                        flywithlua::EnqueueFollowupCommand(flywithlua::MyToggleMacroBrowserCommand);
                    }
                    if (macrosOpen) {
                        ImGui::PopStyleColor(3);
                    }
                    ImGui::TimedTooltip::TextMD(
                        macrosOpen
                            ? "**FlyWithLua Macros**  <badge=success>OPEN</badge>\n\nClick to close the Macros Browser window."
                            : "**FlyWithLua Macros**  <pill bg=#555B66 fg=#F0F2F5>CLOSED</pill>\n\nClick to open the searchable Macros Browser window.");
                })) {
            flywithlua::EndWindowChromeBody();
            if (bodyFont) ImGui::PopFont();
            return;
        }

        // Snapshot counts & build filtered log entries
        size_t errCount = 0;
        size_t warnCount = 0;
        size_t replCount = 0;
        uint64_t gen = 0;
        std::vector<LogEntry> filtered;
        {
            std::lock_guard<std::mutex> lock(gLogMutex);
            errCount = gErrorCount;
            warnCount = gWarningCount;
            gen = gLogGeneration;
            filtered.reserve(gEntries.size());
            for (const auto& e : gEntries) {
                const bool isRepl = (e.severity == LogSeverity::ReplInput || e.severity == LogSeverity::ReplOutput);
                if (isRepl) ++replCount;
                if (e.severity == LogSeverity::Error && !mShowErrors) continue;
                if (e.severity == LogSeverity::Warning && !mShowWarnings) continue;
                if (e.severity == LogSeverity::Info && !mShowInfo) continue;
                if (isRepl && !mShowRepl) continue;
                if (mSearchBuf[0] != '\0' && !ContainsCaseInsensitive(e.text, mSearchBuf)) continue;
                filtered.push_back(e);
            }
        }
        const bool logChanged = (gen != mLastSeenGen);
        mLastSeenGen = gen;

        // --------------------------------------------------------------------
        // TOOLBAR ROW 1: Engine/Quarantine actions (left) + Filter box (right-aligned)
        // --------------------------------------------------------------------
        if (ImGui::ButtonLink("Reload Scripts")) {
            flywithlua::EnqueueFollowupCommand(flywithlua::MyReloadScriptsCommand);
        }
        ImGui::TimedTooltip::TextMD("**Reload All Lua Scripts**\n\nRestarts the Lua VM and reloads every script in `Scripts/`. Safe to click even when Lua is halted.");

        ImGui::SameLine();
        if (flywithlua::LuaIsRunning) {
            if (ImGui::ButtonLink("Stop Lua")) {
                gPendingAction = PendingAction::StopLua;
            }
            ImGui::TimedTooltip::TextMD("**Stop Lua Engine**\n\nPauses Lua script execution without unloading FlyWithLua.");
        } else {
            if (ImGui::ButtonLink("Resume")) {
                gPendingAction = PendingAction::ResumeLua;
            }
            ImGui::TimedTooltip::TextMD("**Try to Resume Lua Engine**\n\nClears the Lua stack and sets `LuaIsRunning = true` without reloading scripts.");
        }

        ImGui::SameLine();
        if (ImGui::ButtonLink("Debug File")) {
            gPendingAction = PendingAction::WriteDebugFile;
        }
        ImGui::TimedTooltip::TextMD("**Write Debug File**\n\nWrites `FlyWithLua_Debug.txt` in your X-Plane root folder.");

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        // Unified Quarantine control button + popup (replaces separate "No Quarantine" + "Unquarantine")
        {
            const bool noQuarantine = (flywithlua::developer_mode != 0);
            const size_t qtCount = gQuarantinedFiles.size();
            char qtBtnLabel[64];
            if (qtCount > 0) {
                std::snprintf(qtBtnLabel, sizeof(qtBtnLabel), "Quarantine (%zu)   ##QtMenuBtn", qtCount);
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.42f, 0.08f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.78f, 0.52f, 0.12f, 1.0f));
            } else if (noQuarantine) {
                std::snprintf(qtBtnLabel, sizeof(qtBtnLabel), "Quarantine: Off   ##QtMenuBtn");
                // Muted caution yellow/amber: safety guard bypassed in Developer Mode
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.46f, 0.37f, 0.10f, 0.90f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.58f, 0.47f, 0.14f, 0.96f));
            } else {
                std::snprintf(qtBtnLabel, sizeof(qtBtnLabel), "Quarantine: On   ##QtMenuBtn");
            }

            if (ImGui::ButtonLink(qtBtnLabel)) {
                ImGui::OpenPopup("##DevConQuarantinePopup");
            }
            const ImVec2 qtBtnMin = ImGui::GetItemRectMin();
            const ImVec2 qtBtnMax = ImGui::GetItemRectMax();
            const bool qtBtnHov = ImGui::IsItemHovered();
            // Crisp vector dropdown caret on right side of Quarantine button
            {
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const float cx = qtBtnMax.x - 9.0f;
                const float cy = 0.5f * (qtBtnMin.y + qtBtnMax.y) + 0.5f;
                const ImU32 caretCol = qtBtnHov ? IM_COL32(255, 255, 255, 255) : IM_COL32(220, 226, 234, 210);
                dl->AddTriangleFilled(ImVec2(cx - 3.5f, cy - 2.0f),
                                      ImVec2(cx + 3.5f, cy - 2.0f),
                                      ImVec2(cx, cy + 2.5f),
                                      caretCol);
            }
            if (qtCount > 0 || noQuarantine) {
                ImGui::PopStyleColor(2);
            }
            {
                std::ostringstream tip;
                tip << "**Script Quarantine Control**  "
                    << (noQuarantine ? "<badge=warning>OFF (Dev Mode)</badge>"
                                     : "<pill bg=#555B66 fg=#F0F2F5>ON (Auto)</pill>")
                    << "\n\nClick to toggle auto-quarantine (`DeveloperMode`) or return quarantined `.lua` files back to `Scripts/`.";
                if (qtCount > 0) {
                    tip << "\n\n**Currently quarantined (" << qtCount << "):**";
                    const size_t showN = std::min(qtCount, static_cast<size_t>(8));
                    for (size_t i = 0; i < showN; ++i) {
                        tip << "\n* `" << gQuarantinedFiles[i] << "`";
                    }
                    if (qtCount > showN) {
                        tip << "\n* *...and " << (qtCount - showN) << " more*";
                    }
                } else {
                    tip << "\n\n*(No scripts currently in Quarantine.)*";
                }
                ImGui::TimedTooltip::TextMD("%s", tip.str().c_str());
            }

            ImGui::SetNextWindowPos(ImVec2(qtBtnMin.x, qtBtnMax.y + 3.0f), ImGuiCond_Appearing);
            if (ImGui::BeginPopup("##DevConQuarantinePopup")) {
                if (ImGui::IsWindowAppearing()) {
                    ImGui::TimedTooltip::ClearActiveTooltip();
                }
                if (smallFont) ImGui::PushFont(smallFont);
                bool devNoQt = (flywithlua::developer_mode != 0);
                if (ImGui::ToggleButton("Disable auto-quarantine (Developer Mode)##QtDevMode", &devNoQt)) {
                    flywithlua::developer_mode = devNoQt ? 1 : 0;
                    SyncDeveloperModeMenu();
                    bool saved = flywithlua::scu::UpdatePrefInIniFile("DeveloperMode", devNoQt ? "1" : "0");
                    AppendEntryInternal(
                        std::string("Developer Mode (Auto-Quarantine OFF) ") +
                            (devNoQt ? "ENABLED" : "DISABLED") +
                            (saved ? " -- saved to fwl_prefs.ini." : " -- active for this session."),
                        LogSeverity::Info, false);
                }
                if (devNoQt) {
                    ImGui::TimedTooltip::TextMD(
                        "**Auto-Quarantine is Currently OFF**  <badge=warning>DEV MODE</badge>\n\n"
                        "Broken scripts stay in `Scripts/` so you can edit and hit **Reload Scripts** immediately, and reload TTS notices are silenced.\n\n"
                        "Click to turn normal auto-quarantine protection back **ON**.");
                } else {
                    ImGui::TimedTooltip::TextMD(
                        "**Auto-Quarantine is Currently ON**  <pill bg=#555B66 fg=#F0F2F5>NORMAL</pill>\n\n"
                        "Crashing scripts are automatically moved to `Scripts (Quarantine)/` so remaining scripts keep running.\n\n"
                        "Click to turn auto-quarantine **OFF** (Developer Mode) while developing or debugging scripts.");
                }
                ImGui::TextDisabled("Leaves broken scripts in Scripts/ so you can edit & reload immediately.");
                ImGui::Separator();

                char retLbl[64];
                if (qtCount > 0) {
                    std::snprintf(retLbl, sizeof(retLbl), "Return All Quarantined Scripts (%zu) & Reload", qtCount);
                } else {
                    std::snprintf(retLbl, sizeof(retLbl), "No Scripts Currently in Quarantine");
                }
                ImGui::BeginDisabled(qtCount == 0);
                if (ImGui::ButtonLink(retLbl)) {
                    gPendingAction = PendingAction::ReturnQuarantined;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndDisabled();

                if (qtCount > 0) {
                    ImGui::Spacing();
                    const size_t showN = std::min(qtCount, static_cast<size_t>(10));
                    for (size_t i = 0; i < showN; ++i) {
                        ImGui::BulletText("%s", gQuarantinedFiles[i].c_str());
                    }
                    if (qtCount > showN) {
                        ImGui::TextDisabled("...and %zu more", qtCount - showN);
                    }
                }

                ImGui::Separator();
                ImGui::TextDisabled("Changes take effect and are saved immediately to fwl_prefs.ini.");
                if (smallFont) ImGui::PopFont();
                ImGui::EndPopup();
            }
        }

        // Right-aligned display mode toggles on Row 1: (*) Auto-scroll   (*) Wrap (flush right)
        {
            const float leftEndX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
            const float rowTopY = ImGui::GetItemRectMin().y - ImGui::GetWindowPos().y;
            const float rowH = ImGui::GetItemRectSize().y;
            const float contentMaxX = ImGui::GetWindowContentRegionMax().x;

            if (smallFont) ImGui::PushFont(smallFont);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 2.0f));
            const ImGuiStyle& st = ImGui::GetStyle();
            const float fontSz = ImGui::GetFontSize();
            const float smallH = ImGui::GetFrameHeight();
            const float togScale = (ImGui::ToggleButtonDetail::GetToggleConfig().scale > 0.0f)
                                       ? ImGui::ToggleButtonDetail::GetToggleConfig().scale
                                       : 0.78f;
            const float pillH = std::floor(fontSz * togScale + 0.5f);
            const float pillW = std::floor(pillH * 1.90f + 0.5f);
            const float autoScrollW = pillW + st.ItemInnerSpacing.x + ImGui::CalcTextSize("Auto-scroll").x;
            const float wrapW = pillW + st.ItemInnerSpacing.x + ImGui::CalcTextSize("Wrap").x;
            const float rightGap = 10.0f;
            const float rightGroupW = autoScrollW + rightGap + wrapW;

            const float rx = std::max(leftEndX + 10.0f, contentMaxX - rightGroupW);
            const float centeredY = rowTopY + std::max(0.0f, (rowH - smallH) * 0.5f);
            ImGui::SameLine(rx);
            ImGui::SetCursorPosY(centeredY);

            if (ImGui::ToggleButton("Auto-scroll##DevConAutoScroll", &mAutoScroll)) {
                flywithlua::scu::UpdatePrefInIniFile("DevConAutoScroll", mAutoScroll ? "1" : "0");
            }
            ImGui::TimedTooltip::TextMD(
                "**Auto-Scroll Log**\n\n"
                "Keep the log pinned to the newest line as new messages arrive.\n\n"
                "*Saved automatically in `fwl_prefs.ini`.*");

            ImGui::SameLine(0.0f, rightGap);
            ImGui::SetCursorPosY(centeredY);
            if (ImGui::ToggleButton("Wrap##DevConWrap", &mWrapLines)) {
                flywithlua::scu::UpdatePrefInIniFile("DevConWrap", mWrapLines ? "1" : "0");
            }
            ImGui::TimedTooltip::TextMD(
                "**Wrap Long Log Lines**\n\n"
                "When **ON**, wraps long lines neatly with hanging indent under the message column (no horizontal scrollbar).\n\n"
                "*Saved automatically in `fwl_prefs.ini`.*");

            ImGui::PopStyleVar();
            if (smallFont) ImGui::PopFont();
        }

        // --------------------------------------------------------------------
        // TOOLBAR ROW 2:
        //   Left:   Filter checkboxes (13px, unified 20px row height)
        //   Middle: Readable 16px text filter box + [x] clear button (capped at 195px)
        //   Right:  [Copy All (N) / Copy (N)] [Clear] flush right
        // --------------------------------------------------------------------
        if (smallFont) ImGui::PushFont(smallFont);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 3.5f));

        char errLabel[48];
        std::snprintf(errLabel, sizeof(errLabel), "Errors (%zu)##flt_err", errCount);
        if (ImGui::CheckboxLink(errLabel, &mShowErrors)) {
            flywithlua::scu::UpdatePrefInIniFile("DevConShowErrors", mShowErrors ? "1" : "0");
        }
        ImGui::TimedTooltip::TextMD("Show or hide error lines (`FlyWithLua Error`, stack traces, prompt errors).");

        ImGui::SameLine(0.0f, 8.0f);
        char warnLabel[48];
        std::snprintf(warnLabel, sizeof(warnLabel), "Warnings (%zu)##flt_warn", warnCount);
        if (ImGui::CheckboxLink(warnLabel, &mShowWarnings)) {
            flywithlua::scu::UpdatePrefInIniFile("DevConShowWarnings", mShowWarnings ? "1" : "0");
        }
        ImGui::TimedTooltip::TextMD("Show or hide warning & quarantine notices.");

        ImGui::SameLine(0.0f, 8.0f);
        if (ImGui::CheckboxLink("Info##flt_info", &mShowInfo)) {
            flywithlua::scu::UpdatePrefInIniFile("DevConShowInfo", mShowInfo ? "1" : "0");
        }
        ImGui::TimedTooltip::TextMD("Show or hide informational log lines.");

        ImGui::SameLine(0.0f, 8.0f);
        char replLabel[48];
        std::snprintf(replLabel, sizeof(replLabel), "Console I/O (%zu)##flt_repl", replCount);
        if (ImGui::CheckboxLink(replLabel, &mShowRepl)) {
            flywithlua::scu::UpdatePrefInIniFile("DevConShowRepl", mShowRepl ? "1" : "0");
        }
        ImGui::TimedTooltip::TextMD("Show or hide commands entered in the prompt below and their responses (Lua, DataRefs, `:help`, `:qt`).");

        // Clamp active row selection to current filtered size
        const int filteredCount = static_cast<int>(filtered.size());
        if (filteredCount <= 0 || mSelStart < 0 || mSelStart >= filteredCount) {
            mSelStart = mSelEnd = mSelAnchor = -1;
        } else {
            if (mSelEnd >= filteredCount) mSelEnd = filteredCount - 1;
            if (mSelEnd < mSelStart) mSelEnd = mSelStart;
            if (mSelAnchor >= filteredCount) mSelAnchor = mSelEnd;
        }
        const bool hasSelection = (mSelStart >= 0 && mSelEnd >= mSelStart && mSelEnd < filteredCount);
        const size_t selectedCount = hasSelection ? static_cast<size_t>(mSelEnd - mSelStart + 1) : 0;

        {
            const float leftEndX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
            const float contentMaxX = ImGui::GetWindowContentRegionMax().x;
            const float fontSz = ImGui::GetFontSize();
            const ImGuiStyle& st = ImGui::GetStyle();

            char copyVisibleLabel[32];
            if (hasSelection) {
                std::snprintf(copyVisibleLabel, sizeof(copyVisibleLabel), "Copy (%zu)", selectedCount);
            } else if (!filtered.empty()) {
                std::snprintf(copyVisibleLabel, sizeof(copyVisibleLabel), "Copy All (%zu)", filtered.size());
            } else {
                std::snprintf(copyVisibleLabel, sizeof(copyVisibleLabel), "Copy All");
            }

            // Right flush pair: [Copy All (N) / Copy (N)] [Clear]
            const float copyScale = (fontSz > 0.0f) ? (fontSz / 14.0f) : 1.0f;
            const float iconW = 10.0f * copyScale;
            const float iconGap = 4.0f * copyScale;
            const float copyW = iconW + iconGap +
                                std::max(ImGui::CalcTextSize(copyVisibleLabel).x, ImGui::CalcTextSize("Copied!").x) +
                                std::max(14.0f * copyScale, st.FramePadding.x * 2.0f);
            const float copyH = ImGui::GetFrameHeight();
            const float clearLogW = ImGui::CalcTextSize("Clear").x + st.FramePadding.x * 2.0f;
            const float actionGap = 6.0f;
            const float rightGroupW = copyW + actionGap + clearLogW;
            const float rightStartX = contentMaxX - rightGroupW;

            // Middle filter text box (crisp 16px bodyFont, easy to click, capped at 195px) + [x] clear button
            const float clearTxtW = 22.0f;
            const float clearTxtGap = 3.0f;
            const float availMidW = rightStartX - (leftEndX + 10.0f) - 10.0f;
            const float filterW = std::clamp(availMidW - clearTxtW - clearTxtGap, 110.0f, 195.0f);

            ImGui::SameLine(0.0f, 10.0f);
            if (smallFont) ImGui::PopFont(); // Render filter input at crisp 16px bodyFont!
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 2.0f));
            flywithlua::DrawFilterInputWithHint(
                "##DevConSearch",
                "Filter log entries below...",
                mSearchBuf,
                sizeof(mSearchBuf),
                filterW);
            mSearchItemId = ImGui::GetItemID();
            mLastSearchRectMin = ImGui::GetItemRectMin();
            mLastSearchRectMax = ImGui::GetItemRectMax();
            ImGui::TimedTooltip::TextMD("**Filter Log Entries**\n\nType any substring to filter the visible log lines below (case-insensitive).");

            ImGui::SameLine(0.0f, clearTxtGap);
            const bool hasSearchText = (mSearchBuf[0] != '\0');
            const float filterRowH = ImGui::GetFrameHeight();
            if (flywithlua::DrawClearFilterButton(
                    "##ClearDevConSearch",
                    hasSearchText,
                    clearTxtW,
                    filterRowH,
                    "**Clear Log Text Filter**\n\nClears the filter text so all lines matching your active checkbox filters are shown.",
                    "**Clear Log Text Filter**  <pill bg=#555B66 fg=#F0F2F5>IDLE</pill>\n\nNo filter text is currently entered. Type in the box to the left to filter log lines, then click here to clear it.")) {
                mSearchBuf[0] = '\0';
            }
            ImGui::PopStyleVar();
            if (smallFont) ImGui::PushFont(smallFont);

            const float afterFilterX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
            ImGui::SameLine(std::max(afterFilterX + 8.0f, rightStartX));

            // Native ImGee v1.5.4 CopyButton with explicit custom idle tooltip + built-in "Copied!" flash
            char copyFullLabel[64];
            std::snprintf(copyFullLabel, sizeof(copyFullLabel), "%s##DevConCopyLog", copyVisibleLabel);

            std::string copyPayload;
            {
                std::ostringstream oss;
                auto appendLine = [&](const LogEntry& e, bool trailingNewline) {
                    if (e.severity == LogSeverity::Divider) {
                        if (mCopyTimestamps) {
                            oss << "--- " << e.text << " [" << e.timestamp << "] ---";
                        } else {
                            oss << "--- " << e.text << " ---";
                        }
                    } else {
                        if (mCopyTimestamps) {
                            oss << "[" << e.timestamp << "] ";
                        }
                        oss << e.text;
                    }
                    if (trailingNewline) {
                        oss << "\n";
                    }
                };
                if (hasSelection) {
                    if (selectedCount == 1) {
                        appendLine(filtered[static_cast<size_t>(mSelStart)], false);
                    } else {
                        for (int idx = mSelStart; idx <= mSelEnd; ++idx) {
                            appendLine(filtered[static_cast<size_t>(idx)], true);
                        }
                    }
                } else {
                    for (const auto& e : filtered) {
                        appendLine(e, true);
                    }
                }
                copyPayload = oss.str();
            }

            char copyTipBuf[512];
            const char* tsBadge = mCopyTimestamps
                                      ? "<badge=success>ON</badge>"
                                      : "<pill bg=#555B66 fg=#F0F2F5>OFF</pill>";
            if (hasSelection) {
                std::snprintf(
                    copyTipBuf, sizeof(copyTipBuf),
                    "**Copy Selected (%zu %s)**\n\n"
                    "Copies only the highlighted %s below. Click a selected line again or press `Esc` to clear selection.\n\n"
                    "Right-click this button to toggle timestamps: %s",
                    selectedCount,
                    selectedCount == 1 ? "line" : "lines",
                    selectedCount == 1 ? "line" : "lines",
                    tsBadge);
            } else {
                std::snprintf(
                    copyTipBuf, sizeof(copyTipBuf),
                    "**Copy All Visible Log Lines (%zu)**\n\n"
                    "Copies everything currently shown below (matching your active filters & search text, including Console I/O if checked).\n\n"
                    "*Tip:* Click any line (or `Shift+Click` a range) to select specific lines.\n"
                    "Right-click this button to toggle timestamps: %s",
                    filtered.size(),
                    tsBadge);
            }

            ImGui::CopyButton(copyFullLabel, copyPayload, 1.5f, ImVec2(copyW, copyH), copyTipBuf);
            if (ImGui::BeginPopupContextItem("##DevConCopyCtx")) {
                if (ImGui::IsWindowAppearing()) {
                    ImGui::TimedTooltip::ClearActiveTooltip();
                }
                if (ImGui::CheckboxLink("Include timestamps when copying##DevConCopyTS", &mCopyTimestamps)) {
                    flywithlua::scu::UpdatePrefInIniFile("DevConCopyTimestamps", mCopyTimestamps ? "1" : "0");
                }
                ImGui::EndPopup();
            }

            ImGui::SameLine(0.0f, actionGap);
            if (ImGui::ButtonLink("Clear")) {
                ClearEntriesInternal();
                mSelStart = mSelEnd = mSelAnchor = -1;
            }
            ImGui::TimedTooltip::TextMD("Clear the in-memory Developer Console buffer (does not affect `Log.txt`).");
        }

        ImGui::PopStyleVar();
        if (smallFont) ImGui::PopFont();

        ImGui::Separator();

        // --------------------------------------------------------------------
        // ZOOMABLE LOG VIEWPORT (Single-line Clipper OR Hanging-Indent Wrap)
        // --------------------------------------------------------------------
        // Bottom prompt bar stays at fixed 100% chrome scale (never zoomed) for predictable layout
        const float replBoxH = mMultilineRepl
                                   ? (ImGui::GetTextLineHeight() * 4.0f + ImGui::GetStyle().FramePadding.y * 2.0f)
                                   : ImGui::GetFrameHeight();
        const float footerHeight = replBoxH + ImGui::GetStyle().ItemSpacing.y + 5.0f;
        const ImGuiWindowFlags logFlags = mWrapLines ? ImGuiWindowFlags_None : ImGuiWindowFlags_HorizontalScrollbar;

        if (ImGui::BeginChild("##DevConLogRegion", ImVec2(0.0f, -footerHeight), true, logFlags)) {
            ImGui::SetWindowFontScale(mChromeState.contentZoom);
            if (monoFont) {
                ImGui::PushFont(monoFont);
            }

            auto colorForSeverity = [](LogSeverity sev) -> ImVec4 {
                switch (sev) {
                    case LogSeverity::Error:      return ImVec4(1.0f, 0.42f, 0.42f, 1.0f);
                    case LogSeverity::Warning:    return ImVec4(1.0f, 0.80f, 0.30f, 1.0f);
                    case LogSeverity::ReplInput:  return ImVec4(0.45f, 0.85f, 1.0f, 1.0f);
                    case LogSeverity::ReplOutput: return ImVec4(0.55f, 0.92f, 0.62f, 1.0f);
                    case LogSeverity::Divider:    return ImVec4(0.59f, 0.83f, 1.0f, 1.0f);
                    case LogSeverity::Info:
                    default:                      return ImVec4(0.86f, 0.88f, 0.90f, 1.0f);
                }
            };

            auto drawDividerBanner = [](ImDrawList* dl, float bandX0, float bandX1, float rowY0, float rowY1,
                                        const LogEntry& e, bool isSelected, bool isHovered) {
                char label[160];
                std::snprintf(label, sizeof(label), "%s  [%s]", e.text.c_str(), e.timestamp.c_str());
                const ImVec2 labelSz = ImGui::CalcTextSize(label);
                const float midY = 0.5f * (rowY0 + rowY1);
                const float bandW = bandX1 - bandX0;
                const float labelX = (bandW > labelSz.x + 12.0f)
                                         ? (bandX0 + 0.5f * (bandW - labelSz.x))
                                         : (bandX0 + 6.0f);
                const float labelY = midY - 0.5f * labelSz.y;

                const ImU32 bgCol = isSelected
                                        ? IM_COL32(55, 110, 185, 122)
                                        : (isHovered ? IM_COL32(62, 118, 184, 68) : IM_COL32(52, 98, 154, 42));
                const ImU32 ruleCol = isSelected
                                          ? IM_COL32(145, 205, 255, 205)
                                          : IM_COL32(105, 175, 230, 145);
                const ImU32 textCol = IM_COL32(160, 218, 255, 255);

                dl->AddRectFilled(ImVec2(bandX0, rowY0 - 1.0f), ImVec2(bandX1, rowY1 + 1.0f), bgCol, 2.0f);
                const float leftRuleEnd = labelX - 10.0f;
                const float rightRuleStart = labelX + labelSz.x + 10.0f;
                if (leftRuleEnd > bandX0 + 12.0f) {
                    dl->AddLine(ImVec2(bandX0 + 8.0f, midY), ImVec2(leftRuleEnd, midY), ruleCol, 1.5f);
                }
                if (bandX1 - 8.0f > rightRuleStart + 4.0f) {
                    dl->AddLine(ImVec2(rightRuleStart, midY), ImVec2(bandX1 - 8.0f, midY), ruleCol, 1.5f);
                }
                dl->AddText(ImVec2(labelX, labelY), textCol, label);
            };

            auto handleRowSelection = [&](int row, const LogEntry& e, bool doubleClicked) {
                if (doubleClicked) {
                    std::string clipText = (e.severity == LogSeverity::Divider)
                                               ? ("--- " + e.text + " [" + e.timestamp + "] ---")
                                               : e.text;
                    ImGui::SetClipboardText(clipText.c_str());
                    mCopiedToastTimer = 1.5f;
                    mSelStart = mSelEnd = mSelAnchor = row;
                    return;
                }
                const bool shift = ImGui::GetIO().KeyShift;
                if (shift && mSelAnchor >= 0) {
                    mSelStart = std::min(mSelAnchor, row);
                    mSelEnd = std::max(mSelAnchor, row);
                } else if (mSelStart == row && mSelEnd == row) {
                    mSelStart = mSelEnd = mSelAnchor = -1;
                } else {
                    mSelStart = mSelEnd = mSelAnchor = row;
                }
            };

            // Keyboard selection navigation ONLY when log viewport (not lua> prompt) has focus
            if (ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && filteredCount > 0) {
                const ImGuiIO& io = ImGui::GetIO();
                if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                    mSelStart = mSelEnd = mSelAnchor = -1;
                } else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
                    int next = (mSelStart < 0) ? (filteredCount - 1) : std::max(0, mSelEnd - 1);
                    if (io.KeyShift && mSelAnchor >= 0) {
                        int cur = (mSelEnd == mSelAnchor) ? std::max(0, mSelStart - 1) : std::max(0, mSelEnd - 1);
                        mSelStart = std::min(mSelAnchor, cur);
                        mSelEnd = std::max(mSelAnchor, cur);
                    } else {
                        mSelStart = mSelEnd = mSelAnchor = next;
                    }
                } else if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
                    int next = (mSelStart < 0) ? 0 : std::min(filteredCount - 1, mSelEnd + 1);
                    if (io.KeyShift && mSelAnchor >= 0) {
                        int cur = std::min(filteredCount - 1, mSelEnd + 1);
                        mSelStart = std::min(mSelAnchor, cur);
                        mSelEnd = std::max(mSelAnchor, cur);
                    } else {
                        mSelStart = mSelEnd = mSelAnchor = next;
                    }
                } else if ((io.KeyCtrl || io.KeySuper) && ImGui::IsKeyPressed(ImGuiKey_C) && mSelStart >= 0 && mSelEnd >= mSelStart) {
                    std::ostringstream oss;
                    for (int idx = mSelStart; idx <= mSelEnd && idx < filteredCount; ++idx) {
                        const auto& e = filtered[static_cast<size_t>(idx)];
                        if (e.severity == LogSeverity::Divider) {
                            if (mCopyTimestamps) {
                                oss << "--- " << e.text << " [" << e.timestamp << "] ---";
                            } else {
                                oss << "--- " << e.text << " ---";
                            }
                        } else {
                            if (mCopyTimestamps) {
                                oss << "[" << e.timestamp << "] ";
                            }
                            oss << e.text;
                        }
                        if (mSelStart != mSelEnd) {
                            oss << "\n";
                        }
                    }
                    ImGui::SetClipboardText(oss.str().c_str());
                    mCopiedToastTimer = 1.5f;
                }
            }

            if (filtered.empty()) {
                ImGui::TextDisabled("(No matching log entries -- type :help in the Lua prompt below to get started)");
            } else if (mWrapLines) {
                // 2-column borderless table gives pixel-perfect hanging indent + full-row selection highlight
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 logClipMin = dl->GetClipRectMin();
                const ImVec2 logClipMax = dl->GetClipRectMax();
                const float winLeft = ImGui::GetWindowPos().x;
                const float winRight = winLeft + ImGui::GetWindowWidth();
                const float lineH = ImGui::GetTextLineHeight();
                const bool logHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
                if (ImGui::BeginTable("##DevConWrapTbl", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX)) {
                    ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed);
                    ImGui::TableSetupColumn("Msg", ImGuiTableColumnFlags_WidthStretch);
                    for (int row = 0; row < filteredCount; ++row) {
                        const LogEntry& e = filtered[static_cast<size_t>(row)];
                        const bool isSelected = (mSelStart >= 0 && row >= mSelStart && row <= mSelEnd);
                        ImGui::TableNextRow();

                        if (e.severity == LogSeverity::Divider) {
                            ImGui::TableSetColumnIndex(0);
                            const float rowY0 = ImGui::GetCursorScreenPos().y;
                            ImGui::Dummy(ImVec2(0.0f, lineH));

                            ImGui::TableSetColumnIndex(1);
                            ImGui::PushID(row);
                            ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, lineH));
                            const float rowY1 = rowY0 + lineH;
                            const bool rowHovered = logHovered &&
                                                    ImGui::IsMouseHoveringRect(ImVec2(winLeft, rowY0), ImVec2(winRight, rowY1));
                            dl->PushClipRect(logClipMin, logClipMax, false);
                            drawDividerBanner(dl, logClipMin.x + 2.0f, logClipMax.x - 2.0f, rowY0, rowY1,
                                              e, isSelected, rowHovered);
                            dl->PopClipRect();
                            if (rowHovered) {
                                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                                    handleRowSelection(row, e, true);
                                } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                                    handleRowSelection(row, e, false);
                                }
                            }
                            ImGui::PopID();
                            continue;
                        }

                        ImGui::TableSetColumnIndex(0);
                        const float rowY0 = ImGui::GetCursorScreenPos().y;
                        ImGui::TextDisabled("[%s]", e.timestamp.c_str());

                        ImGui::TableSetColumnIndex(1);
                        ImGui::PushID(row);
                        ImGui::PushStyleColor(ImGuiCol_Text, colorForSeverity(e.severity));
                        ImGui::TextWrapped("%s", e.text.c_str());
                        ImGui::PopStyleColor();
                        const float rowY1 = ImGui::GetItemRectMax().y;
                        const bool rowHovered = logHovered &&
                                                ImGui::IsMouseHoveringRect(ImVec2(winLeft, rowY0), ImVec2(winRight, rowY1));
                        if (isSelected) {
                            // Visually match what gets copied: full row when Copy Timestamps is ON, message column only when OFF
                            ImGui::TableSetBgColor(
                                mCopyTimestamps ? ImGuiTableBgTarget_RowBg1 : ImGuiTableBgTarget_CellBg,
                                IM_COL32(55, 110, 185, 115));
                        } else if (rowHovered) {
                            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, IM_COL32(255, 255, 255, 22));
                        }
                        if (rowHovered) {
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                                handleRowSelection(row, e, true);
                            } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                                handleRowSelection(row, e, false);
                            }
                        }
                        ImGui::PopID();
                    }
                    ImGui::EndTable();
                }
            } else {
                // Match the exact same crisp blue selection & timestamp-inclusion visual as Wrap ON mode
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.22f, 0.43f, 0.73f, 0.48f));
                ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.22f, 0.43f, 0.73f, 0.65f));
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 logClipMin = dl->GetClipRectMin();
                const ImVec2 logClipMax = dl->GetClipRectMax();
                const float lineH = ImGui::GetTextLineHeight();
                ImGuiListClipper clipper;
                clipper.Begin(filteredCount);
                while (clipper.Step()) {
                    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                        const LogEntry& e = filtered[static_cast<size_t>(row)];
                        const bool isSelected = (mSelStart >= 0 && row >= mSelStart && row <= mSelEnd);
                        ImGui::PushID(row);
                        if (e.severity == LogSeverity::Divider) {
                            const float rowY0 = ImGui::GetCursorScreenPos().y;
                            const float rowY1 = rowY0 + lineH;
                            // Exact lineH height keeps ImGuiListClipper calculations 100% uniform
                            ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
                            ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0, 0, 0, 0));
                            ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0, 0, 0, 0));
                            if (ImGui::Selectable("##DevConDivider", isSelected,
                                                  ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_SpanAllColumns,
                                                  ImVec2(0.0f, lineH))) {
                                handleRowSelection(row, e, ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left));
                            }
                            ImGui::PopStyleColor(3);
                            const bool rowHovered = ImGui::IsItemHovered();
                            drawDividerBanner(dl, logClipMin.x + 2.0f, logClipMax.x - 2.0f, rowY0, rowY1,
                                              e, isSelected, rowHovered);
                            if (rowHovered) {
                                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                            }
                            ImGui::PopID();
                            continue;
                        }
                        const ImVec2 tsPos = ImGui::GetCursorScreenPos();
                        char tsBuf[24];
                        std::snprintf(tsBuf, sizeof(tsBuf), "[%s]", e.timestamp.c_str());
                        const ImVec2 tsSz = ImGui::CalcTextSize(tsBuf);
                        if (isSelected && mCopyTimestamps) {
                            // Extend the blue selection highlight seamlessly across the timestamp prefix
                            dl->AddRectFilled(
                                ImVec2(tsPos.x - 2.0f, tsPos.y),
                                ImVec2(tsPos.x + tsSz.x + 6.0f, tsPos.y + tsSz.y),
                                IM_COL32(56, 110, 186, 122));
                        }
                        ImGui::TextDisabled("%s", tsBuf);
                        ImGui::SameLine(0.0f, 6.0f);
                        ImGui::PushStyleColor(
                            ImGuiCol_HeaderHovered,
                            isSelected ? ImVec4(0.26f, 0.49f, 0.80f, 0.58f) : ImVec4(1.0f, 1.0f, 1.0f, 0.09f));
                        ImGui::PushStyleColor(ImGuiCol_Text, colorForSeverity(e.severity));
                        if (ImGui::Selectable(e.text.c_str(), isSelected, ImGuiSelectableFlags_AllowDoubleClick)) {
                            handleRowSelection(row, e, ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left));
                        }
                        ImGui::PopStyleColor(2);
                        if (ImGui::IsItemHovered()) {
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                        }
                        ImGui::PopID();
                    }
                }
                ImGui::PopStyleColor(2);
            }

            if (mAutoScroll && (logChanged || ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 8.0f)) {
                ImGui::SetScrollHereY(1.0f);
            }

            if (monoFont) {
                ImGui::PopFont();
            }
            ImGui::SetWindowFontScale(1.0f);
        }
        ImGui::EndChild();

        // --------------------------------------------------------------------
        // BOTTOM DOCKED PROTECTED LUA PROMPT (1-Line or Zip-Open Multiline)
        // --------------------------------------------------------------------
        ImGui::Separator();

        if (mCopiedToastTimer > 0.0f) {
            mCopiedToastTimer -= ImGui::GetIO().DeltaTime;
        }

        ImGui::AlignTextToFramePadding();
        if (flywithlua::LuaIsRunning) {
            ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "lua>");
        } else {
            ImGui::TextDisabled("halted>");
        }
        ImGui::SameLine();

        const bool inVR = IsInVR();
        const bool showHistArrows = inVR;
        const bool showRunBtn = mMultilineRepl || inVR;
        const float promptBtnH = ImGui::GetFrameHeight();
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        const float clusterGap = 2.0f;
        const float clearReplW = 22.0f;
        const float histBtnW = 22.0f;
        const float promptClusterW = clusterGap + clearReplW + (showHistArrows ? (2.0f * (clusterGap + histBtnW)) : 0.0f);
        const float actionSlotW = showRunBtn ? 68.0f : (promptBtnH - 2.0f);
        // Associate [x] (+ VR [Up]/[Down] or borderless (i)) tightly with the input box and give generous
        // breathing room (16px right gap) before the Multi toggle in 2D 1-line mode.
        const float gapBeforeAction = showRunBtn ? spacing : 4.0f;
        const float gapAfterAction = showRunBtn ? spacing : 16.0f;
        const float fontSzBody = ImGui::GetFontSize();
        const float togScaleBody = (ImGui::ToggleButtonDetail::GetToggleConfig().scale > 0.0f)
                                       ? ImGui::ToggleButtonDetail::GetToggleConfig().scale
                                       : 0.78f;
        const float multiPillH = std::floor(fontSzBody * togScaleBody + 0.5f);
        const float multiPillW = std::floor(multiPillH * 1.90f + 0.5f);
        const float multiToggleW = multiPillW + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize("Multi").x;
        const float helpBtnWidth = 54.0f;
        const float inputWidth = std::max(
            140.0f,
            ImGui::GetContentRegionAvail().x - promptClusterW - gapBeforeAction - actionSlotW - gapAfterAction - multiToggleW - spacing - helpBtnWidth);

        bool submitted = false;
        ImVec2 replRectMin(0.0f, 0.0f);
        ImVec2 replRectMax(0.0f, 0.0f);
        if (replFont) {
            ImGui::PushFont(replFont);
        }
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.60f, 0.66f, 0.76f, 0.85f));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.14f, 0.17f, 0.22f, 0.94f));
        if (mRefocusRepl) {
            if (!inVR) {
                ImGui::SetKeyboardFocusHere();
            }
            mRefocusRepl = false;
        }
        if (mMultilineRepl) {
            mVrWheelLatch.Reset();
            ImGui::InputTextMultiline(
                "##DevConReplMulti",
                mReplBuf,
                sizeof(mReplBuf),
                ImVec2(inputWidth, replBoxH),
                ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_CallbackAlways,
                &FWLDevConsoleWindow::ReplHistoryCallbackStub,
                this);
            mReplItemId = ImGui::GetItemID();
            replRectMin = ImGui::GetItemRectMin();
            replRectMax = ImGui::GetItemRectMax();
            mLastReplRectMin = replRectMin;
            mLastReplRectMax = replRectMax;
            if (ImGui::IsItemActive()) {
                const ImGuiIO& io = ImGui::GetIO();
                if ((io.KeyCtrl || io.KeySuper) &&
                    (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))) {
                    submitted = true;
                }
            }
        } else {
            ImGui::SetNextItemWidth(inputWidth);
            submitted = ImGui::InputText(
                "##DevConReplInput",
                mReplBuf,
                sizeof(mReplBuf),
                ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackAlways,
                &FWLDevConsoleWindow::ReplHistoryCallbackStub,
                this);
            mReplItemId = ImGui::GetItemID();
            replRectMin = ImGui::GetItemRectMin();
            replRectMax = ImGui::GetItemRectMax();
            mLastReplRectMin = replRectMin;
            mLastReplRectMax = replRectMax;

            // Mouse-wheel / VR thumbstick history stepping ("thumbstickin' roll-up")
            // with forgiving VR capture halo so wrist drift never slips off onto the log above.
            const float wheel = mVrWheelLatch.EndItem(
                inVR,
                replRectMin,
                replRectMax,
                ImGui::IsItemHovered(),
                !mHistory.empty());
            if (std::fabs(wheel) > 0.001f) {
                // Wheel UP (> 0) -> older history (same as Up arrow); wheel DOWN (< 0) -> newer / empty
                const int delta = (wheel > 0.0f) ? -1 : 1;
                if (ImGui::IsItemActive()) {
                    mPendingHistoryDelta += delta;
                } else {
                    StepHistory(delta, false);
                }
            }
        }
        ImGui::PopStyleColor(2);
        if (replFont) {
            ImGui::PopFont();
        }

        // Draw crisp 1-step-smaller monospace hint + inline [Up] keycap when 1-line prompt is empty
        if (!mMultilineRepl && mReplBuf[0] == '\0' && replRectMax.x > replRectMin.x) {
            ImFont* hf = replFont ? replFont : monoFont;
            if (hf) ImGui::PushFont(hf);
            const float hfSize = 14.5f;
            const ImGuiStyle& st = ImGui::GetStyle();
            const ImVec2 clipMin(replRectMin.x + st.FramePadding.x, replRectMin.y + 1.0f);
            const ImVec2 clipMax(replRectMax.x - st.FramePadding.x, replRectMax.y - 1.0f);
            const float textY = std::floor(0.5f * (replRectMin.y + replRectMax.y - hfSize) + 0.5f);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImU32 hintCol = IM_COL32(172, 184, 202, 188);
            const char* part1 = "Run Lua, =expr, path/to/dr[i], or :help (";
            const char* part2 = " for history)";
            const ImVec2 p1Sz = ImGui::GetFont()->CalcTextSizeA(hfSize, FLT_MAX, 0.0f, part1);

            dl->PushClipRect(clipMin, clipMax, true);
            float curX = clipMin.x;
            dl->AddText(ImGui::GetFont(), hfSize, ImVec2(curX, textY), hintCol, part1);
            curX += p1Sz.x + 2.0f;

            // Compact ImGee-style 3D [arrow-up] keycap matching <kbd>↑</kbd> in the (i) tooltip.
            // Integer-snap kMin.x and use an odd width (19px) with an odd icon size (11px) so
            // the arrow shaft center (kMin.x + 9.5) sits dead-center between the 1px borders.
            const float iconSz = 11.0f;
            const float kPadX = 4.0f;
            const float kPadY = 2.5f;
            const float kBevel = 1.0f;
            const float kW = iconSz + kPadX * 2.0f; // 19.0f (odd)
            const float kH = std::floor(iconSz + kPadY * 2.0f + kBevel + 0.5f); // 17.0f
            const float kX = std::floor(curX + 0.5f);
            const float kY = std::floor(0.5f * (replRectMin.y + replRectMax.y - kH) + 0.5f);
            const ImVec2 kMin(kX, kY);
            const ImVec2 kMax(kX + kW, kY + kH);
            dl->AddRectFilled(ImVec2(kMin.x, kMin.y + kBevel), kMax, IM_COL32(16, 18, 24, 175), 3.0f);
            dl->AddRectFilled(kMin, ImVec2(kMax.x, kMax.y - kBevel), IM_COL32(46, 51, 62, 185), 3.0f);
            dl->AddRect(kMin, ImVec2(kMax.x, kMax.y - kBevel), IM_COL32(124, 136, 156, 165), 3.0f, 1.0f, ImDrawFlags_None);
            const float iconX = kMin.x + kPadX;
            const float iconY = kMin.y + 0.5f * ((kH - kBevel) - iconSz);
            ImGui::DrawVectorIcon(dl, ImVec2(iconX, iconY), iconSz, hintCol, "arrow-up");

            curX += kW + 2.0f;
            dl->AddText(ImGui::GetFont(), hfSize, ImVec2(curX, textY), hintCol, part2);
            dl->PopClipRect();
            if (hf) ImGui::PopFont();
        }

        // Inline prompt cluster immediately right of input box:
        // - Always show [x] Clear (matches Filter [x] above; preserves history).
        // - In VR only, also show [Up] / [Down] history buttons (never reclaiming keyboard focus
        //   so X-Plane's giant VR keyboard doesn't pop up during wand-driven history recall).
        ImGui::SameLine(0.0f, clusterGap);
        const bool hasReplText = (mReplBuf[0] != '\0' || mHistoryPos != -1);
        if (flywithlua::DrawClearFilterButton(
                "##ClearDevConRepl",
                hasReplText,
                clearReplW,
                promptBtnH,
                "**Clear Prompt Input**\n\nClears the current input line and resets back to a fresh prompt (saved command history is preserved).",
                "**Clear Prompt Input**  <pill bg=#555B66 fg=#F0F2F5>EMPTY</pill>\n\nThe prompt is already empty.")) {
            mReplBuf[0] = '\0';
            mHistoryPos = -1;
            if (!inVR) {
                mRefocusRepl = true;
                mMoveCursorToEnd = true;
            }
        }

        if (showHistArrows) {
            auto drawHistoryArrowBtn = [&](const char* id, const char* iconName, bool canStep, const char* activeTip, const char* idleTip) -> bool {
                const bool isDisabled = !canStep;
                bool clicked = false;
                if (isDisabled) {
                    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.42f);
                    ImGui::Button(id, ImVec2(histBtnW, promptBtnH));
                    ImGui::PopStyleVar();
                } else {
                    clicked = ImGui::ButtonLink(id, ImVec2(histBtnW, promptBtnH));
                }
                const ImVec2 bMin = ImGui::GetItemRectMin();
                const ImVec2 bMax = ImGui::GetItemRectMax();
                const bool hov = ImGui::IsItemHovered();
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const float iconSz = std::max(10.0f, std::floor(std::min(histBtnW, promptBtnH) * 0.50f));
                const float ix = std::floor(0.5f * (bMin.x + bMax.x - iconSz) + 0.5f);
                const float iy = std::floor(0.5f * (bMin.y + bMax.y - iconSz) + 0.5f);
                ImVec4 txtCol = ImGui::GetStyleColorVec4(ImGuiCol_Text);
                if (isDisabled) {
                    txtCol.w *= 0.45f;
                } else if (!hov) {
                    txtCol.w *= 0.88f;
                }
                ImGui::DrawVectorIcon(dl, ImVec2(ix, iy), iconSz, ImGui::ColorConvertFloat4ToU32(txtCol), iconName);
                ImGui::TimedTooltip::TextMD("%s", isDisabled ? idleTip : activeTip);
                return clicked;
            };

            ImGui::SameLine(0.0f, clusterGap);
            const bool canStepOlder = !mHistory.empty() && mHistoryPos != 0;
            if (drawHistoryArrowBtn(
                    "##DevConHistUp",
                    "arrow-up",
                    canStepOlder,
                    "**Previous Command** (<kbd>\xE2\x86\x91</kbd>)\n\nRecalls the previous command from persistent history without opening the VR keyboard.",
                    mHistory.empty()
                        ? "**Previous Command** (<kbd>\xE2\x86\x91</kbd>)  <pill bg=#555B66 fg=#F0F2F5>EMPTY</pill>\n\nNo saved commands in history yet."
                        : "**Previous Command** (<kbd>\xE2\x86\x91</kbd>)  <pill bg=#555B66 fg=#F0F2F5>OLDEST</pill>\n\nAlready at the oldest entry in command history.")) {
                StepHistory(-1);
            }

            ImGui::SameLine(0.0f, clusterGap);
            const bool canStepNewer = (mHistoryPos != -1);
            if (drawHistoryArrowBtn(
                    "##DevConHistDown",
                    "arrow-down",
                    canStepNewer,
                    "**Next Command** (<kbd>\xE2\x86\x93</kbd>)\n\nSteps forward to a newer command in history (or returns to a fresh empty prompt).",
                    "**Next Command** (<kbd>\xE2\x86\x93</kbd>)  <pill bg=#555B66 fg=#F0F2F5>NEWEST</pill>\n\nAlready at the newest prompt line.")) {
                StepHistory(+1);
            }
        }

        ImGui::SameLine(0.0f, gapBeforeAction);
        if (showRunBtn) {
            // Multiline mode OR VR 1-line mode: crisp vector Return-arrow [ ↵ Run ] button
            if (ImGui::ButtonLink("##DevConRunBtn", ImVec2(actionSlotW, promptBtnH))) {
                submitted = true;
            }
            const ImVec2 bMin = ImGui::GetItemRectMin();
            const ImVec2 bMax = ImGui::GetItemRectMax();
            const bool bHov = ImGui::IsItemHovered();
            {
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 lblSz = ImGui::CalcTextSize("Run");
                const float arrowW = 11.0f;
                const float gap = 5.0f;
                const float startX = bMin.x + (bMax.x - bMin.x - (arrowW + gap + lblSz.x)) * 0.5f;
                const float cy = 0.5f * (bMin.y + bMax.y);
                const ImU32 col = bHov ? IM_COL32(255, 255, 255, 255) : IM_COL32(230, 236, 242, 235);
                // Vector carriage-return glyph (down-then-left with arrowhead)
                const ImVec2 shaft[3] = {
                    ImVec2(startX + arrowW - 1.0f, cy - 4.0f),
                    ImVec2(startX + arrowW - 1.0f, cy + 2.0f),
                    ImVec2(startX + 1.5f, cy + 2.0f)
                };
                dl->AddPolyline(shaft, 3, col, 0, 1.5f);
                dl->AddTriangleFilled(
                    ImVec2(startX, cy + 2.0f),
                    ImVec2(startX + 4.0f, cy - 1.0f),
                    ImVec2(startX + 4.0f, cy + 5.0f),
                    col);
                dl->AddText(ImVec2(startX + arrowW + gap, bMin.y + (bMax.y - bMin.y - lblSz.y) * 0.5f), col, "Run");
            }
            ImGui::TimedTooltip::TextMD(
                "%s",
                mMultilineRepl
                    ? "**Run Multiline Lua Block** (<kbd>Ctrl+Enter</kbd> / <kbd>Cmd+Enter</kbd>)\n\nExecutes safely via `lua_pcall` -- syntax or runtime errors print in red and **never** halt Lua or quarantine scripts."
                    : "**Run Lua Prompt** (<kbd>Enter</kbd>)\n\nExecutes the prompt line safely via `lua_pcall` without needing a keyboard -- syntax or runtime errors print in red and **never** halt Lua or quarantine scripts.");
        } else {
            // Single-line mode: clean borderless circular (i) icon hugging the input box
            // (click toggles tooltip ON/OFF immediately!)
            const ImVec2 pMin = ImGui::GetCursorScreenPos();
            const ImVec2 pMax(pMin.x + actionSlotW, pMin.y + promptBtnH);
            ImGui::InvisibleButton("##DevConPromptInfoPill", ImVec2(actionSlotW, promptBtnH));
            ImGui::Detail::RegisterItemTooltipToggle(true);
            const bool infoHov = ImGui::IsItemHovered();
            if (infoHov) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            {
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const float cx = std::floor(0.5f * (pMin.x + pMax.x)) + 0.5f;
                const float cy = std::floor(0.5f * (pMin.y + pMax.y)) + 0.5f;
                const float r = std::max(6.5f, std::floor(promptBtnH * 0.34f));

                if (infoHov) {
                    dl->AddCircleFilled(ImVec2(cx, cy), r + 2.5f, IM_COL32(130, 175, 240, 55), 24);
                }
                // Crisp circular (i) badge without outer rectangular frame
                dl->AddCircleFilled(ImVec2(cx, cy), r, infoHov ? IM_COL32(255, 255, 255, 255) : IM_COL32(216, 224, 236, 225), 24);
                dl->AddCircleFilled(ImVec2(cx, cy - r * 0.42f), std::max(1.1f, r * 0.16f), IM_COL32(30, 34, 42, 255), 12);
                dl->AddRectFilled(
                    ImVec2(cx - r * 0.15f, cy - r * 0.12f),
                    ImVec2(cx + r * 0.15f, cy + r * 0.52f),
                    IM_COL32(30, 34, 42, 255),
                    0.5f);
            }
            ImGui::TimedTooltip::TextMD(
                "**Protected Lua Prompt** (Press <kbd>Enter</kbd> to Run)\n\n"
                "Everything typed here executes safely inside `lua_pcall` -- syntax or runtime errors print in red and **never** halt Lua or move scripts to Quarantine.\n\n"
                "* Press <kbd>Enter</kbd> to run (toggle **Multi** for a 4-line editor)\n"
                "* Press <kbd>\xE2\x86\x91</kbd> / <kbd>\xE2\x86\x93</kbd> (or scroll wheel over prompt) for persistent command history\n"
                "* Type `=expr` or any `path/to/dataref[i]` to inspect values directly (even when Lua is halted)");
        }

        ImGui::SameLine(0.0f, gapAfterAction);
        if (ImGui::ToggleButton("Multi##ToggleMulti", &mMultilineRepl)) {
            flywithlua::scu::UpdatePrefInIniFile("DevConMultiline", mMultilineRepl ? "1" : "0");
            if (!inVR) {
                mRefocusRepl = true;
            }
        }
        ImGui::TimedTooltip::TextMD(
            mMultilineRepl
                ? "**Multiline Editor Mode**  <badge=success>ON</badge>\n\n4-line Lua editor (`Enter` adds newlines; click **Run** or press `Ctrl/Cmd+Enter` to execute). Toggle OFF to return to 1-line mode."
                : "**Multiline Editor Mode**  <pill bg=#555B66 fg=#F0F2F5>OFF</pill>\n\nSingle-line mode (<kbd>Enter</kbd> executes, <kbd>\xE2\x86\x91</kbd>/<kbd>\xE2\x86\x93</kbd> recalls history). Toggle ON to expand into a 4-line Lua editor.");

        ImGui::SameLine();
        if (replFont) ImGui::PushFont(replFont);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.85f, 1.0f, 1.0f));
        if (ImGui::ButtonLink(":help##DevConHelpCmd", ImVec2(helpBtnWidth, promptBtnH))) {
            ExecuteReplCommand(":help");
        }
        ImGui::PopStyleColor();
        if (replFont) ImGui::PopFont();
        ImGui::TimedTooltip::TextMD(
            "**Run `:help`**\n\nInjects `:help` into the console above to list prompt shortcuts (`=expr`, `path/to/dr[i]`, `:reload`, `:qt`, `:clear`).");

        if (submitted) {
            std::string cmd = Trim(mReplBuf);
            if (!cmd.empty()) {
                if (mHistory.empty() || mHistory.back() != cmd) {
                    mHistory.push_back(cmd);
                    if (mHistory.size() > kMaxReplHistory) {
                        mHistory.erase(mHistory.begin());
                    }
                    SaveReplHistoryToDisk(mHistory);
                }
                mHistoryPos = -1;
                gPendingReplCommand = cmd;
            }
            mReplBuf[0] = '\0';
            if (!inVR) {
                mRefocusRepl = true;
            }
        }

        flywithlua::EndWindowChromeBody();

        if (bodyFont) {
            ImGui::PopFont();
        }
    }

private:
    void StepHistory(int delta, bool refocusIn2D = true) {
        if (mHistory.empty()) {
            return;
        }
        const int prevPos = mHistoryPos;
        if (delta < 0) {
            if (mHistoryPos == -1) {
                mHistoryPos = static_cast<int>(mHistory.size()) - 1;
            } else if (mHistoryPos > 0) {
                --mHistoryPos;
            }
        } else if (delta > 0) {
            if (mHistoryPos != -1) {
                if (++mHistoryPos >= static_cast<int>(mHistory.size())) {
                    mHistoryPos = -1;
                }
            }
        }
        if (prevPos != mHistoryPos) {
            if (mHistoryPos >= 0) {
                const std::string& raw = mHistory[static_cast<size_t>(mHistoryPos)];
                const std::string text = mMultilineRepl ? raw : CollapseNewlinesToSpaces(raw);
                std::snprintf(mReplBuf, sizeof(mReplBuf), "%s", text.c_str());
            } else {
                mReplBuf[0] = '\0';
            }
            if (refocusIn2D && !IsInVR()) {
                mRefocusRepl = true;
                mMoveCursorToEnd = true;
            }
        }
    }

    static int ReplHistoryCallbackStub(ImGuiInputTextCallbackData* data) {
        auto* self = static_cast<FWLDevConsoleWindow*>(data->UserData);
        return self ? self->HandleReplHistory(data) : 0;
    }

    int HandleReplHistory(ImGuiInputTextCallbackData* data) {
        if (data->EventFlag == ImGuiInputTextFlags_CallbackAlways) {
            if (mPendingHistoryDelta != 0 && !mHistory.empty()) {
                const int delta = mPendingHistoryDelta;
                mPendingHistoryDelta = 0;
                const int prevPos = mHistoryPos;
                if (delta < 0) {
                    if (mHistoryPos == -1) {
                        mHistoryPos = static_cast<int>(mHistory.size()) - 1;
                    } else {
                        mHistoryPos = std::max(0, mHistoryPos + delta);
                    }
                } else if (delta > 0 && mHistoryPos != -1) {
                    mHistoryPos += delta;
                    if (mHistoryPos >= static_cast<int>(mHistory.size())) {
                        mHistoryPos = -1;
                    }
                }
                if (prevPos != mHistoryPos) {
                    std::string text;
                    if (mHistoryPos >= 0) {
                        text = CollapseNewlinesToSpaces(mHistory[static_cast<size_t>(mHistoryPos)]);
                    }
                    data->DeleteChars(0, data->BufTextLen);
                    data->InsertChars(0, text.c_str());
                    data->CursorPos = data->BufTextLen;
                    data->SelectionStart = data->BufTextLen;
                    data->SelectionEnd = data->BufTextLen;
                }
            }
            if (mMoveCursorToEnd) {
                data->CursorPos = data->BufTextLen;
                data->SelectionStart = data->BufTextLen;
                data->SelectionEnd = data->BufTextLen;
                mMoveCursorToEnd = false;
            }
            return 0;
        }
        if (data->EventFlag != ImGuiInputTextFlags_CallbackHistory || mHistory.empty()) {
            return 0;
        }
        const int prevPos = mHistoryPos;
        if (data->EventKey == ImGuiKey_UpArrow) {
            if (mHistoryPos == -1) {
                mHistoryPos = static_cast<int>(mHistory.size()) - 1;
            } else if (mHistoryPos > 0) {
                --mHistoryPos;
            }
        } else if (data->EventKey == ImGuiKey_DownArrow) {
            if (mHistoryPos != -1) {
                if (++mHistoryPos >= static_cast<int>(mHistory.size())) {
                    mHistoryPos = -1;
                }
            }
        }

        if (prevPos != mHistoryPos) {
            std::string text;
            if (mHistoryPos >= 0) {
                text = CollapseNewlinesToSpaces(mHistory[static_cast<size_t>(mHistoryPos)]);
            }
            data->DeleteChars(0, data->BufTextLen);
            data->InsertChars(0, text.c_str());
        }
        return 0;
    }

    bool mThemeApplied = false;
    flywithlua::FWLWindowChromeState mChromeState;
    bool mShowErrors = true;
    bool mShowWarnings = true;
    bool mShowInfo = true;
    bool mShowRepl = true;
    bool mWrapLines = false;
    bool mAutoScroll = true;
    bool mMultilineRepl = false;
    bool mCopyTimestamps = false;
    bool mRefocusRepl = false;
    bool mMoveCursorToEnd = false;
    int mPendingHistoryDelta = 0;
    ImGuiID mReplItemId = 0;
    ImVec2 mLastReplRectMin = ImVec2(0.0f, 0.0f);
    ImVec2 mLastReplRectMax = ImVec2(0.0f, 0.0f);
    ImGuiID mSearchItemId = 0;
    ImVec2 mLastSearchRectMin = ImVec2(0.0f, 0.0f);
    ImVec2 mLastSearchRectMax = ImVec2(0.0f, 0.0f);
    flywithlua::FWLVrWheelLatch mVrWheelLatch;
    uint64_t mLastSeenGen = 0;
    float mCopiedToastTimer = 0.0f;
    int mSelStart = -1;
    int mSelEnd = -1;
    int mSelAnchor = -1;

    char mSearchBuf[128] = {};
    char mReplBuf[4096] = {};
    std::vector<std::string> mHistory;
    int mHistoryPos = -1;
};

std::shared_ptr<FWLDevConsoleWindow> gConsoleWindow;

} // namespace

// ----------------------------------------------------------------------------
// Public API
// ----------------------------------------------------------------------------

void AppendLog(const std::string& message) {
    LogSeverity sev = ClassifyMessage(message);
    AppendMultilineInternal(message, sev, true);
}

void AppendReloadDivider(int runNumber) {
    AppendEntryInternal(
        "Scripts Reloaded (Run #" + std::to_string(runNumber) + ")",
        LogSeverity::Divider,
        false);
}

void OnPluginEnable() {
    gPendingAction = PendingAction::None;
    gPendingReplCommand.clear();
    gPendingAutoOpen = false;
    gLastQuarantineScanTime = -100.0;
    SyncMenuCheckmark();
}

void OpenWindow() {
    if (!ImgWindow::sFontAtlas) {
        return;
    }
    RefreshQuarantinedFiles(true);
    if (!gConsoleWindow) {
        ScopedRestoreImGuiContext restore;
        gConsoleWindow = std::make_shared<FWLDevConsoleWindow>();
    } else {
        gConsoleWindow->SetVisible(true);
        gConsoleWindow->BringWindowToFront();
    }
    SyncMenuCheckmark();
}

void OpenWindowAndFocusPrompt() {
    OpenWindow();
    if (gConsoleWindow) {
        gConsoleWindow->FocusPromptOnNextFrame();
    }
}

void AppendLegacyEnterCodeNotice() {
    // Explain the redirect from legacy "Enter a line of code" directly in the console viewport
    // (injected as Console I/O so it is never hidden by the Info filter and never pollutes Log.txt)
    AppendEntryInternal("---", LogSeverity::ReplOutput, false);
    AppendEntryInternal(
        "Notice: The 'Enter a line of code.lua' overlay has been replaced with this Developer Console!",
        LogSeverity::ReplOutput, false);
    AppendEntryInternal(
        "You can now *safely* enter a line of Lua (even multiple lines if you desire!) directly below!",
        LogSeverity::ReplOutput, false);
    AppendEntryInternal(
        "You can open this window with a keyboard shortcut or via the plugin menu, Plugins > FlyWithLua > Developer Console!",
        LogSeverity::ReplOutput, false);
    AppendEntryInternal("---", LogSeverity::ReplOutput, false);
}

void CloseWindow() {
    if (gConsoleWindow) {
        gConsoleWindow->SavePrefsBeforeClose();
        gConsoleWindow->SetVisible(false);
        gConsoleWindow.reset();
    }
    SyncMenuCheckmark();
}

void ToggleWindow() {
    if (IsWindowOpen()) {
        if (gConsoleWindow) {
            gConsoleWindow->SavePrefsBeforeClose();
            gConsoleWindow->SetVisible(false);
        }
        SyncMenuCheckmark();
    } else {
        OpenWindow();
    }
}

bool IsWindowOpen() {
    return gConsoleWindow && gConsoleWindow->GetVisible();
}

void SyncMenuCheckmark() {
    if (flywithlua::FlyWithLuaMenuId != nullptr && flywithlua::DevConsoleCheckedPosition >= 0) {
        XPLMCheckMenuItem(
            flywithlua::FlyWithLuaMenuId,
            flywithlua::DevConsoleCheckedPosition,
            IsWindowOpen() ? xplm_Menu_Checked : xplm_Menu_Unchecked);
    }
}

void OnFlightLoopTick() {
    // Handle deferred auto-open on Lua error safely outside any ImGui draw callback
    bool shouldAutoOpen = false;
    {
        std::lock_guard<std::mutex> lock(gLogMutex);
        if (gPendingAutoOpen) {
            shouldAutoOpen = true;
            gPendingAutoOpen = false;
        }
    }
    if (shouldAutoOpen && !IsWindowOpen()) {
        OpenWindow();
    }

    // Execute deferred engine actions safely outside ImGui frame scope
    if (gPendingAction != PendingAction::None) {
        PendingAction act = gPendingAction;
        gPendingAction = PendingAction::None;
        switch (act) {
            case PendingAction::ReturnQuarantined:
                flywithlua::ReadAllQuarantinedScriptFiles();
                RefreshQuarantinedFiles(true);
                break;
            case PendingAction::WriteDebugFile:
                flywithlua::DebugLua();
                if (flywithlua::FWLLua != nullptr && flywithlua::LuaIsRunning) {
                    luaL_dostring(flywithlua::FWLLua, "FLYWITHLUA_DEBUG()");
                }
                break;
            case PendingAction::StopLua:
                flywithlua::logMsg(logToDevCon, "FlyWithLua: Lua Engine stopped by user.");
                flywithlua::LuaIsRunning = false;
                break;
            case PendingAction::ResumeLua:
                flywithlua::DebugLua();
                if (flywithlua::FWLLua != nullptr) {
                    lua_settop(flywithlua::FWLLua, 0);
                    flywithlua::LuaIsRunning = true;
                    flywithlua::logMsg(logToDevCon, "FlyWithLua: Lua Engine resumed from Developer Console.");
                }
                break;
            case PendingAction::None:
                break;
        }
    }

    // Execute deferred REPL command safely outside ImGui frame scope
    if (!gPendingReplCommand.empty()) {
        std::string cmd = std::move(gPendingReplCommand);
        gPendingReplCommand.clear();
        ExecuteReplCommand(cmd);
    }

    if (gConsoleWindow && gConsoleWindow->GetVisible()) {
        gConsoleWindow->ProcessPendingChrome();
        RefreshQuarantinedFiles(false);
        gConsoleWindow->SyncVR();
    }

    SyncMenuCheckmark();
}

void OnScriptsReloaded() {
    RefreshQuarantinedFiles(true);
}

} // namespace devcon
} // namespace flywithlua
