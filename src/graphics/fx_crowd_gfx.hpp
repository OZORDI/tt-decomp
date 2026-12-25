/**
 * fx_crowd_gfx.hpp — the model of a spectator, which is drawn at many places
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/pong_draw_bucket.hpp"
#include "game/pong_drawable.hpp"
#include "platform/layout.h"
#include "rage/misc/rage_cm_types.hpp"

namespace rage {
struct crAnimFrame;
}
using rage::crAnimFrame;
struct AnimSkeleton;
struct grmGeometry;
namespace rage {
class grmShaderFx;
}
using rage::grmShaderFx;

/** fxCrowdGfx [vtable @ 0x8206AF9C], 0x43C bytes. All objects are in resource files. */
class fxCrowdGfx : public pongRenderable {
public:
    static constexpr int kMaxVisible = 256;

    explicit fxCrowdGfx(const rage::ResourceMap& map);    //     @ 0x82385730
    fxCrowdGfx(const fxCrowdGfx&) = delete;
    fxCrowdGfx& operator=(const fxCrowdGfx&) = delete;

    void Render(int bucket) override;                       // [0] @ 0x82385AB0
    /** Keeps the pose for the frame that is being filled. */
    void SaveDrawData() override;                              // [1] @ 0x82385A40
    virtual ~fxCrowdGfx();                                // [2] @ 0x823856E0, body @ 0x82385908
    virtual void Reset();                                 // [3] @ 0x82385998
    virtual void AddToBuckets();                          // [4] @ 0x823859D0

    /** Puts the skeleton into a pose. @ 0x82386380 */
    void SetPose(const crAnimFrame* pFrame);

    int32_t                  m_slotList;                  // +0x10  which of the lists of the level it uses
    int32_t                  m_boneCount;                 // +0x14
    rage::cmMatrix34*        m_pFrameMatrices[2];         // +0x18  of the bones, for the frame that is filled and the one that is drawn; owned
    rmcDrawable*             m_pDrawable;                 // +0x20  owned
    AnimSkeleton*            m_pSkeleton;                 // +0x24  owned
    grmShaderFx*             m_pShaders[2];               // +0x28  of the drawable
    const grmGeometry*       m_pGeometries[2];            // +0x30  of the drawable; the second one may be null
    pongDrawable::CrowdSlot* m_pVisibleSlots[kMaxVisible];  // +0x38
    int32_t                  m_visibleCount;              // +0x438

private:
    /** Collects the places in the picture where somebody is. @ 0x82386130 */
    void FindVisibleSlots();
    /** Tells the effects that the shaders get these parameters directly. @ 0x823862A8 */
    void DisableShaderParameters();
    /** Draws a part of the model at all visible places. @ 0x82385C88 */
    void DrawPart(grmShaderFx* pShader, const grmGeometry* pGeometry);
    /** Gives the lights of the audience to the shaders. @ 0x82385E38 */
    static void SetLights();
};
TT_ASSERT_SIZE(fxCrowdGfx, 0x43C);
