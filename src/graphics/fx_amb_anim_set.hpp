/**
 * fx_amb_anim_set.hpp — the animations of a bystander, played one after another
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "fx_lvl_anim.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/at_map.hpp"
#include "rage/at_queue.hpp"
#include "rage/misc/rage_cm_types.hpp"

/** fxAmbAnimData — how an animation is played, and where. Vtable 0x8206AA74, 0x70 bytes. */
struct fxAmbAnimData : fxLvlAnimData {
    fxAmbAnimData() { m_playCount = 1; }
    /** For an object in a resource file. Expanded inline in the original. */
    explicit fxAmbAnimData(const rage::ResourceMap& map);

    /** Reads the numbers too, each after a word, and an optional "LevelPiece:". */
    void Load(rage::fiAsciiTokenizer& tokenizer) override;       // [1] @ 0x8237F0E0

    alignas(16) rage::cmVec4 m_rotation = {};    // +0x20  Euler angles
    bool         m_isMoving = false;             // +0x30  from m_position to m_end, in m_moveTime; the animation repeats
    bool         m_isFacingEnd = false;          // +0x31  while it moves, instead of m_rotation
    rage::cmVec4 m_position = {};                // +0x40
    /** x and y are also the range of the random speed that comes with a random pause. */
    rage::cmVec4 m_end = {};                     // +0x50
    float        m_moveTime = 0.0f;              // +0x60
    int32_t      m_levelPiece = 0;               // +0x64  0 = none; it is hidden if this piece of the level is not visible
};

/** An animation of a set. The name of the class is not known. 0x90 bytes. */
struct fxAmbAnim {
    explicit fxAmbAnim(AnimClip* pClip);                         // @ 0x8237F5D8
    /** For an object in a resource file. @ 0x8237F6E8 */
    explicit fxAmbAnim(const rage::ResourceMap& map);
    fxAmbAnim(const fxAmbAnim&) = delete;
    fxAmbAnim& operator=(const fxAmbAnim&) = delete;
    /** Also deletes the rest of the list. @ 0x8237F7F8 (with the release of the memory) */
    ~fxAmbAnim();

    AnimClip*     m_pClip;               // +0x00  belongs to the map of the bystander
    AnimFrame*    m_pFrame = nullptr;    // +0x04  the pose
    fxAmbAnimData m_data;                // +0x10
    fxAmbAnim*    m_pNext = nullptr;     // +0x80
};

/** fxAmbAnimSet — 0x44 bytes */
struct fxAmbAnimSet {
    /** By file name. Insert is 0x82380610, AllocateBuckets 0x82380710, Rehash 0x8241D940. */
    typedef rage::atMap<const char*, AnimClip*> ClipMap;

    enum State : uint32_t {
        kPausing = 0,
        kPlaying = 1,
        kStopped = 2,
    };

    /** For an object in a resource file. @ 0x8237F878 */
    explicit fxAmbAnimSet(const rage::ResourceMap& map);
    fxAmbAnimSet(const fxAmbAnimSet&) = delete;
    fxAmbAnimSet& operator=(const fxAmbAnimSet&) = delete;
    ~fxAmbAnimSet() { delete m_pFirst; }

    /** Reads "NumLoops:" and all "Animation<n>:", from 1 on. @ 0x8237F938 */
    void Load(rage::fiAsciiTokenizer& tokenizer, ClipMap* const& pClips);
    /** Clips are loaded only once. @ 0x8237FF90 */
    void AddAnimation(const char* pName, rage::fiAsciiTokenizer& tokenizer, ClipMap* const& pClips);

    /** Puts an animation in the queue. False if the queue is full or there is no such animation. @ 0x8237FAB0 */
    bool Play(const char* pName, rage::cmMatrix34& matrix, bool isImmediate);
    /** Also poses the skeleton. The matrix is where the bystander stands. @ 0x8237FBF8 */
    void Update(AnimSkeleton* pSkeleton, rage::cmMatrix34& matrix, bool isTurnedAround);

    /** Starts again; with either flag only an animation of the queue. Expanded inline in the original. */
    void Reset(rage::cmMatrix34& matrix) {
        if (!m_playsLastRequest && !m_playsRequestsInTurn) {
            m_pCurrent = m_pFirst;
        } else {
            m_pCurrent = nullptr;
            m_state = kStopped;
        }
        m_queue.Clear();
        m_loopCount = 0;
        Start(matrix);
    }
    /** Starts the current animation, or the first one after the last. @ 0x82380268 */
    void Start(rage::cmMatrix34& matrix);
    /** Starts the next one of the queue, which must not be empty. @ 0x823804C0 */
    void StartQueued(rage::cmMatrix34& matrix);
    /** @ 0x82380540 */
    void ApplyToSkeleton(AnimSkeleton* pSkeleton) const;

    // With either flag set only the animations of the queue are played.
    bool                   m_playsLastRequest;       // +0x00  a new request removes the waiting ones; named by its use
    bool                   m_playsRequestsInTurn;    // +0x01  a stopped animation is followed by that of the queue; named by its use
    uint32_t               m_state;          // +0x04  State
    float                  m_time;           // +0x08  in the clip
    float                  m_timer;          // +0x0C  left to wait, or how long it has been moving
    float                  m_speed;          // +0x10
    int32_t                m_runCount;       // +0x14  of the current animation
    int32_t                m_loopCount;      // +0x18
    int32_t                m_maxLoopCount;   // +0x1C  0 = for ever
    fxAmbAnim*             m_pFirst;         // +0x20
    fxAmbAnim*             m_pCurrent;       // +0x24  null = none; the last one while the file is read
    atQueue<fxAmbAnim*, 4> m_queue;          // +0x28
};
static_assert(sizeof(void*) != 4 || sizeof(fxAmbAnimData) == 0x70, "fxAmbAnimData");
static_assert(sizeof(void*) != 4 || sizeof(fxAmbAnim) == 0x90, "fxAmbAnim");
static_assert(sizeof(void*) != 4 || sizeof(fxAmbAnimSet) == 0x44, "fxAmbAnimSet");
