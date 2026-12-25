/**
 * match_camera.hpp — the camera of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "camera_shake.hpp"
#include "pong_camera.hpp"

namespace rage {
struct crAnimation;
}
using rage::crAnimation;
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
        rage::cmTuningDiff* m_pContinuous;
        rage::cmTuningDiff* m_pStomp;
    };

    /** The tilt of the "swing camera", which rises, holds and falls after a hard hit. */
    struct Tilt {
        /** Starts it, or lets it rise again from where it is. Expanded inline in the original. */
        void Start();
        /** Ends it and prepares the next one. Expanded inline in the original. */
        void Prepare();
        /** Takes the two values for the shot in use. @ 0x8216CF48 */
        void LoadValues();
        /** Expanded inline in the original. */
        float GetValue() const;

        bool  m_isActive = false;                         // +0x00
        float m_rest = 0.0f;                              // +0x04
        float m_peak = 0.0f;                              // +0x08
        float m_riseTime = 0.0f;                          // +0x0C
        float m_holdTime = 0.0f;                          // +0x10
        float m_fallTime = 0.0f;                          // +0x14
        float m_time = 0.0f;                              // +0x18
    };

    /** The shift of the "swing camera" to one side, to follow the player at the near end. */
    struct SideShift {
        /**
         * Starts it if a ball at this place, with this velocity, will reach the player's end of the table.
         * Both are x and z. @ 0x8216C820
         */
        bool Start(const float* pPosition, const float* pVelocity, bool isCameraPosZ);

        bool m_isEnabled = false;                         // +0x00
        bool m_state = false;                             // +0x01  the direction
        bool m_isServe = false;                           // +0x02
    };

    explicit CMtoCSAdapter(pongCMCamera* pCamera);        //      @ 0x8216EE68
    ~CMtoCSAdapter() override = default;                  // [0]  @ 0x8216E968
    void Reset() override;                                // [8]  @ 0x8216F828
    void Update() override;                               // [9]  @ 0x821709F8

    /** Prepares everything that the kind of shot decides. @ 0x82172580 */
    void SetShot(const camShot* pShot);
    /** Tells the machine where a camera is. @ 0x821722F8 */
    void SetMatrix(const rage::Matrix34* pMatrix);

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

    /** Finds out which of the players and the ball an animated camera has in its first picture. @ 0x82170430 */
    void CheckViewOfAnimation(const gdCamData* pCamera);
    /** The same for a given view. The angle is in radians. @ 0x8216FAF0 */
    void CheckView(float fieldOfView, float aspectRatio, const rage::Matrix34& matrix);

    /** Mixes the positions of the players, their paddles and the ball. @ 0x82170640 */
    void UpdateCentroids();

    /**
     * Moves an animated camera from the middle of the table to what the animation is relative to, and turns it
     * to what it tracks. @ 0x8216FDA0
     */
    void PlaceAnimatedCamera(rage::Matrix34* pMatrix, const gdCamData* pCamera, bool isMirrored) const;

    bool                m_isCameraPosZ = true;            // +0xC0  copied to ActiveCamera at each new shot
    bool                m_isMainCameraPosZ = true;        // +0xC1
    bool                m_isVertigoEnabled = true;        // +0xC2
    bool                m_isAspectRatioEnabled = true;    // +0xC3
    bool                m_isCameraReset = false;          // +0xC4  unless the shot begins with a change of the kind of camera
    bool                m_isOneshot = false;              // +0xC5  the shot runs once, as its graph says
    bool                m_isInlineCameraAllowed = true;   // +0xC6
    bool                m_isCutSceneCameraAllowed = true;  // +0xC7
    bool                m_reservedAfterCutScene = false;  // +0xC8  purpose unknown
    rage::cmVec4        m_animBaseVector;                 // +0xD0  cleared for each new shot, except within a sequence
    float               m_startTime = 0.0f;               // +0xE0  how far into its movement the shot starts
    // Of a player, that player's paddle and the ball, or of both players and the ball.
    rage::cmVec4        m_centroidPPBA;                   // +0xF0
    rage::cmVec4        m_centroidPPBB;                   // +0x100
    rage::cmVec4        m_centroidPPB;                    // +0x110
    rage::cmVec4        m_trackingCentroid;               // +0x120  the one that the camera tracks
    pongCMCamera*       m_pCMCamera;                      // +0x130
    crAnimation*        m_pAnimation = nullptr;           // +0x134  these three are from gdCamData
    int32_t             m_animType = -1;                  // +0x138
    int32_t             m_trackingType = -1;              // +0x13C
    bool                m_isSideNegZ = false;             // +0x140  this one too
    bool                m_isLineParityNegX = false;       // +0x141  cleared at the end of a replay
    bool                m_reservedAfterParity = false;    // +0x142  only cleared, purpose unknown
    // The two players, the one at the side of the server first.
    rage::cmVec4        m_endPositions[2];                // +0x150  in the replay when the animation of the camera ends
    float               m_rootHeights[2] = {1.0f, 1.0f};  // +0x170  when the shot started
    rage::cmVec4        m_paddleOffsets[2];               // +0x180  from the root bone, when the shot started
    rage::cmVec4        m_ballPosition;                   // +0x1A0  in the last frame of the replay
    rage::cmVec4        m_ballPathOrigin;                 // +0x1B0  where it crosses the line z = 0
    float               m_ballPathBearing = 0.0f;         // +0x1C0
    rage::cmVec4        m_inlinePosition = {};            // +0x1D0
    rage::cmVec4        m_inlineLookAt = {};              // +0x1E0
    SideShift           m_sideShift;                      // +0x1F0
    int32_t             m_rallyCount = 0;                 // +0x1F4
    uint32_t            m_paddingAfterRallyCount[2];      // +0x1F8
    bool                m_isTossing[2] = {};              // +0x200
    int32_t             m_moveModes[2] = {};              // +0x204  by side of the table
    bool                m_isMachineCamera;                // +0x20C  the machine moves the camera, not an animation
    rage::cmTuningDiff* m_pShotTuning;                    // +0x210  of a shot that is not one of those below

    rage::cmTuningDiff* m_pEndTuning[kTuningGroupCount][3];   // +0x214  low, medium, high
    rage::cmTuningDiff* m_pSideTuning[kTuningGroupCount][3];  // +0x244  three-quarter, side, from above
    rage::cmTuningDiff* m_pInlineTuning[kInlineTuningGroupCount][kInlineTypeCount][kInlineVariantCount];  // +0x274
    ShakeTuning         m_shakeTuning;                    // +0xCF4
    ShakeTuning         m_inlineShakeTuning[kInlineTypeCount];    // +0xCFC

    cameraShake         m_shakes[2];                      // +0xD70
    cameraShake         m_reservedShake;                  // +0x1030  only constructed and cleared, purpose unknown
    Tilt                m_swingTilt;                      // +0x1190

private:
    /** Whether a point is in the picture of a camera. @ 0x821723D8 */
    bool IsInView(const rage::Matrix34& matrix, const rage::cmVec4& point, float fieldOfView,
                  float aspectRatio) const;
    /** Loads the files with changes to the tunables. @ 0x8216F0D8 */
    void LoadTuning();
};
