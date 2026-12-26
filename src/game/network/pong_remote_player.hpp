/**
 * pong_remote_player.hpp — moves the player that the other machine controls
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_message.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/player/pong_player.hpp"
#include "rage/data/dat_base.hpp"

/** Average of the last values; how many is a value of the network tuning. */
struct netMoveAverage {
    static constexpr int kMaxValues = 20;

    /** Adds a value and returns the average. @ 0x8239C608 */
    float Add(float value);
    void Clear();

    /** Number of values in use, 0 to 20. The newest value is the last of them. */
    static int Count();

    float m_values[kMaxValues];   // +0x00
    float m_scale;                // +0x50  1 / number of values
};

/** The way to the position that the other machine reported last. */
struct netRemoteMove {
    /**
     * Computes the move for one frame. Returns true if the position is reached;
     * the move keeps its value then. @ 0x8239C828
     */
    bool Update(const vec3& position, bool average);
    /** Forgets the average along an axis whose direction has changed. @ 0x8239C720 */
    void SetDirection(const vec3& direction);
    void Reset();

    netMoveAverage   m_averageX;     // +0x00
    netMoveAverage   m_averageZ;     // +0x54
    alignas(16) vec3 m_target;       // +0xB0
    alignas(16) vec3 m_move;         // +0xC0  units per second
    alignas(16) vec3 m_direction;    // +0xD0
    bool             m_hasTarget;    // +0xE0
};

/** Position that is drawn for a remote player, element of the pool below. */
struct alignas(16) netMoveMarker {
    float    m_position[3];   // +0x00
    uint8_t  m_paddingAfterPosition[4];  // +0x0C
    uint16_t m_previousFree;  // +0x10
    uint16_t m_nextFree;      // +0x12
};

/** Two markers, linked into a list while they are free. */
struct netMoveMarkerPool {
    static constexpr int kSize = 2;
    static constexpr uint16_t kNone = 0xFFFF;

    netMoveMarkerPool();                // @ 0x8239D9E8
    netMoveMarker* Allocate();          // null when both are in use
    void Free(netMoveMarker* marker);

    netMoveMarker m_markers[kSize];     // +0x00
    uint16_t      m_freeCount;          // +0x40
    uint16_t      m_capacity;           // +0x42
    uint16_t      m_firstFree;          // +0x44
};

/** Serve of the other player that has started to be prepared. */
struct netRemoteServe {
    void Reset();

    bool            m_isPreparing = false;    // +0x00
    PongNetMessage* m_pMessage = nullptr;     // +0x04  used once the player is in play mode 3
};

/** Percentage of `part` in `part + rest`, rounded, 0 if the sum is not positive. @ 0x8239DA90 */
uint32_t ComputePercentage(float part, float rest);

/**
 * pongRemotePlayer — vtable @ 0x8206C528, 0x170 bytes
 *
 * Every pongPlayer has one at +0x1F4. It is active if the other machine of a
 * network game controls the player.
 */
class pongRemotePlayer : public rage::datBase {
public:
    pongRemotePlayer();                            // @ 0x8239D940
    ~pongRemotePlayer() override;                  // [0] @ 0x8239C9B0, deleting 0x8239C960
    virtual void SetPlayer(pongPlayer* player);    // [1] @ 0x8239CA28 (shared code)
    virtual void Update();                         // [2] @ 0x8239CA30
    virtual void Reset();                          // [3] @ 0x8239CBC8

    static void operator delete(void* block) { rage_free(block); }

    bool IsActive() const { return m_isActive == 1; }

    /**
     * Walks to a position that was reported with this velocity. In a network
     * game of two players the position is advanced by the ping. @ 0x8239CE68
     */
    void MoveTo(const vec3& position, const vec3& velocity);
    /** Walks to a position and stops there, or jumps to it if it is far away. @ 0x8239CFE8 */
    void StopAt(const vec3& position, bool jumpIfFar);
    /** @ 0x8239D258 */
    void PlaceMarker(float x, float z);
    /** @ 0x8239D3B8 */
    void RemoveMarker();

    /** @ 0x8239D468 */
    void PrepareServe(const vec3& position);
    /** @ 0x8239D588 */
    void AbortServe(const vec3& position);
    /** Forgets the target and ends the preparation of a serve. @ 0x8239D6C8 */
    void EndMove();

    /** @ 0x8239CCB0 */
    void StartSwing(const vec3& swingTarget, const vec3& moveTarget);

    /** Move for this frame, not faster than `maxSpeed`. @ 0x8239D7A8 */
    vec3 LimitMove(float maxSpeed);
    /** LimitMove for the physics bound of the player. @ 0x8239DA50 */
    static vec3* GetMoveCallback(vec3* move, pongRemotePlayer* remotePlayer,
                                 float maxSpeed);
    /** Ends the serve animation. @ 0x8239CCA8 */
    static void ServeCallback(pongRemotePlayer* remotePlayer);

    pongPlayer*                m_pPlayer;             // +0x04
    netMoveMarker*    m_pMarker;             // +0x08  not set by the constructor
    netMoveMarkerPool m_markers;             // +0x10
    int32_t                    m_isActive;            // +0x60  not set by the constructor
    netRemoteMove     m_move;                // +0x70
    netRemoteServe    m_serve;               // +0x160
    // Set by ServeStartedMessage if its sender was not in the inner idle; then no kServeStartedResponse is posted.
    bool                       m_isServeResponseSuppressed;  // +0x168
    bool                       m_waitsForEstimate;  // +0x169  cleared when the clock passes +0x1724 of the player; never set
    bool                       m_isSwingStarted;      // +0x16A  a serve or swing was started
    bool                       m_isMoveEnabled;       // +0x16B

    /** Takes over the controls of the player or gives them back. @ 0x8239CDB8 */
    void SetActive(bool active);

private:
    /** @ 0x8239D110 */
    void SetTarget(const vec3& position, const vec3& direction);
    /** Moves the player to the target at once if it is far away, else moves the racket. @ 0x8239D168 */
    void JumpToTarget();
    /** Player in play mode 2 whose bound has flag 0x20 set. */
    bool IsPreparingServe() const;
};

// ── pongPlayer functions of the network code (pong_player_remote.cpp) ───────

void pongRemotePlayer_StartJunkSwing(pongPlayer* player, float delay);    // @ 0x82195690
/** Whether the serve animation has to wait; the lock is released by the other machine. */
void pongPlayer_IsServeLocked(pongPlayer* player, uint32_t* result);      // @ 0x82198A48
void pongPlayer_StartRemoteServe(pongPlayer* player, float time, const vec3& position,
                                 const vec3& target);                     // @ 0x82195728
void pongPlayer_MoveRemotePlayer(pongPlayer* player, const vec3& position, const vec3& velocity,
                                 bool placeMarker);                       // @ 0x821954B0
void pongCreature_MoveTo(pongCreature* creature, const vec3* position);     // @ 0x820C7DB8
void pongPlayer_SetNetDirtyTracking(pongPlayer* player, bool isEnabled);  // @ 0x82192950
void pongPlayer_ReadSyncedValues(pongPlayer* player, netDataBlock& block);   // @ 0x821952C0
bool pongPlayer_GetSwingHitTime(pongPlayer* player, float* time);         // @ 0x82194CB0
bool pongPlayer_GetHitTime(pongPlayer* player, float* time);              // @ 0x82194D30
float pongPlayer_EstimateHitTime(pongHitTiming* timing, float hitTime, int32_t unused);   // @ 0x821A6E40
void pongPlayer_Serve(pongPlayer* player);                                // @ 0x82193298

namespace rage { struct phCollider; }
rage::phCollider* pongPlayer_GetBallCollider(pongPlayer* player);         // @ 0x821925C8
void pongPlayer_PlaceBallInHand(pongPlayer* player, rage::phCollider* collider);   // @ 0x8218EAA8
