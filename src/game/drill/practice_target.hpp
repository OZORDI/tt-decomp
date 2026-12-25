/**
 * practice_target.hpp — targets drawn on the table, or on the floor, in training
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/pong_draw_bucket.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/misc/rage_cm_types.hpp"

class aRandomizer;

/** Colours of a target, from $/fx/fx_target and $/fx/fx_target2. */
struct practiceTargetLook {
    practiceTargetLook();                       // @ 0x82113D10
    ~practiceTargetLook();
    void Load(rage::fiAsciiTokenizer& file);    // @ 0x82113DF8

    char*         m_pTextureName = nullptr;     // +0x00
    float         m_heightOffset = 0.001f;      // +0x04
    rage::cmVec4* m_pColor;                     // +0x08
    rage::cmVec4* m_pAltColor;                  // +0x0C  after a hit
};

/** The table halves are divided into columns and rows. Some of the areas are the target. 0x44 bytes. */
struct tableTarget {
    static constexpr int kAreaCount = 9;
    static constexpr int kLineCount = 4;

    int32_t m_isActive[kAreaCount] = {};                    // +0x00  1 = the area is part of the target
    // Lines between the areas, as fractions of half the table.
    float   m_columns[kLineCount] = {-1.0f, -0.33f, 0.33f, 1.0f};     // +0x24
    float   m_rows[kLineCount] = {-1.0f, -0.78f, -0.59f, -0.4f};      // +0x34
};

/** Targets that are used by turns. */
struct tableTargetSet {
    ~tableTargetSet();
    void Load(rage::fiAsciiTokenizer& file);    // @ 0x82113F20

    int32_t      m_count = 0;                   // +0x00
    tableTarget* m_pTargets = nullptr;          // +0x04
};

/**
 * gmPracticeTarget — vtable @ 0x82032414, as pongRenderable 0x82032428. 0x70 bytes.
 *
 * Shows either one round target at a position or the active areas of the target set.
 */
class gmPracticeTarget : public rage::datBase, public pongRenderable {
public:
    gmPracticeTarget();                         // @ 0x82112B58
    ~gmPracticeTarget() override;               // [0] @ 0x82112CC0
    virtual void Load();                        // [1] @ 0x82112DF8
    /** Adds the target to the draw buckets if it can be seen. */
    virtual void Show();                        // [2] @ 0x82113448
    void Render(int bucket) override;             // pongRenderable [0] @ 0x82113490

    /** Chooses the next target of a set at random. Works on g_pTableTargets. The other arguments are not used. */
    void SelectSet(int32_t setId, int32_t, int32_t);      // @ 0x821137B0

    /** Puts the round target anywhere on the far half of the table. The argument is not used. */
    void SetRandomPosition(int32_t);                            // @ 0x82113A98

    /** Moves the round target; `target` is the position and the radius. */
    void SetPosition(const float target[4]);                        // @ 0x82113BA8

    /**
     * Tests a position against the active areas and marks the target as hit
     * when it is inside one. The original ignores the radius it is given.
     */
    bool Contains(float radius, const float position[3]);           // @ 0x82113C38

    bool m_isVisible = true;                    // +0x14  set when the drill has targets
    bool m_isEnabled = true;                    // +0x15
    bool m_showsAreas = false;                  // +0x16  the areas instead of the round target
    bool m_isOnTable = true;                    // +0x17  keeps the position inside the table

private:
    void UpdateAreas();                         // @ 0x821132B0

    aRandomizer*       m_pOrder;                // +0x18
    uint32_t           m_reservedAfterOrder = 0;  // +0x1C  only cleared, purpose unknown
    uint32_t           m_reservedBeforeLook = 0;  // +0x20  only cleared, purpose unknown
    practiceTargetLook m_look;                  // +0x24
    practiceTargetLook m_look2;                 // +0x34  loaded but not used by this class
    int32_t            m_setId = 0;             // +0x44  target set in use
    tableTargetSet*    m_pSets = nullptr;       // +0x48

public:
    alignas(16) float m_position[3] = {};       // +0x50
    float m_radius = 1.0f;                      // +0x5C
    float m_angle = 0.0f;                       // +0x60
    bool  m_wasHit;                             // +0x64
};

/** Corners of an area on the table, 0x20 bytes. */
struct tableTargetArea {
    struct Corner {
        float m_x;
        float m_z;
    };
    Corner m_corners[4];        // +0x00  (min x, min z), (min x, max z), (max x, min z), (max x, max z)

    float MinX() const { return m_corners[0].m_x; }
    float MinZ() const { return m_corners[0].m_z; }
    float MaxX() const { return m_corners[3].m_x; }
    float MaxZ() const { return m_corners[3].m_z; }
};

extern gmPracticeTarget* g_pTableTargets;                                   // @ 0x826063A8
extern tableTargetArea   g_tableTargetAreas[tableTarget::kAreaCount];       // @ 0x82617C90
extern int32_t           g_tableTargetActive[tableTarget::kAreaCount];      // @ 0x825EB280  1 = in use
