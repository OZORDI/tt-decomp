/**
 * rm_ptx_emitter.cpp — places that particles come from
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rm_ptx.hpp"

#include <cmath>
#include <cstring>

#include "rage/data/at_string_map.hpp"
#include "rage/data/dat_parser.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/spin_lock.h"
#include "rm_ptx_keys.hpp"

extern void rage_debugLog(const void* format, ...);    // @ 0x8240E6D0, empty in the shipped game

grmShaderGroup g_rmPtxShaderGroup;                      // @ 0x8271A2A4
uint32_t       g_rmPtxLock = 0;                         // @ 0x82606318

/** Distance between the places where a moving emitter makes particles, when its rate is 1. */
static float g_rmPtxTrailSpacing = 45.0f;               // @ 0x825C2AB4

/** Emptied when the game ends. */
struct rmPtxEmitterMap : atStringMap {
    rmPtxEmitterMap() { Init(101); }
    ~rmPtxEmitterMap() { Clear(); }
};
/** The first emitter of each name. */
rmPtxEmitterMap g_rmPtxEmitters;                        // @ 0x8271A2CC

/** Expanded inline in the original. */
inline float rmPtxRates::GetRate(float time) const {
    const rmPtxRateKey& key = m_keys[static_cast<uint8_t>(rmPtxFindKey(m_keys, time))];
    return __builtin_fmaf(time - key.m_time, key.m_slope, key.m_rate);
}

/** Expanded inline in the original. The fourth values of the rows are not set there. */
inline rmPtxEmitter::rmPtxEmitter()
    : m_matrix{{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {}}}, m_lastMatrix(m_matrix),
      m_pMatrix(nullptr), m_pPosition(nullptr), m_name("Untitled_Emitter"), m_time(0.0f), m_inverseLife(1.0f),
      m_timeWarp(1.0f), m_loopCount(-1), m_loopsLeft(-1), m_particleCount(0), m_isEmitting(false),
      m_turnsParticles(false) {}

/** Expanded inline in the original. */
inline rmPtxEmitter::~rmPtxEmitter() {
    for (int i = 0; i < m_entries.GetCount(); ++i) {
        delete m_entries[i]->m_pSystem;
        delete m_entries[i]->m_pRates;
    }
    m_pMatrix = nullptr;
    m_pPosition = nullptr;
}

/** rmPtxEmitter::Create @ 0x82427EC0 | size: 0x208 (was cmOperatorCtor_7EC0_w) */
rmPtxEmitter* rmPtxEmitter::Create(const char* pName, grmShaderGroup* /*pShaderGroup*/) {
    auto* const pEmitter = new rmPtxEmitter;
    if (!pEmitter->Load(pName)) {
        delete pEmitter;
        return nullptr;
    }
    return pEmitter;
}

/**
 * rmPtxEmitter::CopyFrom @ 0x824280C8 | size: 0x1C0 (was xe_80C8)
 * Nothing makes memory for the entries: the array is still empty, so this writes through a null pointer.
 */
void rmPtxEmitter::CopyFrom(const rmPtxEmitter& other) {
    m_inverseLife = other.m_inverseLife;
    m_timeWarp = other.m_timeWarp;
    m_loopCount = other.m_loopCount;
    std::strcpy(m_name, other.m_name);
    for (int i = 0; i < other.m_entries.GetCount(); ++i) {
        auto* const pEntry = new Entry;
        pEntry->m_pSystem = new rmPtxSystem;
        pEntry->m_pSystem->m_pBirth = other.m_entries[i]->m_pSystem->m_pBirth;
        pEntry->m_pSystem->AttachToPool();
        pEntry->m_pRates = other.m_entries[i]->m_pRates;
        m_entries.Append().Set(pEntry);
    }
}

/**
 * rmPtxEmitter::Load @ 0x82428288 | size: 0x4B0 (was ph_8288)
 * Behind the values is the list of *.rmptx files, each with two or more keys for the rate. The labels of the numbers
 * are skipped, and are not in the image.
 */
bool rmPtxEmitter::Load(const char* pName) {
    using Record = rage::datParserRecord;

    const auto* const pKnown = static_cast<const rmPtxEmitter*>(g_rmPtxEmitters.Find(pName));
    if (pKnown != reinterpret_cast<const rmPtxEmitter*>(-1) && pKnown != nullptr) {
        CopyFrom(*pKnown);
        return true;
    }
    // The original also makes sure that the shader group, which is a global object, is not null.
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pName, "rmptxemitter", 0, true);
    if (pStream == nullptr) {
        return false;
    }
    std::strncpy(m_name, pName, sizeof(m_name) - 1);
    rage::fiAsciiTokenizer tokenizer;
    tokenizer.Start(pName, pStream);
    rage::datParser parser("rmptxemitter");
    parser.AddValue(Record::kFloat, "TimeWarp", &m_timeWarp);
    parser.AddValue(Record::kFloat, "InvLife", &m_inverseLife);
    parser.AddValue(Record::kInt, "Loop", &m_loopCount);
    if (!parser.Read(tokenizer)) {
        return false;    // leaves the file open, as in the original
    }
    const int entryCount = tokenizer.MatchIntField("");
    m_entries.Create(static_cast<uint16_t>(entryCount));
    for (int i = 0; i < entryCount; ++i) {
        char birthName[256];
        while (tokenizer.ReadLine(birthName, 255, '\n', true) == 0) {
        }
        rmPtxBirth* const pBirth = rmPtxBirth::Create(birthName, &g_rmPtxShaderGroup);
        if (pBirth == nullptr) {
            continue;
        }
        auto* const pEntry = new Entry;
        pEntry->m_pSystem = new rmPtxSystem;
        pEntry->m_pSystem->m_pBirth = pBirth;
        pEntry->m_pSystem->AttachToPool();
        const int keyCount = tokenizer.MatchIntField("");
        if (keyCount < 2) {
            delete pEntry->m_pSystem;
            delete pEntry;
            fiStreamBuf_Close(pStream);
            return false;
        }
        pEntry->m_pRates = new rmPtxRates;
        for (int key = 0; key < keyCount; ++key) {
            const float time = tokenizer.MatchFloatField("");
            pEntry->m_pRates->Add(time, tokenizer.MatchFloatField(""));
        }
        m_entries.Append().Set(pEntry);
    }
    fiStreamBuf_Close(pStream);
    g_rmPtxEmitters.Insert(pName, this);
    return true;
}

/** rmPtxEmitter::Reset @ 0x82428738 | size: 0x100 (was fxSpecialFx_8738_wrh) */
void rmPtxEmitter::Reset() {
    m_loopsLeft = m_loopCount;
    m_time = 0.0f;
    m_isEmitting = false;
    for (int i = 0; i < m_entries.GetCount(); ++i) {
        m_entries[i]->m_pSystem->Reset();
    }
    m_lastMatrix = m_pMatrix != nullptr ? *m_pMatrix : m_matrix;
}

/** rmPtxEmitter::Start @ 0x82428838 | size: 0x84 (was sysMemSimpleAllocator_8838_fw) */
void rmPtxEmitter::Start() {
    constexpr float kFrameTime = 1.0f / 30.0f;

    m_loopsLeft = m_loopCount;
    m_time = 0.0f;
    m_isEmitting = true;
    float time = 0.0f;
    do {
        Update(kFrameTime);
        time += kFrameTime;
    } while (time < 30.0f);
}

/**
 * rmPtxEmitter::Update @ 0x824288C0 | size: 0x508 (was sysMemSimpleAllocator_88C0_fw)
 * No particles are made in the update that ends a cycle.
 */
void rmPtxEmitter::Update(float seconds) {
    sysSpinLock_Enter(&g_rmPtxLock);
    const float warpedSeconds = m_timeWarp * seconds;
    m_particleCount = 0;
    bool emits = m_isEmitting;
    if (emits) {
        m_time = __builtin_fmaf(m_inverseLife, warpedSeconds, m_time);
        if (m_time > 1.0f) {
            m_time -= static_cast<float>(static_cast<int32_t>(m_time));
            if (m_loopCount > -1 && --m_loopsLeft <= 0) {
                m_isEmitting = false;
            }
            emits = false;
        }
    }
    if (!emits) {
        for (int i = 0; i < m_entries.GetCount(); ++i) {
            if (m_entries[i]->m_pSystem->m_count != 0) {
                m_entries[i]->m_pSystem->Update(warpedSeconds);
                m_particleCount += m_entries[i]->m_pSystem->m_count;
            }
        }
        sysSpinLock_Leave(&g_rmPtxLock);
        return;
    }

    const rage::cmMatrix34& matrix = m_pMatrix != nullptr ? *m_pMatrix : m_matrix;
    const rage::cmVec4& position = m_pPosition != nullptr ? *m_pPosition : matrix.m_aRows[3];
    rage::cmVec4& lastPosition = m_lastMatrix.m_aRows[3];
    for (int i = 0; i < m_entries.GetCount(); ++i) {
        const Entry& entry = *m_entries[i].m_pEntry;
        rmPtxSystem& system = *entry.m_pSystem;
        const auto emit = [&](int count, float age) {
            if (m_turnsParticles) {
                system.Emit(count, matrix, age);
            } else {
                system.Emit(count, age);
            }
        };
        system.m_position = position;
        const float birthRate = system.m_pBirth->m_rate;
        const float rate = entry.m_pRates->GetRate(m_time);
        system.m_pBirth->m_rate = 0.0f;
        if (rate != 0.0f) {
            if (!(lastPosition.x == position.x && lastPosition.y == position.y && lastPosition.z == position.z)) {
                const rage::cmVec4 way = lastPosition - position;
                const float step = 1.0f / (std::sqrt(cmDot3(way, way)) * rate) * g_rmPtxTrailSpacing;
                float part = 0.0f;
                do {
                    system.m_position = position + (lastPosition - position) * part;
                    emit(1, part * seconds);
                    part += step;
                } while (part < 1.0f);
                system.m_position = position;
            }
            const float exactCount = __builtin_fmaf(rate, warpedSeconds, system.m_remainder);
            const int count = static_cast<int32_t>(exactCount);
            if (count != 0) {
                emit(count, 0.0f);
            }
            system.m_remainder = exactCount - static_cast<float>(count);
        }
        system.Update(warpedSeconds);
        system.m_pBirth->m_rate = birthRate;
        m_particleCount += system.m_count;
    }
    lastPosition = position;
    sysSpinLock_Leave(&g_rmPtxLock);
}
