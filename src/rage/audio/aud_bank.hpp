/**
 * aud_bank.hpp — sound banks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/at_map.hpp"
#include "rage/data/at_string.hpp"
#include "aud_voice.hpp"
#include "rage/data/dat_base.hpp"


namespace rage {

/** audBank  [vtable @ 0x82035CB4] — a bank and the sounds in it. */
class audBank : public rage::datBase {
public:
    explicit audBank(const char* pName) : m_name(pName) {}  // inlined in 0x82162DF0
    ~audBank() override;                                                 // [0] @ 0x821645F8
    audBank(const audBank&) = delete;
    audBank& operator=(const audBank&) = delete;

    bool LoadDescription(const char* pKey, const char* pName, bool onlyDescription);  // @ 0x82164DC8
    bool LoadBank(bool unused1, int32_t unused2, int32_t streamBuffer);  // @ 0x82164768
    void RemoveUser(bool wait);     // @ 0x82164AB0
    bool IsLoaded() const;          // @ 0x82164D48
    bool IsLoading() const;         // @ 0x82164D90
    void SetEntryBank(int32_t bank);  // inlined in the original

    int32_t     m_type = 1;         // +0x04  1 for sound effects, 2 for streams
    int32_t     m_numUsers = 0;     // +0x08  the bank is resident while this is not 0
    int32_t     m_numOwners = 0;    // +0x0C  successful audBankMgr::AddBank calls
    int32_t     m_bank = -1;        // +0x10  number in the driver, -1 when not resident
    int32_t     m_numEntries = 0;   // +0x14
    int32_t     m_bufferSize = 0;   // +0x18  bytes that a stream reads at once; BUFFERSIZE in the .td file
    int32_t     m_numWaveBankRefs = 0;  // +0x1C  WAVEBANKREFS in the .td file, which then names them
    atString    m_name;             // +0x20
    atMap<atString, audBankEntry*> m_entries;  // +0x28
};

/** audBankMgr  [vtable @ 0x82035768] */
class audBankMgr : public rage::datBase {
public:
    audBankMgr() = default;
    ~audBankMgr() override;                                              // [0] @ 0x82162CF8
    audBankMgr(const audBankMgr&) = delete;
    audBankMgr& operator=(const audBankMgr&) = delete;

    audBank* AddBank(const char* pKey, const char* pName, bool onlyDescription);  // @ 0x82162EA8
    void RemoveBank(const char* pKey);                                   // @ 0x82162F80
    audBankEntry* FindEntry(const char* pName) const;                    // @ 0x82162FF8

    uint64_t m_usedBanks = 0;  // +0x08  one bit for each bank number of the driver
    uint32_t m_bucketCount = 0;  // +0x10  of m_banks; nothing reads it
    atMap<atString, audBank*> m_banks;  // +0x14

private:
    audBank* CreateBank(const char* pName);                              // @ 0x82162DF0
};

extern audBankMgr* g_pAudBankMgr;  // @ 0x825EBCB0
extern char*       g_audBankPath;  // @ 0x825EBCB4

}  // namespace rage
