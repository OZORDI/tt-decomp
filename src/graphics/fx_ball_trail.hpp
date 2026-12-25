/**
 * fx_ball_trail.hpp — trails of light behind the ball and behind the arm of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/player/pong_player.hpp"
#include "game/pong_draw_bucket.hpp"
#include "graphics/fx_ball_trail_shader.hpp"

#include <cstdint>

namespace rage {
class datParser;
struct ResourceMap;
}

/** Look of a trail, from the file trail.fx. [vtable @ 0x8206AC9C] */
struct fxTrailData {
    fxTrailData() {}
    /** [0] @ 0x82380B70 */
    virtual ~fxTrailData() {}
    /** The argument is not used. [1] @ 0x82380918 */
    virtual const float* GetStartColor(int unused) const { return m_startColor; }
    /** [2] @ 0x82380920 */
    virtual const float* GetEndColor(int unused) const { return m_endColor; }
    virtual void RegisterFields(rage::datParser* parser);    // [3] @ 0x82380938

    alignas(16) int32_t m_length = 2;                        // +0x10  "Length"  sections
    float   m_converge = 1.0f;                               // +0x14  "Converge"  0 = as wide at the end as at the start
    float   m_fadeOutTime = 0.5f;                            // +0x18  "FadeOutTime"  seconds
    alignas(16) float m_startColor[4] = {1, 1, 1, 1};        // +0x20  "StartColor"
    float   m_endColor[4] = {1, 1, 1, 0};                    // +0x30  "EndColor"
    uint8_t m_refractTrail = 0;                              // +0x40  "refractTrail"  shows what is behind it, distorted
    uint8_t m_drawAsVolume = 0;                                  // +0x41  "drawAsVolume"  made of pictures that face the camera
};
static_assert(sizeof(void*) != 4 || sizeof(fxTrailData) == 0x50, "fxTrailData layout");

/** Look of the trail of the ball, whose color tells the spin. [vtable @ 0x8206ACB4] */
struct fxBallTrailData : fxTrailData {
    static constexpr int kPowerCount = 4;    // "ball_normal", "ball_partial_itz", "ball_full_itz", "ball_max_itz"
    static constexpr int kSpinCount  = 9;    // see fxSpinDirection

    fxBallTrailData();                                       // @ 0x82380A50
    void RegisterFields(rage::datParser* parser) override;   // [3] @ 0x82380BB8
    /** [4] @ 0x82380928 */
    virtual const float* GetSpinColor(int direction) const { return m_spinColors[direction]; }

    alignas(16) uint8_t m_reservedFlag = 0;                  // +0x50  only cleared, purpose unknown
    int32_t m_reservedNumber = 0;                            // +0x54  only cleared, purpose unknown
    float   m_lengths[kPowerCount];                          // +0x58  "trail_length_%s"  sections
    float   m_alphaScales[kPowerCount];                      // +0x68  "swing_power_alpha_scale_%s"
    alignas(16) float m_spinColors[kSpinCount][4];           // +0x80  "trail_color_%s"
};
static_assert(sizeof(void*) != 4 || sizeof(fxBallTrailData) == 0x110, "fxBallTrailData layout");

/** [vtable @ 0x8206ACD0] The object at *0x8271A394 is of a derived class [vtable @ 0x82059228]. */
class fxTrailDataMgr {
public:
    enum Kind { kBallNormal, kCreaturePower, kBallComet, kKindCount };

    fxTrailDataMgr();              // @ 0x82380D38
    virtual ~fxTrailDataMgr();     // [0] @ 0x82380E80, body @ 0x82380ED0

    void LoadTuning();             // @ 0x82380F38

    fxTrailData* m_pData[kKindCount];    // +0x04
};

extern fxTrailDataMgr* g_pTrailDataMgr;    // @ 0x8271A394

/** Trail behind a line that moves. [vtable @ 0x8206ACDC] */
class fxTrail : public pongRenderable {
public:
    static constexpr int kMaxSections = 240;

    /** The two ends of the line at one time. */
    struct Section {
        vec3 m_ends[2];
    };

    fxTrail() : m_pData(nullptr), m_pShader(nullptr) { fxTrail::Reset(); }
    /** For a trail in a file, which keeps m_pData and m_pShader. Inlined in 0x82198BA0. */
    explicit fxTrail(const rage::ResourceMap&) { fxTrail::Reset(); }
    void Render(int bucket) override;                          // [0] @ 0x823817E8
    void SaveDrawData() override;                                 // [1] @ 0x82382150
    /** Removes all sections. */
    virtual void Reset();                                    // [2] @ 0x82381150
    virtual void SetLook(int kind, int32_t power, fxBallTrailShader* shader);          // [3] @ 0x82381208
    /** Adds sections on the way to a position, one for each centimetre. @ 0x82381238 */
    virtual void AddPosition(const vec3* position, const vec3* otherEnd);              // [4]
    /** Adds the line between `end` and `otherEnd`. The other two are where they were before. @ 0x823814F8 */
    virtual void AddSection(const vec3* end, const vec3* endBefore, const vec3* otherEnd,
                            const vec3* otherEndBefore);                               // [5]
    /** Makes the trail shorter if it is fading out. */
    virtual void UpdateFade();                               // [6] @ 0x82381780

    int32_t m_end;                              // +0x10  where the next section goes
    int32_t m_count;                            // +0x14
    alignas(16) Section m_sections[kMaxSections];    // +0x20  a ring
    Section m_normals[kMaxSections];            // +0x1E20  only of those added with AddSection
    float   m_fadeTime;                         // +0x3C20  seconds left, negative = not fading out
    float   m_fadeStartScale;                   // +0x3C24  m_lengthScale when that began
    const fxTrailData* m_pData;                 // +0x3C28
    fxBallTrailShader* m_pShader;               // +0x3C2C
    int32_t m_frameEnds[2];                     // +0x3C30  copies for the frames that are drawn
    int32_t m_frameCounts[2];                   // +0x3C38
    Section m_frameSections[2][kMaxSections];   // +0x3C40
    Section m_frameNormals[2][kMaxSections];    // +0x7840
    vec3    m_lastPosition;                     // +0xB440  of AddPosition
    vec3    m_firstPosition;                    // +0xB450
    bool    m_isFirst;                          // +0xB460  AddPosition has not been called yet
    float   m_reservedAfterIsFirst;             // +0xB464  only cleared, purpose unknown
    float   m_lengthScale;                      // +0xB468
    float   m_alpha;                            // +0xB46C
    int32_t m_power;                            // +0xB470  index into the arrays of fxBallTrailData

protected:
    /** The last argument is 1 for the ball and 0 for others and is not used. @ 0x82381868 */
    void DrawSections(const float* startColor, const float* endColor, int unused) const;

private:
    void DrawVolume(int frame, const float* startColor, const float* endColor) const;    // inlined
    void DrawStrip(int frame, const float* startColor, const float* endColor) const;     // inlined
};
static_assert(sizeof(void*) != 4 || sizeof(fxTrail) == 0xB480, "fxTrail layout");

/** [vtable @ 0x820571B8] */
class fxBallTrail : public fxTrail {
public:
    fxBallTrail();                      // @ 0x822812A8
    void Render(int bucket) override;     // [0] @ 0x82382450
    void SaveDrawData() override;            // [1] @ 0x82382230

    alignas(16) float m_frameStartColors[2][4];  // +0xB480
    float m_frameEndColors[2][4];       // +0xB4A0
    bool  m_isShown[2];                 // +0xB4C0
};
static_assert(sizeof(void*) != 4 || sizeof(fxBallTrail) == 0xB4D0, "fxBallTrail layout");
