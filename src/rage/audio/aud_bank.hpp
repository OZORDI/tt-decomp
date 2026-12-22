/**
 * aud_bank.hpp — sound banks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "aud_string_map.hpp"
#include "aud_voice.hpp"

#include <string>

namespace rage {

/** audBank  [vtable @ 0x82035CB4] — a bank and the sounds in it. */
class audBank {
public:
    explicit audBank(const char* pName) : m_name(pName ? pName : "") {}  // inlined in 0x82162DF0
    virtual ~audBank();                                                  // [0] @ 0x821645F8
    audBank(const audBank&) = delete;
    audBank& operator=(const audBank&) = delete;

    /**
     * Reads the description file ($/audio/TDFiles/<bank>.td), creates the entries and, unless onlyDescription is set,
     * loads the bank @ 0x82164DC8 | size: 0x374. Not decompiled.
     */
    bool LoadDescription(const char* pKey, const char* pName, bool onlyDescription);

    bool LoadBank(int32_t unk);     // @ 0x82164768
    void RemoveUser(bool wait);     // @ 0x82164AB0
    bool IsLoaded() const;          // @ 0x82164D48
    bool IsLoading() const;         // @ 0x82164D90
    void SetEntryBank(int32_t bank);  // inlined in the original

    int32_t     m_type = 1;         // +0x04  1 for sound effects, 2 for streams
    int32_t     m_numUsers = 0;     // +0x08  the bank is resident while this is not 0
    int32_t     m_numOwners = 0;    // +0x0C  successful audBankMgr::AddBank calls
    int32_t     m_bank = -1;        // +0x10  number in the driver, -1 when not resident
    int32_t     m_numEntries = 0;   // +0x14
    int32_t     m_unk18 = 0;        // +0x18  read from the description file, sent to the driver
    int32_t     m_unk1C = 0;        // +0x1C  number of lines that the description file has after m_unk18
    std::string m_name;             // +0x20
    audStringMap<audBankEntry*> m_entries;  // +0x28
};

/** audBankMgr  [vtable @ 0x82035768] */
class audBankMgr {
public:
    audBankMgr() = default;
    virtual ~audBankMgr();                                               // [0] @ 0x82162CF8
    audBankMgr(const audBankMgr&) = delete;
    audBankMgr& operator=(const audBankMgr&) = delete;

    audBank* AddBank(const char* pKey, const char* pName, bool onlyDescription);  // @ 0x82162EA8
    void RemoveBank(const char* pKey);                                   // @ 0x82162F80
    audBankEntry* FindEntry(const char* pName) const;                    // @ 0x82162FF8

    uint64_t m_usedBanks = 0;  // +0x08  one bit for each bank number of the driver
    uint32_t m_unk10 = 0;      // +0x10
    audStringMap<audBank*> m_banks;  // +0x14
};

extern audBankMgr* g_pAudBankMgr;  // @ 0x825EBCB0
extern char*       g_audBankPath;  // @ 0x825EBCB4

}  // namespace rage
