/**
 * ball_spin.hpp — the arcs of light around the ball that show its spin
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/match/pong_context.hpp"
#include "game/player/pong_player.hpp"
#include "game/pong_draw_bucket.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/data/dat_base.hpp"

#include <cstddef>
#include <cstdint>

struct phMat44;
namespace rage { class datParser; }

/** Directions of a spin as the camera sees it. The names are those of ballspin.fx, "topleftspin". */
enum fxSpinDirection {
    kTopSpin, kTopLeftSpin, kLeftSpin, kBackLeftSpin, kBackSpin, kBackRightSpin, kRightSpin, kTopRightSpin, kNoSpin,
    kNumSpins
};

/** Look of the spin, from the file ballspin.fx. Each kind reads a part of the values only. */
struct fxBallSpinData {
    /** [0] in all three vtables; the wisps also have a destructor there. */
    virtual void RegisterFields(rage::datParser* parser);   // body @ 0x82388100

    /** Which color a spin has. @ 0x823881C0 */
    int GetDirection(const vec3* angularVelocity, const vec3* velocity) const;

    alignas(16) uint8_t m_axisSpin;                 // +0x10  "AxisSpin"  0 = "MinTopspin" is added
    float   m_radius;                               // +0x14  "Radius"  distance from the ball
    float   m_minTopspin;                           // +0x18  "MinTopspin"
    alignas(16) float m_colors[kNumSpins][4];  // +0x20
    uint8_t m_hasFixedDirection;                    // +0xB0
    int32_t m_fixedDirection;                       // +0xB4
    alignas(16) float m_maxAngVel;                  // +0xC0  "MaxAngVel"  of the arcs, radians per second
    int32_t m_numArcs;                             // +0xC4  "NumArcs"
    float   m_lineSpread;                           // +0xC8  "LineSpread"
    float   m_primaryAngle;                         // +0xCC  "PrimaryAngle"  length of an arc
    float   m_radMin;                               // +0xD0  "m_radMin"
    float   m_radMax;                               // +0xD4  "m_radMax"
    float   m_spawnRate;                            // +0xD8  "m_spawnRate"
    float   m_lifeTime;                             // +0xDC  "m_lifeTime"
    int32_t m_numLines;                            // +0xE0  "NumLines"
    float   m_secondaryAngle;                       // +0xE4  "SecondaryAngle"
};
static_assert(sizeof(void*) != 4 || sizeof(fxBallSpinData) == 0xF0, "fxBallSpinData layout");

/** [vtable @ 0x8206B37C] */
struct fxBallSpinLineData : fxBallSpinData {
    fxBallSpinLineData();                                     // @ 0x823882D8
    void RegisterFields(rage::datParser* parser) override;    // [0] @ 0x82388408
};
/** [vtable @ 0x8206B388] */
struct fxBallSpinTexData : fxBallSpinLineData {
    void RegisterFields(rage::datParser* parser) override;    // [0] @ 0x82388500
};
/** [vtable @ 0x8206B394] */
struct fxBallSpinWispData : fxBallSpinLineData {
    void RegisterFields(rage::datParser* parser) override;    // [0] @ 0x823885B8
    virtual ~fxBallSpinWispData() {}                          // [1] @ 0x823880B8
};

/** [vtable @ 0x8206B3A4] The object at *0x8271A7F8 is of a derived class [vtable @ 0x8205921C]. */
class fxBallSpinDataMgr : public rage::datBase {
public:
    struct Look {
        fxBallSpinData* m_pLines;     // "spin_lines_a"
        fxBallSpinData* m_pTexture;   // "spin_tex_a"
        fxBallSpinData* m_pWisps;     // "spin_wisp_a"
    };
    static constexpr int kLookCount = 3;

    fxBallSpinDataMgr();              // @ 0x82388670
    ~fxBallSpinDataMgr() override;    // [0] @ 0x82388788, body @ 0x823887D8

    void LoadTuning();                // @ 0x82388838

    Look    m_looks[kLookCount];      // +0x04
    int32_t m_lookCount;              // +0x28  "Number"
    int32_t m_currentLook;            // +0x2C
};
static_assert(sizeof(void*) != 4 || sizeof(fxBallSpinDataMgr) == 0x30, "fxBallSpinDataMgr layout");

extern fxBallSpinDataMgr* g_ballSpinLooks;    // @ 0x8271A7F8
extern grcTexture* g_pBallTrailTexture;       // @ 0x82606694  "ball_trail"

/** [vtables @ 0x8206B3B0, 0x8206B3D0 (+0x10)] */
class fxBallSpin : public pongRenderable, public msgMsgSink {
public:
    fxBallSpin() { Clear(); }

    void SaveDrawData() override;                              // [1] @ 0x82388B70
    virtual void Init();                                  // [2] @ 0x82388978
    virtual void Reset();                                 // [3] @ 0x82388A00
    virtual void SetData(const fxBallSpinData* data);     // [4] @ 0x82280898
    virtual void Update() = 0;                            // [5]
    void Process(const pongMessage* message) override;  // [1] of the message sink, @ 0x82388A88
    ~fxBallSpin() override {}                             // [0] of the message sink, @ 0x822824A0, body @ 0x82281308

    const fxBallSpinData* m_pData;         // +0x14
    bool    m_isShown[2];                  // +0x18  in each of the two frames
    float   m_frameFade[2];                // +0x1C
    float   m_fade;                        // +0x24  0 to 1
    alignas(16) vec3 m_frameMatrices[2][4];  // +0x30  of the ball
    vec3    m_frameVelocities[2];          // +0xB0
    vec3    m_initialAngularVelocities[2];  // +0xD0  the same as m_frameAngularVelocities
    vec3    m_frameAngularVelocities[2];   // +0xF0

private:
    /** Expanded inline. */
    void Clear() {
        m_isShown[0]   = true;
        m_isShown[1]   = true;
        m_fade         = 1.0f;
        m_frameFade[0] = 1.0f;
        m_frameFade[1] = 1.0f;
        for (int i = 0; i < 2; ++i) {
            m_frameVelocities[i]        = {};
            m_initialAngularVelocities[i] = {};
            m_frameAngularVelocities[i] = {};
        }
    }
};
static_assert(sizeof(void*) != 4 || sizeof(fxBallSpin) == 0x110, "fxBallSpin layout");

/** The arcs around the ball. The binary has no table of this class; the messages of Update name it. */
class fxBallSpinLines : public fxBallSpin {
public:
    void Reset() override;             // [3] @ 0x82388C58
    void Update() override;            // [5] @ 0x82388D70
    /** An arc around `axis` with the middle in the direction of row 1 of `matrix`. Not called. [6] @ 0x82389740 */
    virtual void DrawArc(const phMat44* matrix, const vec3* axis, const float* color, float radius) const;

    vec3    m_OrbitMtx[2][4];     // +0x110  name from a debug text; row 2 is the axis of the arcs, row 1 their beginning
    float   m_orbitAngle;              // +0x190  radians
    float   m_spinAmount;              // +0x194  0 to 1, square of the part of the full spin
    int32_t m_lineCount;               // +0x198
};

/** Arcs made of small pictures. [vtables @ 0x820572A8, 0x820572CC (+0x10)] */
class fxBallSpinTex : public fxBallSpinLines {
public:
    void Render(int bucket) override;    // [0] @ 0x82389248
};
static_assert(sizeof(void*) != 4 || sizeof(fxBallSpinTex) == 0x1A0, "fxBallSpinTex layout");
