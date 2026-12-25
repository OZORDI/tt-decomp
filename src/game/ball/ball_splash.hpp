/**
 * ball_splash.hpp — the marks of the ball where it hits the table or a paddle, and its shadow
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/match/pong_context.hpp"
#include "game/player/pong_player.hpp"
#include "game/pong_draw_bucket.hpp"

#include <cstddef>
#include <cstdint>

namespace rage { class datParser; }

/** Look of a mark, from the file ballsplash.fx. Sizes are width and height, times are seconds. */
struct fxBallSplashLook {
    uint8_t m_isEnabled = 1;                             // +0x00  "Enable"
    alignas(16) float m_topspinColor[4] = {1, 1, 1, 1};  // +0x10  "TopSpinColor"
    float   m_backspinColor[4] = {1, 1, 1, 1};           // +0x20  "BackSpinColor"
    float   m_noSpinColor[4]   = {1, 1, 1, 1};           // +0x30  "NoSpinColor"
    float   m_beginSize[2]     = {0.0f, 0.0f};           // +0x40  "BeginSize"
    float   m_endSizeSmall[2]  = {0.5f, 0.5f};           // +0x48  "EndSizeSmall"
    float   m_endSizeLarge[2]  = {1.0f, 1.0f};           // +0x50  "EndSizeLarge", for topspin
    float   m_scaleTimeFast    = 0.1f;                   // +0x58  "ScaleTimeFast", for topspin
    float   m_scaleTimeSlow    = 0.3f;                   // +0x5C  "ScaleTimeSlow"
    float   m_maxRotAngle      = 6.2831855f;             // +0x60  "MaxRotAngle"

    /** @ 0x82389950 */
    void RegisterFields(rage::datParser* parser);
};
static_assert(sizeof(fxBallSplashLook) == 0x70, "fxBallSplashLook layout");

/** [vtables @ 0x82057198 (message sink), 0x820571A8 (+0x04)] */
class fxBallSplash2D : public pongMessageSink, public pongRenderable {
public:
    enum MarkId { kPaddleMark, kTableMark, kMarkCount };

    /** A picture before the paddle or on the table that turns around. */
    struct Mark {
        uint8_t m_isActive;            // +0x00
        float   m_corners[4][2];       // +0x04  x and y before the paddle, x and z on the table
        alignas(16) vec3 m_position;   // +0x30
        float   m_age;                 // +0x40  seconds
        float   m_startAngle;          // +0x44
        float   m_turn;                // +0x48  angle that is added until the end

        Mark() = default;
        Mark(const Mark&) = default;
        /** Member by member, so the padding keeps its bytes. */
        Mark& operator=(const Mark& other) {
            m_isActive = other.m_isActive;
            for (int corner = 0; corner < 4; ++corner) {
                m_corners[corner][0] = other.m_corners[corner][0];
                m_corners[corner][1] = other.m_corners[corner][1];
            }
            m_position   = other.m_position;
            m_age        = other.m_age;
            m_startAngle = other.m_startAngle;
            m_turn       = other.m_turn;
            return *this;
        }

        void Reset();                  // expanded inline in the original
    };

    fxBallSplash2D() { Reset(); }

    /** Forgets the looks and the textures. Inlined in pongShell::CreateManagers. */
    static void ResetLooks();
    /** Reads the looks and the textures. @ 0x82389AC8 */
    static void LoadTuning();

    void Process(const pongMessage* message) override;    // [1] @ 0x82389C50
    void Render(int bucket) override;                         // [0] of the renderable, @ 0x8238A488
    void SaveDrawData() override;                                // [1] of the renderable, @ 0x8238A328

    fxBallSplash2D* Reset();           // @ 0x82389BD8
    void Update();                     // @ 0x82389FD8

    Mark m_marks[kMarkCount];                    // +0x020
    Mark m_frameMarks[2][kMarkCount];            // +0x0C0  copies for drawing
    vec3 m_frameVelocities[2];                   // +0x200  of the ball
    vec3 m_frameAngularVelocities[2];            // +0x220

private:
    /** Starts a mark at the ball. @ 0x8238A8C8, for the paddle expanded inline */
    void StartMark(int mark);
};
static_assert(sizeof(fxBallSplash2D::Mark) == 0x50, "fxBallSplash2D::Mark layout");
static_assert(sizeof(void*) != 4 || offsetof(fxBallSplash2D, m_frameVelocities) == 0x200, "fxBallSplash2D layout");
static_assert(sizeof(void*) != 4 || sizeof(fxBallSplash2D) == 0x240, "fxBallSplash2D layout");

extern fxBallSplashLook g_ballSplashLooks[fxBallSplash2D::kMarkCount];    // @ 0x82630730

/** Shadow of the ball. Only the place of the ball is kept; nothing is drawn. [vtable @ 0x82057188] */
class fxBallShadow : public pongRenderable {
public:
    /** Reads the color, the scale and the texture, which nothing uses. @ 0x8238A968 */
    static void LoadTuning();

    void Render(int) override {}    // [0]
    void SaveDrawData() override;      // [1] @ 0x8238AA68
};
