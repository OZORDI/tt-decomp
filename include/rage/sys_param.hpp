/**
 * sys_param.hpp — options of the command line
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

/**
 * One option (0x14 bytes). Options are static objects that put themselves in a
 * list when the program starts. "-name=value" and "-name value" set the value.
 */
class sysParam {
public:
    /** With a position, the option is argument number `position`, without a name. */
    explicit sysParam(const char* name, int position = 0)
        : m_name(name), m_position(position), m_next(s_first) {
        s_first = this;
    }

    /** True if the option was given, even without a value. */
    bool IsSet() const { return m_value != nullptr; }
    /** The value, "" if the option has none, or null if it was not given. */
    const char* GetValue() const { return m_value; }

    /** Acts as if the option had been given. Inlined in the main function. */
    void Set(const char* value) { m_value = value; }

    /** These return false and leave `value` alone if there is no value. */
    bool Get(int& value) const;             // @ 0x82186628
    bool Get(float& value) const;           // @ 0x82186690
    /** Reads up to two numbers with a comma between them; returns how many. @ 0x821866F8 */
    int Get(int (&values)[2]) const;

    /** Gives all options their values. @ 0x82186418 */
    static void Parse(int argumentCount, const char** arguments);
    /** Splits the command line of the console. @ 0x821867F8 */
    static void GetArguments(int& argumentCount, const char**& arguments);

private:
    const char* m_name;                 // +0x00
    const char* m_value = nullptr;      // +0x04
    int m_position;                     // +0x08  0: the option has a name
    sysParam* m_next;                   // +0x0C
    const char* m_reservedAfterNext = nullptr;  // +0x10  0 in all options, purpose unknown

    static sysParam* s_first;           // @ 0x825EBCF4
    static char s_noValue[1];           // @ 0x8271A38C  the empty text, for an option without a value
};

/** True if the program was started from drive A:, or with an option for that. @ 0x82186BE8 */
bool IsStartedFromDisc();
