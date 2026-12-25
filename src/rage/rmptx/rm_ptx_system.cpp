/**
 * rm_ptx_system.cpp — the particles of one kind
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rm_ptx.hpp"

#include <algorithm>

#include "game/camera/camera_viewport.hpp"
#include "game/random_order.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_state.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rm_ptx_keys.hpp"
#include "rage/misc/rage_cm_types.hpp"

extern void* g_pHudOverlay;                          // @ 0x825EBAA0  the current cameraViewport

rmPtxPool* g_pRmPtxPool = nullptr;                   // @ 0x8260631C
int32_t    g_rmPtxSystemCount = 0;                   // @ 0x82606320

// ── Particles ────────────────────────────────────────────────────────────────────────────────────

/** rmPtxParticle::Unlink @ 0x82429168 | size: 0x54 (was rmPtxSystem_9168_h) */
void rmPtxParticle::Unlink(rmPtxParticle* pParticles) {
    if (m_next != kNone) {
        pParticles[m_next].m_previous = m_previous;
    }
    if (m_previous != kNone) {
        pParticles[m_previous].m_next = m_next;
    }
    m_next = kNone;
    m_previous = kNone;
}

/** rmPtxParticle::Link @ 0x8242B5A8 | size: 0x74 (was rmPtxSystem_B5A8) */
void rmPtxParticle::Link(rmPtxParticle& particle, rmPtxParticle* pParticles) {
    particle.m_next = m_next;
    particle.m_previous = static_cast<uint16_t>(this - pParticles);
    const uint16_t number = static_cast<uint16_t>(&particle - pParticles);
    if (m_next != kNone) {
        pParticles[m_next].m_previous = number;
    }
    m_next = number;
}

/**
 * rmPtxPool::Init @ 0x8242B620 | size: 0x140 (was xe_B620)
 * Puts all but the first two particles in the list. It works on the pool of all systems, not on `this`, which is the
 * same one.
 */
void rmPtxPool::Init(int particleCount) {
    rmPtxPool& pool = *g_pRmPtxPool;
    const int count = particleCount + 2;
    pool.m_pParticles = static_cast<rmPtxParticle*>(::operator new[](count * sizeof(rmPtxParticle)));
    for (int i = 0; i < count; ++i) {
        pool.m_pParticles[i].m_next = rmPtxParticle::kNone;
        pool.m_pParticles[i].m_previous = rmPtxParticle::kNone;
    }
    pool.m_pUnused = &pool.m_pParticles[0];
    pool.m_pFirst = &pool.m_pParticles[1];
    for (int i = count - 1; i > 1; --i) {
        pool.m_pUnused->Link(pool.m_pParticles[i], pool.m_pParticles);
    }
}

// ── rmPtxSystem ──────────────────────────────────────────────────────────────────────────────────

/** rmPtxSystem::~rmPtxSystem @ 0x8242A218 | size: 0x74 (was rage_A218). Deletes the pool that all systems share. */
rmPtxSystem::~rmPtxSystem() {
    if (m_pPool != nullptr) {
        ::operator delete[](m_pPool->m_pParticles);
        delete m_pPool;
    }
    delete m_pBirth;
}

/** rmPtxSystem::AttachToPool @ 0x82429078 | size: 0xEC (was xe_9078) */
void rmPtxSystem::AttachToPool() {
    ++g_rmPtxSystemCount;
    if (g_pRmPtxPool == nullptr) {
        g_pRmPtxPool = new rmPtxPool;
        g_pRmPtxPool->Init(rmPtxPool::kParticleCount);
    }
    m_pPool = g_pRmPtxPool;
    rmPtxParticle& head = m_pPool->m_pParticles[g_rmPtxSystemCount];
    head.Unlink(m_pPool->m_pParticles);
    m_pParticles = &head;
}

/** rmPtxSystem::Load @ 0x8242B358 | size: 0x3C */
void rmPtxSystem::Load(const char* pName, grmShaderGroup* pShaderGroup) {
    m_pBirth = rmPtxBirth::Create(pName, pShaderGroup);
}

inline bool rmPtxSystem::HasRoom(int count) const {
    return count < m_pBirth->m_maxParticles && count < m_maxCount;
}

inline void rmPtxSystem::Remove(rmPtxParticle& particle) {
    if (m_pOldest == &particle) {
        m_pOldest = m_pPool->Get(particle.m_previous);
    }
    particle.Unlink(m_pPool->m_pParticles);
    m_pPool->m_pUnused->Link(particle, m_pPool->m_pParticles);
}

/**
 * rmPtxSystem::Emit @ 0x8242A7B8 | size: 0x3A0
 * The new particles are counted twice when it looks if there is room for another one, as in the original.
 */
void rmPtxSystem::Emit(int count, float seconds) {
    if (m_pBirth == nullptr) {
        return;
    }
    bool hasRoom = HasRoom(m_count);
    rmPtxParticle* pParticle = m_pPool->Get(m_pPool->m_pUnused->m_next);
    int emitted = 0;
    while (hasRoom && emitted < count && pParticle != nullptr) {
        pParticle->Unlink(m_pPool->m_pParticles);
        m_pParticles->Link(*pParticle, m_pPool->m_pParticles);
        if (m_pOldest == nullptr || m_pOldest == m_pParticles) {
            m_pOldest = pParticle;
        }
        ++m_count;
        InitParticle(*pParticle);
        ++emitted;
        if (seconds != 0.0f) {
            UpdateParticle(*pParticle, seconds);
        }
        pParticle = m_pPool->Get(m_pPool->m_pUnused->m_next);
        hasRoom = HasRoom(m_count + emitted);
    }
    while (m_pBirth->m_recycles && emitted < count && m_pOldest != nullptr) {
        rmPtxParticle& particle = *m_pOldest;
        m_pOldest = m_pPool->Get(particle.m_previous);
        particle.Unlink(m_pPool->m_pParticles);
        m_pParticles->Link(particle, m_pPool->m_pParticles);
        InitParticle(particle);
        if (m_pOldest == m_pParticles) {
            m_pOldest = &particle;
        }
        ++emitted;
    }
}

/** rmPtxSystem::Emit @ 0x8242A610 | size: 0x1A4 */
void rmPtxSystem::Emit(int count, const rage::cmMatrix34& matrix, float seconds) {
    if (m_pBirth == nullptr) {
        return;
    }
    const auto turn = [&](const rage::cmVec4& v) {
        const rage::cmVec4* const pRows = matrix.m_aRows;
        const float x = v.x * pRows[0].x + v.y * pRows[1].x + v.z * pRows[2].x;
        const float y = v.x * pRows[0].y + v.y * pRows[1].y + v.z * pRows[2].y;
        const float z = v.x * pRows[0].z + v.y * pRows[1].z + v.z * pRows[2].z;
        return rage::cmVec4{x, y, z, x};
    };
    const rage::cmVec4 velocity = m_pBirth->m_velocity;
    const rage::cmVec4 velocityVariance = m_pBirth->m_velocityVariance;
    const rage::cmVec4 positionVariance = m_pBirth->m_positionVariance;
    m_pBirth->m_velocity = turn(velocity);
    m_pBirth->m_velocityVariance = turn(velocityVariance);
    m_pBirth->m_positionVariance = turn(positionVariance);
    Emit(count, seconds);
    m_pBirth->m_velocity = velocity;
    m_pBirth->m_velocityVariance = velocityVariance;
    m_pBirth->m_positionVariance = positionVariance;
}

/** rmPtxSystem::InitParticle @ 0x8242A290 | size: 0x380 (was rmPtxSystem_A290_wrh) */
void rmPtxSystem::InitParticle(rmPtxParticle& particle) const {
    constexpr float kRandomScale = 1.1920929e-07f;    // 1 / 2^23
    const auto random = [](float variance) {
        const float value = static_cast<float>(NextRandom() & 0x7FFFFF);
        return __builtin_fmaf(variance - -variance, value * kRandomScale, -variance);
    };
    const rmPtxBirth& birth = *m_pBirth;
    particle.m_age = 0.0f;
    particle.m_isNew = 1;
    particle.m_key = 0;
    const float value = static_cast<float>(NextRandom() & 0x7FFFFF);
    const float variance = birth.m_lifeVariance;
    particle.m_inverseLife =
        1.0f / (__builtin_fmaf((variance - -variance) * value, kRandomScale, -variance) + birth.m_life);

    particle.m_position[0] = random(birth.m_positionVariance.x) + m_position.x;
    particle.m_position[1] = random(birth.m_positionVariance.y) + m_position.y;
    particle.m_position[2] = random(birth.m_positionVariance.z) + m_position.z;

    particle.m_velocity[0] = random(birth.m_velocityVariance.x) + birth.m_velocity.x + m_velocity.x;
    particle.m_velocity[1] = random(birth.m_velocityVariance.y) + birth.m_velocity.y + m_velocity.y;
    particle.m_velocity[2] = random(birth.m_velocityVariance.z) + birth.m_velocity.z + m_velocity.z;

    if (birth.m_isAnimated) {
        particle.m_frame = static_cast<uint8_t>(birth.m_startFrame);
    } else {
        particle.m_frame = static_cast<uint8_t>(NextRandom() % (birth.m_endFrame - birth.m_startFrame + 1) +
                                                birth.m_startFrame);
    }
}

inline void rmPtxSystem::Move(rmPtxParticle& particle, float seconds, bool moves) const {
    const rmPtxBirth& birth = *m_pBirth;
    const rmPtxKey& key = birth.m_keyframe.m_keys[particle.m_key];
    const float time = particle.m_age - key.m_sprite.m_time;
    for (int i = 0; i < 3; ++i) {
        const float drag = __builtin_fmaf(key.m_dragRate[i], time, key.m_drag[i]);
        const float acceleration = __builtin_fmaf(key.m_accelerationRate[i], time, key.m_acceleration[i]);
        particle.m_velocity[i] = __builtin_fmaf(acceleration, seconds, particle.m_velocity[i]) *
                                 __builtin_fmaf(drag, -seconds, 1.0f);
    }
    if (moves) {
        for (int i = 0; i < 3; ++i) {
            particle.m_position[i] = __builtin_fmaf(particle.m_velocity[i], seconds, particle.m_position[i]);
        }
    }
    if (birth.m_isAnimated) {
        particle.m_frame = static_cast<uint8_t>(static_cast<int64_t>(
            __builtin_fmaf(static_cast<float>(birth.m_endFrame - birth.m_startFrame), particle.m_age,
                           static_cast<float>(birth.m_startFrame))));
    }
}

/** rmPtxSystem::UpdateParticle @ 0x8242ACC8 | size: 0x288. m_count is not changed when the particle goes. */
void rmPtxSystem::UpdateParticle(rmPtxParticle& particle, float seconds) {
    particle.m_age = __builtin_fmaf(particle.m_inverseLife, seconds, particle.m_age);
    if (particle.m_age <= 1.0f) {
        particle.m_key = static_cast<uint8_t>(rmPtxFindKey(m_pBirth->m_keyframe.m_keys, particle.m_age));
        Move(particle, seconds, (particle.m_isNew & 1) == 0);
    } else {
        Remove(particle);
    }
}

/** rmPtxSystem::Update @ 0x8242AF50 | size: 0x340 */
void rmPtxSystem::Update(float seconds) {
    if (m_pBirth == nullptr) {
        return;
    }
    rmPtxParticle* pParticle = m_pPool->Get(m_pParticles->m_next);
    m_count = 0;
    while (pParticle != nullptr) {
        rmPtxParticle* const pNext = m_pPool->Get(pParticle->m_next);
        pParticle->m_age = __builtin_fmaf(pParticle->m_inverseLife, seconds, pParticle->m_age);
        const bool moves = (pParticle->m_isNew & 1) == 0;
        if (pParticle->m_age <= 1.0f) {
            // Reads behind the last key.
            if (pParticle->m_age > (&m_pBirth->m_keyframe.m_keys[pParticle->m_key])[1].m_sprite.m_time) {
                ++pParticle->m_key;
            }
            Move(*pParticle, seconds, moves);
            ++m_count;
        } else {
            Remove(*pParticle);
        }
        pParticle->m_isNew &= static_cast<uint16_t>(~1);
        pParticle = pNext;
    }
}

/** rmPtxSystem::Reset @ 0x8242AB58 | size: 0x16C */
void rmPtxSystem::Reset() {
    rmPtxParticle* pParticle = m_pPool->Get(m_pParticles->m_next);
    while (pParticle != nullptr) {
        rmPtxParticle* const pNext = m_pPool->Get(pParticle->m_next);
        pParticle->Unlink(m_pPool->m_pParticles);
        m_pPool->m_pUnused->Link(*pParticle, m_pPool->m_pParticles);
        pParticle = pNext;
    }
    m_count = 0;
    m_pOldest = nullptr;
    m_remainder = 0.0f;
}

/** rmPtxSystem::Draw @ 0x8242B290 | size: 0xC8. Nothing binds the passes of the shader. */
void rmPtxSystem::Draw() {
    if (m_pBirth == nullptr || m_count == 0) {
        return;
    }
    for (int i = 0; i < m_pBirth->m_pShader->GetPassCount(grmdtBlit); ++i) {
        DrawParticles();
    }
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(g_identityMatrix, g_identityMatrix);
    grcState_Reset();
}

/** rmPtxSystem::DrawParticles @ 0x8242B398 | size: 0x20C */
void rmPtxSystem::DrawParticles() {
    constexpr int kMaxSpritesPerDraw = 32;

    const rmPtxParticle* pParticle = m_pPool->Get(m_pParticles->m_next);
    g_grcSpriteFrames = g_grcGridFrames[m_pBirth->m_columnCount - 1];
    const atArray<rmPtxKey>& keys = m_pBirth->m_keyframe.m_keys;
    for (int i = 0; i < keys.GetCount(); ++i) {
        g_grcSpriteKeys[i] = keys[i].m_sprite;
    }
    for (int drawn = 0; drawn < m_count;) {
        const int count = std::min(m_count - drawn, kMaxSpritesPerDraw);
        grcBegin(grcdmQuads, 4 * count);
        for (int i = 0; i < count; ++i) {
            grcSprite_DrawKey(pParticle->m_frame, pParticle->m_key, pParticle->m_age, pParticle->m_position[0],
                              pParticle->m_position[1], pParticle->m_position[2]);
            pParticle = m_pPool->Get(pParticle->m_next);
        }
        drawn += count;
        grcEnd();
    }
}
