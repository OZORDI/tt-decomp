/**
 * gd_hit_tuning.cpp — loading ballfudge.xml, and the elements of motionrange.xml
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_hit_tuning.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/debug_log.h"
#include "rage/fiAssetManager.hpp"

#include <cmath>
#include <cstring>

gdMotionRangeMgr* g_pMotionRangeMgr = nullptr;  // @ 0x8271A30C
gdBallFudgeMgr* g_ballTuning = nullptr;  // @ 0x8271A300

/** Of the hit zones, in the order of pongBallHitData::xmlNodeStructHitZone. */
static const char* const kHitZoneNames[gdBallFudgeMgr::kHitZoneCount] = {    // @ 0x825C7620
    "Push", "FH", "FH_Lunge", "FH_LungeFar", "FH_Slam", "FH_Scoop", "FH_OTT", "FH_SOT", "FH_JIT", "BH",
    "BH_Lunge", "BH_LungeFar", "BH_Slam", "BH_Scoop", "BH_OTT", "BH_SOT", "BH_JIT", "SoftPush", "SoftMid",
};

/** gdBallFudgeData::IsType @ 0x821D9CC0 | size: 0x48 */
bool gdBallFudgeData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdBallFudgeData::AddValues @ 0x821D9D08 | size: 0x88 */
void gdBallFudgeData::AddValues() {
    RegisterSerializedField(this, "MinFudgeDist", &m_minFudgeDist, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxFudgeDist", &m_maxFudgeDist, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DistPerSecond", &m_distPerSecond, &g_floatFieldType, 0);
}

/**
 * gdBallFudgeMgr::Load @ 0x821D9D90 | size: 0x278
 *
 * The children of an element are the hit zones it is for; only their names count.
 */
void gdBallFudgeMgr::Load() {
    const char* const kFolder = "$/anim";
    const char* const kFileName = "ballfudge.xml";
    rage_DebugLog("Loading %s/%s...", kFolder, kFileName);
    for (gdBallFudgeData*& data : m_pByHitZone) {
        data = nullptr;
    }
    fiAssetManager_PushFolder(&g_assetManager, kFolder);
    const bool isLoaded = m_tree.Load(kFileName, 0, 1);
    --g_assetManager.m_folderDepth;
    if (!isLoaded) {
        rage_DebugLog("Could not load %s/%s!", kFolder, kFileName);
    }

    int errorCount = 0;
    for (xmlNode* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(gdBallFudgeData::kTypeId)) {
            continue;
        }
        for (const xmlNode* zone = node->m_pFirstChild; zone != nullptr; zone = zone->m_pNextSibling) {
            const char* const name = zone->GetName();
            int index = 0;
            while (index < kHitZoneCount && std::strcmp(name, kHitZoneNames[index]) != 0) {
                ++index;
            }
            if (index == kHitZoneCount) {
                rage_DebugLog("Unknown hit zone '%s'", zone->GetName());
                ++errorCount;
            } else if (m_pByHitZone[index] != nullptr) {
                rage_DebugLog("Hit zone '%s' already assigned", zone->GetName());
                ++errorCount;
            } else {
                m_pByHitZone[index] = static_cast<gdBallFudgeData*>(node);
            }
        }
    }
    for (int i = 0; i < kHitZoneCount; ++i) {
        if (m_pByHitZone[i] == nullptr) {
            rage_DebugLog("No ball fudge defined for zone '%s'", kHitZoneNames[i]);
            ++errorCount;
        }
    }
    rage_DebugLog("Done loading %s/%s", kFolder, kFileName);
    if (errorCount != 0) {
        rage_DebugLog("Errors found loading %s/%s.  Please see the above output.", kFolder, kFileName);
    }
}

/** gdMotionRange::PostLoadProperties @ 0x821DA240 | size: 0x3C. The radius fits into an area. */
void gdMotionRange::PostLoadProperties() {
    if (m_passIfInside) {
        const float smallerSize = m_sizeX - m_sizeZ >= 0.0f ? m_sizeZ : m_sizeX;
        const float largest = smallerSize * 0.5f;
        m_radius = m_radius - largest >= 0.0f ? largest : m_radius;
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdMotionRange::PostLoadChildren @ 0x821DA280 | size: 0x1C. The original only walks through the children. */
void gdMotionRange::PostLoadChildren() {
    for (const xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
    }
}

/** gdMotionRange::IsType @ 0x821DA118 | size: 0x48 */
bool gdMotionRange::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdMotionRange::AddValues @ 0x821DA160 | size: 0xE0 */
void gdMotionRange::AddValues() {
    RegisterSerializedField(this, "PassIfInside", &m_passIfInside, &g_boolFieldType, 0);
    RegisterSerializedField(this, "Radius", &m_radius, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PosX", &m_posX, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PosZ", &m_posZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SizeX", &m_sizeX, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SizeZ", &m_sizeZ, &g_floatFieldType, 0);
}

/**
 * gdMotionRange::IsPointAllowed @ 0x821DA2A0 | size: 0x128
 *
 * The radius shrinks an area on all sides and grows an obstacle.
 */
bool gdMotionRange::IsPointAllowed(float x, float z) const {
    if (m_passIfInside) {
        const float reachX = fmaf(m_sizeX, 0.5f, -m_radius);
        const float reachZ = fmaf(m_sizeZ, 0.5f, -m_radius);
        const bool isInside = x <= m_posX + reachX && x >= m_posX - reachX &&
                              z <= m_posZ + reachZ && z >= m_posZ - reachZ;
        if (!isInside) {
            return false;
        }
    } else if (!IsPointClear(x, z)) {
        return false;
    }

    for (const xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (!static_cast<const gdMotionRange*>(child)->IsPointAllowed(x, z)) {
            return false;
        }
    }
    return true;
}

/** gdMotionRange::IsPointClear @ 0x821DA3C8 | size: 0x1A4 */
bool gdMotionRange::IsPointClear(float x, float z) const {
    const float halfX = m_sizeX * 0.5f;
    const float halfZ = m_sizeZ * 0.5f;
    const float reachX = m_radius + halfX;
    const float reachZ = m_radius + halfZ;
    if (x >= m_posX + reachX || x <= m_posX - reachX ||
        z >= m_posZ + reachZ || z <= m_posZ - reachZ) {
        return true;
    }

    // Past a corner the distance to that corner decides.
    float cornerX;
    if (x > m_posX + halfX) {
        cornerX = m_posX + halfX;
    } else if (x < m_posX - halfX) {
        cornerX = m_posX - halfX;
    } else {
        return false;
    }
    float cornerZ;
    if (z > m_posZ + halfZ) {
        cornerZ = m_posZ + halfZ;
    } else if (z < m_posZ - halfZ) {
        cornerZ = m_posZ - halfZ;
    } else {
        return false;
    }
    const float offsetX = cornerX - x;
    const float offsetZ = cornerZ - z;
    return fmaf(offsetZ, offsetZ, offsetX * offsetX) >= m_radius * m_radius;
}

void gdMotionRangeMgr::Load() {
    const char* const kFolder = "$/anim";
    const char* const kFileName = "motionrange.xml";
    rage_DebugLog("Loading %s/%s...", kFolder, kFileName);
    m_pFirst = nullptr;
    fiAssetManager_PushFolder(&g_assetManager, kFolder);
    const bool isLoaded = m_tree.Load(kFileName, 0, 1);
    --g_assetManager.m_folderDepth;
    if (!isLoaded) {
        rage_DebugLog("Could not load %s/%s!", kFolder, kFileName);
    }
    m_pFirst = static_cast<gdMotionRange*>(m_tree.m_pRoot->m_pFirstChild);
    rage_DebugLog("Done loading %s/%s", kFolder, kFileName);
}
