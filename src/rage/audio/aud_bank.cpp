/**
 * aud_bank.cpp — audBank and audBankMgr
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_bank.hpp"

#include <cstring>

extern "C" void pg_SleepYield(int milliseconds);  // @ 0x82566C80

namespace rage {

audBankMgr* g_pAudBankMgr = nullptr;

static constexpr int32_t kPollInterval = 100;   // ms
static constexpr int32_t kPollTimeout = 60000;  // ms

// Runs the pending commands and reads the new state of the driver. Inlined in the original.
static void FlushDriver() {
    if (g_audDriverStarted) {
        audDriver_Flush(false);
        audDriver_UpdateVoiceStates();
    }
}

// ── audBank ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** audBank::~audBank @ 0x821645F8 | size: 0x50 and 0x82164648 | size: 0x120 */
audBank::~audBank() {
    m_entries.ForEach([](audBankEntry* pEntry) {
        delete pEntry;
        return false;
    });
    m_entries.Clear();
    if (m_numUsers != 0) {
        RemoveUser(false);
    }
}

/** Gives every entry a bank number, or -1. Inlined in the original. */
void audBank::SetEntryBank(int32_t bank) {
    m_entries.ForEach([bank](audBankEntry* pEntry) {
        pEntry->m_bank = bank;
        return false;
    });
}

/**
 * audBank::LoadBank @ 0x82164768 | size: 0x344
 *
 * Adds a user. For the first one, loads the bank and waits until the driver has finished. Returns false after 60
 * seconds or when the driver reports a failure. LoadDescription passes -1 for unk.
 */
bool audBank::LoadBank(int32_t unk) {
    if (m_numUsers++ != 0 || !audIsEnabled()) {
        return true;
    }

    int32_t bank = 0;
    while ((g_pAudBankMgr->m_usedBanks >> bank) & 1) {
        ++bank;
    }
    g_pAudBankMgr->m_usedBanks |= uint64_t{1} << bank;
    m_bank = bank;

    std::string path = g_audBankPath;
    for (const char c : m_name) {
        path += c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    }
    SetEntryBank(m_bank);

    // The original leaves the bytes after the terminator undefined.
    uint32_t aParams[5 + 64] = {static_cast<uint32_t>(m_bank), m_type != 1, static_cast<uint32_t>(m_unk18), 0,
                                static_cast<uint32_t>(unk)};
    std::memcpy(&aParams[5], path.c_str(), path.size() + 1);
    audDriver_Send(kAudCommandSystem, 0x1009, aParams, static_cast<uint8_t>(path.size() / 4 + 6));
    FlushDriver();

    int32_t elapsed = 0;
    do {
        pg_SleepYield(kPollInterval);
        elapsed += kPollInterval;
        FlushDriver();
    } while (IsLoading() && elapsed < kPollTimeout);

    if (!IsLoaded()) {
        RemoveUser(false);  // The original logs "timeout".
        return false;
    }
    return true;
}

/**
 * audBank::RemoveUser @ 0x82164AB0 | size: 0x294
 *
 * Unloads the bank after the last user and optionally waits, up to 60 seconds, until the driver has finished. The
 * original logs a message when that takes longer or when the bank is still loading.
 */
void audBank::RemoveUser(bool wait) {
    if (--m_numUsers != 0 || m_bank < 0) {
        return;
    }

    if (audIsEnabled()) {
        g_pAudBankMgr->m_usedBanks &= ~(uint64_t{1} << m_bank);
        if (IsLoaded()) {
            const uint32_t bank = m_bank;
            audDriver_Send(kAudCommandSystem, 0x100A, &bank, 1);
            FlushDriver();
            if (wait) {
                int32_t elapsed = 0;
                do {
                    pg_SleepYield(kPollInterval);
                    elapsed += kPollInterval;
                    FlushDriver();
                } while (IsLoaded() && elapsed < kPollTimeout);
            }
        }
        SetEntryBank(-1);
    }
    m_bank = -1;
}

/** audBank::IsLoaded @ 0x82164D48 | size: 0x44 */
bool audBank::IsLoaded() const {
    if (m_bank < 0) {
        return false;
    }
    const int8_t state = g_audDriverStatus->m_aBankStates[m_bank];
    return state == kAudBankLoaded || state == kAudBankUnloading;
}

/** audBank::IsLoading @ 0x82164D90 | size: 0x38 */
bool audBank::IsLoading() const {
    return m_bank >= 0 && g_audDriverStatus->m_aBankStates[m_bank] == kAudBankLoading;
}

// ── audBankMgr ───────────────────────────────────────────────────────────────────────────────────────────────────────

/** audBankMgr::~audBankMgr @ 0x82162CF8 | size: 0x50 and 0x82162D48 | size: 0xA8 */
audBankMgr::~audBankMgr() {
    m_banks.ForEach([](audBank* pBank) {
        delete pBank;
        return false;
    });
}

/**
 * audBankMgr::AddBank @ 0x82162EA8 | size: 0xD8, with the inlined constructor of audBank @ 0x82162DF0 | size: 0xB4
 *
 * Returns the bank that is registered under the key, or reads a new one. Null when that fails.
 */
audBank* audBankMgr::AddBank(const char* pKey, const char* pName, bool onlyDescription) {
    if (audBank* const pBank = m_banks.Find(pKey)) {
        ++pBank->m_numOwners;
        return pBank;
    }

    audBank* const pBank = new audBank(pName);
    ++pBank->m_numOwners;
    if (!pBank->LoadDescription(pKey, pName, onlyDescription)) {
        --pBank->m_numOwners;
        delete pBank;
        return nullptr;
    }
    m_banks.Insert(pKey, pBank);
    return pBank;
}

/** audBankMgr::RemoveBank @ 0x82162F80 | size: 0x78 — deletes the bank when it has no owner left. */
void audBankMgr::RemoveBank(const char* pKey) {
    audBank* const pBank = m_banks.Find(pKey);
    if (pBank && --pBank->m_numOwners == 0) {
        m_banks.Remove(pKey);
        delete pBank;
    }
}

/** audBankMgr::FindEntry @ 0x82162FF8 | size: 0x84 — searches all banks. */
audBankEntry* audBankMgr::FindEntry(const char* pName) const {
    audBankEntry* pFound = nullptr;
    if (pName) {
        m_banks.ForEach([&](const audBank* pBank) {
            pFound = pBank->m_entries.Find(pName);
            return pFound != nullptr;
        });
    }
    return pFound;
}

}  // namespace rage
