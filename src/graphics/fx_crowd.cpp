/**
 * fx_crowd.cpp — the audience of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_crowd.hpp"

#include <cmath>

#include "fx_level_pieces.hpp"
#include "game/audio/pong_ambience_player.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/match/match_timing.hpp"
#include "game/match/pong_context.hpp"
#include "game/match/pong_ladder.hpp"
#include "game/match/pong_message_ids.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/sys_param.hpp"

extern gdReplayMgr* g_pReplayMgr;           // @ 0x8271A2EC
extern sysParam g_debugCrowdOption;         // @ 0x825D0F64  "debugcrowd": only the first spectator

extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);    // @ 0x821C9C00

namespace {

constexpr uint32_t TYPE_CROWD_ARCHETYPE = 0x825C2E20;
constexpr float    kRandomScale = 1.1920929e-07f;    // 2^-23

float RandomPart() {
    return static_cast<float>(NextRandom() & 0x7FFFFF) * kRandomScale;
}

/** 0x8238C070 | size: 0x78 (was game_C070) */
void RestoreOrder(const rage::ResourceMap& map, randomOrder*& pOrder) {
    rage::Relocate(pOrder, map);
    if (pOrder != nullptr) {
        rage::Relocate(pOrder->m_pItems, map);
    }
}

const gdCharData& GetCharacter(int player) {
    return *static_cast<const gdCharData*>(plrPlayerMgr_GetCharData(g_pGameData, player));
}

int32_t GetBias(const gdLevelData& level, int player) {
    return level.GetRegionalBias(GetCharacter(player).m_pCreature->m_modelNames[0][0]);
}

bool IsHomeLevelOfAPlayer() {
    const int32_t level = g_pGameData->m_level;
    return GetCharacter(0).m_tournamentLevel == level || GetCharacter(1).m_tournamentLevel == level;
}

/** Shows the pose of a clip in a frame. */
void Sample(const replayCrowdSample::ClipTime& clip, const AnimFrame* pFrame) {
    AnimClip_Sample(clip.m_pClip, clip.m_pClip->m_duration * clip.m_phase, pFrame, false, true);
}

}  // namespace

// ── fxCrowdArchetype ────────────────────────────────────────────────────────

/** fxCrowdArchetype::fxCrowdArchetype @ 0x823864D0 | size: 0x114 (was game_64D0) */
fxCrowdArchetype::fxCrowdArchetype(const rage::ResourceMap& map)
    : m_pName(m_pName), m_series(m_series), m_isShown(m_isShown), m_pGfx(m_pGfx), m_pPlayer(m_pPlayer) {
    rage::Relocate(m_pName, map);
    rage::RelocateObject(m_pGfx, map);
    rage::RelocateObject(m_pPlayer, map);
}

/** fxCrowdArchetype::~fxCrowdArchetype @ 0x823865E8 | size: 0xBC (was atSingleton_65E8_h) */
fxCrowdArchetype::~fxCrowdArchetype() {
    delete m_pGfx;
    m_pGfx = nullptr;
    delete m_pPlayer;
    m_pPlayer = nullptr;
    rage_free(m_pName);
}

/** fxCrowdArchetype::IsType @ 0x82386428 | size: 0x48 */
bool fxCrowdArchetype::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CROWD_ARCHETYPE);
}

/** fxCrowdArchetype::GetTypeName @ 0x82386470 | size: 0xC */
const char* fxCrowdArchetype::GetTypeName() const {
    return "fxCrowdArchetype";
}

/** fxCrowdArchetype::RegisterFields @ 0x823866A8 | size: 0x64 */
void fxCrowdArchetype::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Series", &m_series, &g_xmlType_Int, 0);
}

/** fxCrowdArchetype::ShowReplayPose @ 0x82386710 | size: 0xD8 (was LocomotionStateAnim_6710_g) */
void fxCrowdArchetype::ShowReplayPose(const replayCrowdSample::ClipTime& clip,
                                      const replayCrowdSample::ClipTime& nextClip, float weight) {
    if (!m_isShown) {
        return;
    }
    Sample(clip, m_pPlayer->m_pFrame);
    if (nextClip.m_pClip != nullptr) {
        Sample(nextClip, m_pPlayer->m_pNextFrame);
        AnimFrame_Blend(m_pPlayer->m_pFrame, m_pPlayer->m_pNextFrame, nullptr, nullptr, nullptr,
                        rage::cmSaturate(weight), &AnimDof_BlendCallback, 0);
    }
    m_pGfx->SetPose(m_pPlayer->m_pFrame);
}

/** fxCrowdArchetype::GetReplaySample @ 0x823867E8 | size: 0x130 (was LocomotionStateAnim_67E8_wrh) */
void fxCrowdArchetype::GetReplaySample(replayCrowdSample::ClipTime& clip, replayCrowdSample::ClipTime& nextClip,
                                       float& weight) const {
    const fxCrowdPlayer& player = *m_pPlayer;
    const int32_t part = GetPart();
    if (player.m_pCurrent != nullptr) {
        clip = {player.m_pCurrent->m_pClips[part], player.m_phase};
    } else {
        // The one that Update will start. An empty queue still gives an old one.
        const fxCrowdAnim* const pAnim = player.m_queue.Front();
        clip = {pAnim != nullptr ? pAnim->m_pClips[pAnim->GetFirstPart()] : nullptr, 0.0f};
    }
    if (player.m_pNext != nullptr && player.m_delay == 0.0f) {
        nextClip = {player.m_pNext->m_pClips[part], player.m_nextPhase};
    } else {
        nextClip = {nullptr, 0.0f};
    }
    weight = GetWeight();
}

int32_t fxCrowdArchetype::GetSeries() const {
    if (m_pPlayer != nullptr) {
        const fxCrowdAnim* const pAnim = m_pPlayer->m_pNext != nullptr ? m_pPlayer->m_pNext : m_pPlayer->m_pCurrent;
        if (pAnim != nullptr && pAnim->m_series != 0) {
            return pAnim->m_series - 1;
        }
    }
    return m_series - 1;
}

// ── fxCrowdManager ──────────────────────────────────────────────────────────

/** fxCrowdManager::fxCrowdManager @ 0x8238AB28 | size: 0x1B8 (was game_AB28) */
fxCrowdManager::fxCrowdManager(const rage::ResourceMap& map)
    : m_moodCount(0), m_reservedFlag(m_reservedFlag), m_isRowdy(m_isRowdy), m_size(m_size), m_pArchetypeOrder(m_pArchetypeOrder),
      m_pUnusedOrder(m_pUnusedOrder), m_pReservedAfterOrders(nullptr), m_archetypeCount(kArchetypeCount) {
    RestoreOrder(map, m_pArchetypeOrder);
    RestoreOrder(map, m_pUnusedOrder);
    for (fxCrowdArchetype*& pArchetype : m_pArchetypes) {
        rage::RelocateObject(pArchetype, map);
    }
    for (auto& series : m_pAnims) {
        for (fxCrowdAnimSet*& pSet : series) {
            rage::Relocate(pSet, map);
            for (int i = 0; i < pSet->m_count; ++i) {
                rage::RelocateObject(pSet->m_pAnims[i], map);
            }
        }
    }
    for (int i = 0; i < kMaxChoices; ++i) {
        m_moodWeights[i] = 0.0f;
        m_moods[i] = kCrowdNone;
    }
}

/** fxCrowdManager::~fxCrowdManager @ 0x8238ACE0 | size: 0x130 (was rage_ACE0) */
fxCrowdManager::~fxCrowdManager() {
    m_pReservedAfterOrders = nullptr;
    delete m_pArchetypeOrder;
    m_pArchetypeOrder = nullptr;
    delete m_pUnusedOrder;
    m_pUnusedOrder = nullptr;
    for (int i = 0; i < m_archetypeCount; ++i) {
        delete m_pArchetypes[i];
        m_pArchetypes[i] = nullptr;
    }
    for (auto& series : m_pAnims) {
        for (fxCrowdAnimSet*& pSet : series) {
            delete pSet;
            pSet = nullptr;
        }
    }
}

/** fxCrowdManager::Update @ 0x8238AE10 | size: 0x29C (was LocomotionStateAnim_AE10_g) */
void fxCrowdManager::Update() {
    constexpr float kShortTime = 0.001f;
    const int count = g_debugCrowdOption.IsSet() ? 1 : m_archetypeCount;
    gdReplayMgr& replay = *g_pReplayMgr;

    if (replay.m_state == gdReplayMgr::kRecording) {
        const pongMatchTiming& timing = *GetMatchTiming();
        for (int i = 0; i < count; ++i) {
            replayCrowdSample sample;
            m_pArchetypes[i]->GetReplaySample(sample.m_clip, sample.m_nextClip, sample.m_weight);
            sample.m_time = timing.m_lastTime;
            if (replay.HasSamples()) {
                const float earliest = replay.GetEndTime() + kShortTime;
                sample.m_time = sample.m_time >= earliest ? sample.m_time : earliest;
            }
            replay.RecordCrowdSample(i, &sample);
        }
    } else if (replay.m_state == gdReplayMgr::kPlaying) {
        for (int i = 0; i < count; ++i) {
            const replayCrowdSample& sample = replay.m_crowd[i].m_sample;
            m_pArchetypes[i]->ShowReplayPose(sample.m_clip, sample.m_nextClip, sample.m_weight);
        }
        return;
    }

    if (m_moods[0] != kCrowdNone) {
        if (m_moodCount == 1) {
            StartMood(m_moods[0]);
            m_moodCount = 0;
            m_moods[0] = kCrowdNone;
        } else if (m_moodCount > 1) {
            StartMoods();
        }
    }

    for (int i = 0; i < count; ++i) {
        const fxCrowdArchetype& archetype = *m_pArchetypes[i];
        if (archetype.m_isShown) {
            archetype.m_pPlayer->Update();
            archetype.m_pGfx->SetPose(archetype.m_pPlayer->m_pFrame);
        }
    }
}

void fxCrowdManager::StartOne(int32_t mood) {
    const fxCrowdArchetype& archetype = *m_pArchetypes[m_pArchetypeOrder->Next()];
    // There are other series only for the idle animations.
    const int32_t series = mood == kCrowdIdle ? archetype.GetSeries() : 0;
    const fxCrowdAnim* const pAnim = m_pAnims[series][mood]->GetRandom();
    archetype.m_pPlayer->Queue(pAnim);
    if (pAnim->IsOneShot()) {
        archetype.m_pPlayer->Queue(m_pAnims[series][kCrowdIdle]->GetRandom());
    }
}

/** fxCrowdManager::StartMoods @ 0x8238B0B0 | size: 0x240 (was pg_B0B0_g) */
void fxCrowdManager::StartMoods() {
    m_pArchetypeOrder->Shuffle();
    m_pUnusedOrder->Shuffle();
    for (int i = 0; i < m_moodCount; ++i) {
        const int count = static_cast<int>(std::fmaf(m_moodWeights[i], static_cast<float>(kArchetypeCount), 0.5f));
        const int32_t mood = m_moods[i];
        for (int j = 0; j < count; ++j) {
            StartOne(mood);
        }
        m_moodWeights[i] = 0.0f;
        m_moods[i] = kCrowdNone;
    }
}

/** fxCrowdManager::StartMood @ 0x8238B2F0 | size: 0x300 (was pg_B2F0_g) */
void fxCrowdManager::StartMood(int32_t mood) {
    m_pArchetypeOrder->Shuffle();
    m_pUnusedOrder->Shuffle();

    // How many do the mood before this one, this one and the next one.
    int counts[3];
    const float random = RandomPart();
    if (random < 0.6f) {
        counts[0] = 2;
        counts[1] = 8;
        counts[2] = 2;
    } else if (random < 0.8f) {
        counts[0] = 6;
        counts[1] = 6;
        counts[2] = 0;
    } else {
        counts[0] = 0;
        counts[1] = 6;
        counts[2] = 6;
    }
    if (mood == kCrowdCheerLarge || mood == kCrowdNegativeLarge) {
        counts[1] += counts[2];
        counts[2] = 0;
    } else if (mood == kCrowdIdle || mood > kCrowdUnused) {
        counts[1] += counts[0] + counts[2];
        counts[0] = 0;
        counts[2] = 0;
    }

    for (int i = 0; i < 3; ++i) {
        const int32_t actual = mood + i - 1;
        if ((actual >= kCrowdIdle && actual <= kCrowdNegativeLarge) || actual > kCrowdUnused) {
            for (int j = 0; j < counts[i]; ++j) {
                StartOne(actual);
            }
        }
    }
}

/** fxCrowdManager::OnMessage @ 0x8238B5F0 | size: 0x398 (was atSingleton_B5F0) */
void fxCrowdManager::OnMessage(const pongMessage* pMessage) {
    // The original has room for four; it reads up to three weights.
    int32_t moods[kCrowdMoodCount];
    float weights[kCrowdMoodCount] = {};
    int32_t count = 1;
    switch (pMessage->m_id) {
    case msgCrowd::kAnimClapSmall:
        moods[0] = kCrowdClapSmall;
        break;
    case msgCrowd::kAnimClapMedium:
        moods[0] = kCrowdClapMedium;
        break;
    case msgCrowd::kAnimClapLarge:
        moods[0] = kCrowdClapLarge;
        break;
    case msgCrowd::kAnimCheerSmall:
        moods[0] = kCrowdCheerSmall;
        break;
    case msgCrowd::kAnimCheerMedium:
    case msgCrowd::kAnimCheerLarge:         // as in the original
        moods[0] = kCrowdCheerMedium;
        break;
    case msgCrowd::kAnimNegativeSmall:
        moods[0] = kCrowdNegativeSmall;
        break;
    case msgCrowd::kAnimNegativeMedium:
    case msgCrowd::kAnimNegativeLarge:      // as in the original
        moods[0] = kCrowdNegativeMedium;
        break;
    case msgCrowd::kAnimStop:
    case msgGame::kEnterReplay:
    case msgGame::kExitReplay:
        moods[0] = kCrowdIdle;
        break;
    case msgCrowd::kCompound: {
        constexpr float kOneSpectator = 1.0f / kArchetypeCount;
        uint32_t bits;
        Message_ReadArguments(pMessage, "ifff", &bits, &weights[0], &weights[1], &weights[2]);
        count = GetMoods(bits, moods);
        float rest = 1.0f;
        for (int i = 0; i < count; ++i) {
            rest -= weights[i];
        }
        if (rest >= kOneSpectator) {
            weights[count] = rest;
            moods[count] = kCrowdIdle;
            ++count;
        }
        if (count <= 0) {
            return;
        }
        break;
    }
    default:
        return;
    }

    if (moods[0] == m_moods[0]) {
        return;
    }
    if (count == 1) {
        m_moodWeights[0] = 1.0f;
        m_moods[0] = moods[0];
        m_moodCount = 1;
        return;
    }
    for (int i = 0; i < kMaxChoices; ++i) {
        m_moodWeights[i] = i < count ? weights[i] : 0.0f;
        m_moods[i] = i < count ? moods[i] : static_cast<int32_t>(kCrowdNone);
    }
    m_moodCount = count;
}

/** fxCrowdManager::GetMoods @ 0x8238B988 | size: 0x1E0 (was fxAmbientMgr_B988_2hr) */
int32_t fxCrowdManager::GetMoods(uint32_t bits, int32_t* pMoods) const {
    int32_t count = 0;
    for (int32_t mood = 0; mood < kCrowdMoodCount; ++mood) {
        if (mood == kCrowdUnused) {
            continue;    // it has no bit
        }
        const int bit = mood < kCrowdUnused ? mood : mood - 1;
        if ((bits & (1u << bit)) != 0) {
            pMoods[count++] = mood;
        }
    }
    return count;
}

/** fxCrowdManager::ChooseSize @ 0x8238BB68 | size: 0x25C (was pg_BB68_g) */
void fxCrowdManager::ChooseSize() {
    constexpr int32_t kHated = -5;
    const gdLevelData& level = *g_pLevelDataManager->GetLevel(g_pGameData->m_level);

    const int32_t gameType = g_pGameData->m_gameType;
    if (gameType == gdGameData::GAME_TOURNAMENT) {
        const pongLadder& ladder = *g_pTournamentData;
        m_size = ladder.GetLadder()->m_matches[ladder.m_currentMatch]->m_crowdSize == 1;
        m_isRowdy = ladder.GetLadder()->m_matches[ladder.m_currentMatch]->m_crowdRowdiness == 1;
        return;
    }

    m_isRowdy = false;
    m_size = 0;
    const bool isExhibition = gameType == gdGameData::GAME_EXHIBITION_ONE_PLAYER ||
                              gameType == gdGameData::GAME_EXHIBITION_TWO_PLAYERS ||
                              gameType == gdGameData::GAME_ONLINE_EXHIBITION;
    if (IsHomeLevelOfAPlayer() || (!isExhibition && pongAmbiencePlayer::IsTournamentFinal())) {
        m_size = 1;
    }
    const int32_t firstBias = GetBias(level, 0);
    const int32_t secondBias = GetBias(level, 1);
    if (firstBias == kHated || secondBias == kHated) {
        m_isRowdy = true;
    }
}

/** fxCrowdManager::ChooseSpectators @ 0x8238BDC8 | size: 0x2A4 (was pg_BDC8_gen) */
void fxCrowdManager::ChooseSpectators() {
    constexpr float kLeast = 0.4f;            // @ 0x825C9A40
    constexpr float kMoreAtEnd = 0.2f;        // @ 0x825C8084
    constexpr float kMorePerBias = 0.06f;

    const gdLevelData& level = *g_pLevelDataManager->GetLevel(g_pGameData->m_level);
    if (!level.m_bHasCrowd) {
        return;
    }
    ChooseSize();

    float biases = 0.0f;
    for (int player = 0; player < gdGameData::kMaxPlayers; ++player) {
        const int32_t bias = GetBias(level, player);
        biases += static_cast<float>(bias < 0 ? -bias : bias);
    }
    float progress = 0.0f;
    if (g_pGameData->m_gameType == gdGameData::GAME_TOURNAMENT) {
        progress = static_cast<float>(g_pTournamentData->m_currentMatch) /
                   static_cast<float>(g_pTournamentData->m_matchCount);
    } else if (g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT) {
        progress = 1.0f;
    }
    const float part = std::fmaf(progress, kMoreAtEnd, biases * kMorePerBias) + kLeast;

    ForEachVisiblePiece([part](pongDrawable& drawable) {
        for (const pongDrawable::CrowdSlotList* const pList : drawable.m_pCrowdSlots) {
            if (pList == nullptr) {
                continue;
            }
            for (pongDrawable::CrowdSlot* pSlot = pList->m_pFirst; pSlot != nullptr; pSlot = pSlot->m_pNext) {
                pSlot->m_isTaken = RandomPart() < part;
            }
        }
    });
}
