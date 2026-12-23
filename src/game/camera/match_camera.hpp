/**
 * match_camera.hpp — the camera of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "camera_shake.hpp"
#include "pong_camera.hpp"

class crAnimation;
namespace rage {
struct cmTuningDiff;
}

/**
 * CMtoCSAdapter — vtable @ 0x82036844, 0x11B0 bytes. Shows what the camera machine of the shot computes.
 *
 * What the machine does depends on tunables. There are changes to them for each kind of shot, which are chosen by the
 * screen, the number of players and, for inline cinematics, by what happens in them.
 */
class CMtoCSAdapter : public camBaseCS {
public:
    static constexpr int kInlineTypeCount = 14;

    /** The bits of the number of a variant; the opposites are "high", "_near" and "_back". */
    enum InlineVariant {
        kInlineLow = 4,
        kInlineFar = 2,
        kInlineFore = 1,
        kInlineVariantCount = 8,
    };

    /** The files for one screen and number of players. */
    enum TuningGroup {
        kWide = 0,
        kWideTwoPlayers = 1,
        kNarrow = 2,                                      // 4:3
        kNarrowTwoPlayers = 3,
        kTuningGroupCount = 4,
    };

    /** The files of inline cinematics: one for the speed, and the rest as above. */
    enum InlineTuningGroup {
        kInlineFast = 0,
        kInlineMedium = 1,
        kInlineSlow = 2,
        kInlineTwoPlayers = 3,
        kInlineNarrow = 4,
        kInlineNarrowTwoPlayers = 5,
        kInlineTuningGroupCount = 6,
    };

    struct ShakeTuning {
        rage::cmTuningDiff* m_pContinuous = nullptr;
        rage::cmTuningDiff* m_pStomp = nullptr;
    };

    /** Of the vibration that starts at 0x82166678. What the values mean has not been found out. */
    struct Ramp {
        bool  m_unk00 = false;
        float m_unk04[6] = {};                            // +0x04
    };

    explicit CMtoCSAdapter(pongCMCamera* pCamera);        //      @ 0x8216EE68
    ~CMtoCSAdapter() override = default;                  // [0]  @ 0x8216E968
    void Reset() override;                                // [8]  @ 0x8216F828
    void Update() override;                               // [9]  TODO: 0x821709F8, 0x1574 bytes

    void SetShot(const class camShot* pShot);             // TODO: 0x82172580, 0x478 bytes
    /** Tells the machine where a camera is. @ 0x821722F8 */
    void SetMatrix(const rage::cmMatrix34* pMatrix);

    /**
     * Chooses the changes to the tunables.
     *   shot        position in the set of shots: 0 to 2 for the camera at the end of the table (low, medium, high),
     *               3 to 5 for the one at its side (three-quarter, side, from above)
     *   inlineType  0 to 13, or negative without an inline cinematic
     *   speed       0: fast, 1: medium, or else slow
     * @ 0x82171F70
     */
    void SelectTuning(int32_t shot, int32_t inlineType, bool isNear, bool isBack, int32_t speed);

    /** Follows the ball of a replay to where it crosses the middle of the table. @ 0x821708F0 */
    void UpdateBallPath();

    /** Finds out which of the players and the ball an animated camera has in its picture. TODO: 0x82170430 */
    void CheckViewOfAnimation(const gdCamData* pCamera);
    /** The same for a given view. The angle is in radians. TODO: 0x8216FAF0 */
    void CheckView(float fieldOfView, float aspectRatio, const rage::cmMatrix34& matrix);

    bool                m_unkC0 = true;                   // +0xC0  copied to ActiveCamera at each new shot
    bool                m_unkC1 = true;                   // +0xC1
    bool                m_unkC2 = true;                   // +0xC2
    bool                m_unkC3 = true;                   // +0xC3
    bool                m_unkC4 = false;                  // +0xC4
    bool                m_isOneshot = false;              // +0xC5  the shot runs once, as its graph says
    bool                m_unkC6 = true;                   // +0xC6
    bool                m_unkC7 = true;                   // +0xC7
    bool                m_unkC8 = false;                  // +0xC8
    rage::cmVec4        m_unkD0;                          // +0xD0  cleared for each new shot, except within a sequence
    float               m_startTime = 0.0f;               // +0xE0  how far into its movement the shot starts
    rage::cmVec4        m_unkF0;                          // +0xF0  mixtures of the positions of the ball and the players
    rage::cmVec4        m_unk100;                         // +0x100
    rage::cmVec4        m_unk110;                         // +0x110
    rage::cmVec4        m_unk120;                         // +0x120  the one that the animation tracks
    pongCMCamera*       m_pCMCamera;                      // +0x130
    crAnimation*        m_pAnimation = nullptr;           // +0x134  these three are from gdCamData
    int32_t             m_animType = -1;                  // +0x138
    int32_t             m_trackingType = -1;              // +0x13C
    bool                m_unk140 = false;                 // +0x140
    bool                m_unk141 = false;                 // +0x141  cleared at the end of a replay
    bool                m_unk142 = false;                 // +0x142
    rage::cmVec4        m_unk150[2];                      // +0x150  positions from the replay, by side of the table
    float               m_unk170[2] = {1.0f, 1.0f};       // +0x170  of the players when the shot started
    rage::cmVec4        m_unk180[2];                      // +0x180
    rage::cmVec4        m_ballPosition;                   // +0x1A0  in the last frame of the replay
    rage::cmVec4        m_ballPathOrigin;                 // +0x1B0  where it crosses the line z = 0
    float               m_ballPathBearing = 0.0f;         // +0x1C0
    rage::cmVec4        m_unk1D0;                         // +0x1D0
    rage::cmVec4        m_unk1E0;                         // +0x1E0
    bool                m_unk1F0 = false;                 // +0x1F0
    bool                m_unk1F1 = false;                 // +0x1F1
    bool                m_unk1F2 = false;                 // +0x1F2
    int32_t             m_unk1F4 = 0;                     // +0x1F4
    uint32_t            m_unk1F8[2] = {};                 // +0x1F8
    bool                m_unk200 = false;                 // +0x200
    bool                m_unk201 = false;                 // +0x201
    int32_t             m_unk204 = 0;                     // +0x204
    int32_t             m_unk208 = 0;                     // +0x208
    bool                m_unk20C;                         // +0x20C  the machine moves the camera, not an animation
    rage::cmTuningDiff* m_pShotTuning;                    // +0x210  of a shot that is not one of those below

    rage::cmTuningDiff* m_pEndTuning[kTuningGroupCount][3];   // +0x214  low, medium, high
    rage::cmTuningDiff* m_pSideTuning[kTuningGroupCount][3];  // +0x244  three-quarter, side, from above
    rage::cmTuningDiff* m_pInlineTuning[kInlineTuningGroupCount][kInlineTypeCount][kInlineVariantCount];  // +0x274
    ShakeTuning         m_shakeTuning;                    // +0xCF4
    ShakeTuning         m_inlineShakeTuning[kInlineTypeCount];    // +0xCFC

    cameraShake         m_shakes[2];                      // +0xD70
    cameraShake         m_shake1030;                      // +0x1030
    Ramp                m_ramp;                           // +0x1190

private:
    /** Loads the files with changes to the tunables. @ 0x8216F0D8 */
    void LoadTuning();
};
