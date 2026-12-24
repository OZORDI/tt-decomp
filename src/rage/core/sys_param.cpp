/**
 * sys_param.cpp — options of the command line
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/sys_param.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>

extern "C" {
const char* _get_xex_cmdline(void);                         // null if there is none @ 0x8242BFB0
int rage_stricmp(const char* first, const char* second);    // '=' ends a name, a final 's' does not count @ 0x82186358
extern "C" void rage_DebugLog(const char* format, ...);                // empty in this build @ 0x8240E6D0
}

sysParam* sysParam::s_first = nullptr;    // @ 0x825EBCF4

namespace {

const char* s_programName;          // @ 0x825EBCE8
int s_argumentCount;                // @ 0x825EBCEC
const char** s_arguments;           // @ 0x825EBCF0
bool s_isParsed;                    // @ 0x825EBCA1
const char* s_argumentBuffer[78];   // @ 0x8271A878

/** Options start with '-' or an en dash. "-5" is a number, not an option. */
bool IsOption(const char* argument) {
    const uint8_t first = static_cast<uint8_t>(argument[0]);
    return (first == '-' || first == 0x96) && (argument[1] < '0' || argument[1] > '9');
}

} // namespace

/** sysParam::Parse @ 0x82186418 | size: 0x210 */
void sysParam::Parse(int argumentCount, const char** arguments) {
    s_isParsed = true;
    s_programName = argumentCount != 0 && arguments != nullptr ? arguments[0] : "unknown";
    s_argumentCount = argumentCount;
    s_arguments = arguments;

    bool hadOption = false;
    for (int i = 1; i < argumentCount; ++i) {
        if (!IsOption(arguments[i])) {
            // Positions only count before the first option.
            if (!hadOption) {
                for (sysParam* param = s_first; param != nullptr; param = param->m_next) {
                    if (param->m_position == i) {
                        param->m_value = arguments[i];
                    }
                }
            }
            continue;
        }

        hadOption = true;
        const char* const name = arguments[i] + 1;
        bool isKnown = false;
        for (sysParam* param = s_first; param != nullptr; param = param->m_next) {
            if (param->m_position != 0 || rage_stricmp(name, param->m_name) != 0) {
                continue;
            }
            const char* const equals = strchr(name, '=');
            if (equals != nullptr) {
                param->m_value = equals + 1;
            } else if (i + 1 < argumentCount && !IsOption(arguments[i + 1])) {
                param->m_value = arguments[i + 1];
            } else {
                param->m_value = "";                // @ 0x8271A38C
            }
            isKnown = true;
        }
        if (!isKnown && name[0] != 'X') {
            rage_DebugLog("*** Unknown option '%s' on command line.", name);
        }
    }
}

/** sysParam::Get @ 0x82186628 | size: 0x68 */
bool sysParam::Get(int& value) const {
    if (m_value == nullptr || m_value[0] == '\0') {
        return false;
    }
    value = atoi(m_value);
    return true;
}

/** sysParam::Get @ 0x82186690 | size: 0x68 */
bool sysParam::Get(float& value) const {
    if (m_value == nullptr || m_value[0] == '\0') {
        return false;
    }
    value = static_cast<float>(atof(m_value));
    return true;
}

/** sysParam::Get @ 0x821866F8 | size: 0x7C */
int sysParam::Get(int (&values)[2]) const {
    int count = 0;
    if (m_value != nullptr && m_value[0] != '\0') {
        const char* number = m_value;
        while (count < 2) {
            values[count++] = atoi(number);
            const char* const comma = strchr(number, ',');
            if (comma == nullptr) {
                break;
            }
            number = comma + 1;
        }
    }
    return count;
}

/**
 * sysParam::GetArguments @ 0x821867F8 | size: 0x178
 *
 * Cuts the command line into arguments in place. Its first word, the program,
 * is replaced by a fixed name. Leaves everything alone without a command line.
 */
void sysParam::GetArguments(int& argumentCount, const char**& arguments) {
    char* text = const_cast<char*>(_get_xex_cmdline());
    if (text == nullptr) {
        return;
    }
    arguments = s_argumentBuffer;
    arguments[argumentCount++] = "A:\\default.xex";

    bool isProgram = true;
    while (*text != '\0') {
        while (*text == ' ' || *text == '\t') {
            ++text;
        }
        const char* argument;
        if (*text == '"') {
            argument = ++text;
            while (*text != '\0' && *text != '"') {
                ++text;
            }
        } else {
            argument = text;
            while (*text != '\0' && *text != ' ' && *text != '\t') {
                ++text;
            }
        }
        if (isProgram) {
            isProgram = false;
        } else {
            arguments[argumentCount++] = argument;
        }
        if (*text != '\0') {
            *text++ = '\0';
        }
    }
    arguments[argumentCount] = nullptr;
}

static sysParam s_fromDiscParam("forcebootcd");      // @ 0x825CAEA4

/** @ 0x82186BE8 | size: 0x6C */
bool IsStartedFromDisc() {
    return s_fromDiscParam.IsSet() || strncmp(s_programName, "A:", 2) == 0;
}
