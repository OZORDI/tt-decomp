/**
 * gd_game_data.cpp — settings of the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_game_data.hpp"

#include "game/random_order.hpp"
#include "gd_char_data.hpp"
#include "gd_cr_data.hpp"
#include "gd_unlock_data.hpp"
#include "gd_unlock_mgr.hpp"
#include "rage/sys_param.hpp"

sysParam g_winningScore("winningscore");         // @ 0x825CB208
sysParam g_gamesPerMatch("gamespermatch");       // @ 0x825CB21C

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

/** gdGameData::IsOnlineMatch @ 0x821C9D68 | size: 0x60 */
bool gdGameData::IsOnlineMatch() const {
    return (m_unk14E || m_unk154 != 0) && m_unk14C;
}

namespace {

/** The next number of a list of `count`, from the other end after the last. */
int32_t StepInList(int32_t index, int32_t step, int32_t count) {
    index += step;
    if (count == 1) {
        return 0;
    }
    if (count < 1) {
        return index;
    }
    return index % count + (index < 0 ? count : 0);
}

}  // namespace

/** gdGameData::CalculateVariation @ 0x821C95A8 | size: 0x2C8 */
int32_t gdGameData::CalculateVariation(int player, int32_t character, int32_t lod, int32_t choice) {
    PlayerSetup& setup = m_players[player];
    if (setup.m_character != character || setup.m_lod != lod) {
        setup = {character, -1, lod};
    }
    PlayerSetup& wish = m_wishes[player];
    wish = setup;

    const gdCrData* const creature = g_pCharDataMgr->m_ppCharacters[character]->m_pCreature;
    const int32_t count = creature->m_variationCount;
    if (choice >= 0 && choice < count) {
        setup.m_variation = choice;
        wish.m_variation = choice;
        return choice;
    }
    if (choice == VARIATION_KEEP && setup.m_variation >= 0 && setup.m_variation < count) {
        return setup.m_variation;
    }

    int32_t variation = -1;
    if (choice == VARIATION_RANDOM) {
        variation = NextRandom() % count;
    } else if (choice != VARIATION_KEEP && choice != VARIATION_FIRST) {
        variation = setup.m_variation;
    }
    const bool isBackwards = choice != VARIATION_KEEP && choice != VARIATION_FIRST && choice != VARIATION_RANDOM &&
                             choice != VARIATION_NEXT;
    bool isTaken = true;
    int attempt = 0;
    for (; isTaken && (attempt == 0 || attempt < count); ++attempt) {
        variation = StepInList(variation, isBackwards ? -1 : 1, count);
        if (attempt == 0) {
            wish.m_variation = variation;
        }
        isTaken = g_pUnlockMgr->IsLockedForAll(UNLOCK_GROUP_OUTFITS, creature->m_modelNames[0][variation]);
        for (int other = 0; other < kMaxPlayers && !isTaken; ++other) {
            isTaken = other != player && m_players[other].m_character == character &&
                      m_players[other].m_variation == variation;
        }
    }
    if (attempt >= count) {     // also if the last one is free
        rage_debugLog("gdGameData::CalculateVariation() - unable to find unique variation for player %d", player);
    }
    setup.m_variation = variation;
    return variation;
}
