/**
 * aud_bank.cpp — audBank and audBankMgr
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_bank.hpp"

#include <cstring>

#include "aud_text_file.hpp"
#include "rage/debug_log.h"
#include "rage/fiAssetManager.hpp"
#include "rage/rage_string.h"

extern "C" void Sleep(int milliseconds);  // @ 0x82566C80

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

/** audBank::~audBank @ 0x82164648 | size: 0x120, deleting destructor @ 0x821645F8 */
audBank::~audBank() {
    for (atMap<atString, audBankEntry*>::Iterator it(m_entries); !it.IsAtEnd(); it.Next()) {
        delete it->m_value;
    }
    m_entries.Clear();
    if (m_numUsers != 0) {
        RemoveUser(false);
    }
}

/**
 * audBank::LoadBank @ 0x82164DC8 | size: 0x374; name from its debug text
 *
 * Reads $/audio/TDFiles/<name>.td, creates the entries under "<key>:<entry name>" and, unless onlyDescription is set,
 * loads the bank. Versions before 5 have no buffer size.
 */
bool audBank::LoadBank(const char* pKey, const char* pName, bool onlyDescription) {
    static constexpr float kOldestVersion = 4.0f;
    static constexpr float kVersionWithBufferSize = 5.0f;

    fiAssetManager_PushFolder(&g_assetManager, "$/audio/TDFiles");
    auto* pStream = static_cast<fiStream*>(fiStream_OpenAll(&g_assetManager, pName, "td", 0, 1));
    --g_assetManager.m_folderDepth;
    if (pStream == nullptr) {
        return false;
    }

    fiTokenizer tokenizer;
    audOpenTokenizer(&tokenizer, pName, pStream);
    audSkipLabel(&tokenizer);
    const float version = tokenizer.GetFloat();
    if (!(version >= kOldestVersion)) {
        rage_DebugLog("audBank::LoadBank - TD file for bank: '%s' uses an old version (%3.2f)", pKey, version);
        fiStream_Close(pStream);
        return false;
    }

    audSkipLabel(&tokenizer);
    m_type = tokenizer.GetInt() != 0 ? 2 : 1;
    char aPath[256];
    if (version >= kVersionWithBufferSize) {
        audSkipLabel(&tokenizer);
        m_bufferSize = tokenizer.GetInt();
        audSkipLabel(&tokenizer);
        m_numWaveBankRefs = tokenizer.GetInt();
        for (int32_t i = 0; i < m_numWaveBankRefs; ++i) {
            tokenizer.GetToken(aPath, sizeof(aPath));
        }
    }

    audSkipLabel(&tokenizer);
    m_numEntries = tokenizer.GetInt();
    for (int32_t i = 0; i < m_numEntries; ++i) {
        char aName[128];
        tokenizer.GetToken(aName, sizeof(aName));
        rage_snprintf(aPath, sizeof(aPath), "%s:%s", pKey, aName);
        for (char* pChar = aPath; *pChar != '\0'; ++pChar) {
            if (*pChar == ' ') {
                *pChar = '_';
            }
        }

        const int32_t sound = tokenizer.GetInt();
        const bool restartWhenAudible = tokenizer.GetInt() != 0;
        const int32_t length = tokenizer.GetInt();
        m_entries.Insert(aPath, new audBankEntry{0, m_bank, sound, static_cast<uint8_t>(m_type), restartWhenAudible,
                                                 length});
    }

    const bool isLoaded = onlyDescription || LoadBank(true, 0, -1);
    fiStream_Close(pStream);
    return isLoaded;
}

/** Gives every entry a bank number, or -1. Inlined in the original. */
void audBank::SetEntryBank(int32_t bank) {
    for (atMap<atString, audBankEntry*>::Iterator it(m_entries); !it.IsAtEnd(); it.Next()) {
        it->m_value->m_bank = bank;
    }
}

/**
 * audBank::LoadBank @ 0x82164768 | size: 0x344
 *
 * Adds a user. For the first one, loads the bank and waits until the driver has finished. Returns false after 60
 * seconds or when the driver reports a failure. The stream buffer -1 means that the mixer allocates one.
 */
bool audBank::LoadBank(bool /*unused1*/, int32_t /*unused2*/, int32_t streamBuffer) {
    if (m_numUsers++ != 0 || !audIsEnabled()) {
        return true;
    }

    int32_t bank = 0;
    while ((g_pAudBankMgr->m_usedBanks >> bank) & 1) {
        ++bank;
    }
    g_pAudBankMgr->m_usedBanks |= uint64_t{1} << bank;
    m_bank = bank;

    char aPath[256];
    std::strcpy(aPath, g_audBankPath);
    char* pChar = aPath + std::strlen(aPath);
    std::strcpy(pChar, m_name.c_str());
    for (; *pChar != '\0'; ++pChar) {
        if (*pChar >= 'a' && *pChar <= 'z') {
            *pChar += 'A' - 'a';
        }
    }
    SetEntryBank(m_bank);

    // The original leaves the bytes after the terminator undefined.
    uint32_t aParams[5 + sizeof(aPath) / 4] = {static_cast<uint32_t>(m_bank), m_type != 1,
                                               static_cast<uint32_t>(m_bufferSize), 0,
                                               static_cast<uint32_t>(streamBuffer)};
    std::strcpy(reinterpret_cast<char*>(&aParams[5]), aPath);
    audDriver_Send(kAudCommandSystem, kAudSystemLoadBank, aParams,
                   static_cast<uint8_t>(std::strlen(aPath) / 4 + 6));
    FlushDriver();

    int32_t elapsed = 0;
    do {
        Sleep(kPollInterval);
        elapsed += kPollInterval;
        FlushDriver();
    } while (IsLoading() && elapsed < kPollTimeout);

    if (!IsLoaded()) {
        rage_DebugLog("audBank::LoadBank %s timeout", m_name.c_str());
        RemoveUser(false);
        return false;
    }
    return true;
}

/**
 * audBank::RemoveUser @ 0x82164AB0 | size: 0x294
 *
 * Unloads the bank after the last user and optionally waits, up to 60 seconds, until the driver has finished.
 */
void audBank::RemoveUser(bool wait) {
    if (--m_numUsers != 0 || m_bank < 0) {
        return;
    }

    if (audIsEnabled()) {
        g_pAudBankMgr->m_usedBanks &= ~(uint64_t{1} << m_bank);
        if (IsLoaded()) {
            const uint32_t bank = m_bank;
            audDriver_Send(kAudCommandSystem, kAudSystemUnloadBank, &bank, 1);
            FlushDriver();
            if (wait) {
                int32_t elapsed = 0;
                do {
                    Sleep(kPollInterval);
                    elapsed += kPollInterval;
                    FlushDriver();
                } while (IsLoaded() && elapsed < kPollTimeout);
                if (IsLoaded()) {
                    rage_DebugLog("audBank::RemoveUser: %s - timed out trying to unload!", m_name.c_str());
                }
            }
        } else if (IsLoading()) {
            rage_DebugLog("audBank::RemoveUser %s - trying to remove before loaded.", m_name.c_str());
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

/** audBankMgr::~audBankMgr @ 0x82162D48 | size: 0xA8, deleting destructor @ 0x82162CF8 */
audBankMgr::~audBankMgr() {
    for (atMap<atString, audBank*>::Iterator it(m_banks); !it.IsAtEnd(); it.Next()) {
        delete it->m_value;
    }
    m_banks.Clear();
}

/**
 * audBankMgr::CreateBank @ 0x82162DF0 | size: 0xB4
 *
 * Makes a bank for sound effects with its first owner. The original gets a 1 that it ignores.
 */
audBank* audBankMgr::CreateBank(const char* pName) {
    audBank* const pBank = new audBank(pName);
    pBank->m_type = 1;
    ++pBank->m_numOwners;
    return pBank;
}

/**
 * audBankMgr::AddBank @ 0x82162EA8 | size: 0xD8
 *
 * Returns the bank that is registered under the key, or reads a new one. Null when that fails.
 */
audBank* audBankMgr::AddBank(const char* pKey, const char* pName, bool onlyDescription) {
    audBank** const ppBank = m_banks.Find(pKey);
    if (ppBank && *ppBank) {
        ++(*ppBank)->m_numOwners;
        return *ppBank;
    }

    audBank* const pBank = CreateBank(pName);
    if (!pBank->LoadBank(pKey, pName, onlyDescription)) {
        --pBank->m_numOwners;
        delete pBank;
        return nullptr;
    }
    m_banks.Insert(pKey, pBank);
    return pBank;
}

/** audBankMgr::RemoveBank @ 0x82162F80 | size: 0x78 — deletes the bank when it has no owner left. */
void audBankMgr::RemoveBank(const char* pKey) {
    audBank** const ppBank = m_banks.Find(pKey);
    audBank* const pBank = ppBank ? *ppBank : nullptr;
    if (pBank && --pBank->m_numOwners == 0) {
        m_banks.Remove(pKey);
        delete pBank;
    }
}

/** audBankMgr::FindEntry @ 0x82162FF8 | size: 0x84 — searches all banks. */
audBankEntry* audBankMgr::FindEntry(const char* pName) const {
    for (atMap<atString, audBank*>::Iterator it(m_banks); !it.IsAtEnd(); it.Next()) {
        audBankEntry** const ppEntry = pName ? it->m_value->m_entries.Find(pName) : nullptr;
        if (ppEntry && *ppEntry) {
            return *ppEntry;
        }
    }
    return nullptr;
}

}  // namespace rage
