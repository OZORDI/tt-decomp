/**
 * fx_cloth.cpp - a part of a drawable that moves as cloth
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_cloth.hpp"

#include "creature_internal.hpp"
#include "game/data/player_slots.hpp"
#include "game/pong_drawable.hpp"
#include "graphics/grc_vertex_buffer.hpp"
#include "physics/ph_cloth_topology.hpp"
#include "pong_creature.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/net_callback.hpp"
#include "rage/sys_param.hpp"
#include "rage/sys_thread.h"
#include "xam/xapi.h"

#include <cmath>

using rage::Relocate;

extern void*    g_pShell;         // @ 0x825EAB30
extern void*    g_pPlayerMgr;     // @ 0x82606430
extern uint32_t g_grmWriteFrame;  // @ 0x82606348

/** Destroys a rage::phVerletCloth. @ 0x8233F1D0 */
extern void phCloth_Destructor(void* simulation);
extern void grmGeometry_ComputeNormals(grmGeometry* geometry);  // @ 0x820EC9F0

sysParam PARAM_nocloth("nocloth");      // @ 0x825C9F50  cloth only follows the skeleton
sysParam PARAM_fastcloth("fastcloth");  // @ 0x825CA09C

/** The processor for the thread, by cloth of a player and by player. @ 0x825D36E0 */
uint32_t g_clothProcessors[2][2] = {{1, 2}, {4, 4}};

namespace {

constexpr uint32_t kWaitForever = 0xFFFFFFFF;

/** The part of the game loop object that is read here. */
struct ShellView {
    struct StateMachine {
        uint8_t m_pad00[0x18];  // +0x00
        int32_t m_state;        // +0x18
    };
    struct Owner {
        uint32_t      m_unk00[2];      // +0x00
        StateMachine* m_stateMachine;  // +0x08
    };
    struct Game {
        uint8_t m_pad00[0x1C];  // +0x00
        Owner*  m_owner;        // +0x1C
    };
    uint8_t m_pad000[8];      // +0x000
    Game*   m_game;           // +0x008
    uint8_t m_pad00C[0x235];  // +0x00C
    uint8_t m_unk241;         // +0x241
};

/** The character of the first player, or 0 if there are no players yet. */
int GetFirstCharacter() {
    if (g_pPlayerMgr == nullptr) {
        nop_8240E6D0("PLAYERMANAGER does not exist yet, there is no loaded character!");
        return 0;
    }
    return GetSlotCharacter(0);
}

/** The position of a vertex; it is always the first channel. */
phVec4 ReadPosition(grcVertexBuffer& vertices, int index) {
    phVec4 position = {};
    if (vertices.m_bHas[grcFvf::kPosition]) {
        if (!vertices.m_bLocked) {
            vertices.Lock();
        }
        std::memcpy(&position, vertices.m_pLocked + vertices.m_stride * index, sizeof(position));
    }
    return position;
}

phVec4& AsVector(float (&values)[4]) {
    return reinterpret_cast<phVec4&>(values);
}

float LengthSquared(const phVec4& v) {
    return phDot3(v, v);
}

}  // namespace

void ClothSimulation::SetMatrix(const float* matrix) {
    std::memcpy(m_lastMatrix, matrix, sizeof(m_lastMatrix));
    std::memcpy(m_lastPosition, m_lastMatrix + 12, sizeof(m_lastPosition));
}

// ---------------------------------------------------------------------------
// Life
// ---------------------------------------------------------------------------

/** fxCloth::fxCloth(map) @ 0x820F9DC0 | size: 0x5C8 (was fxCloth_CreateClothSim) */
fxCloth::fxCloth(const rage::ResourceMap& map)
    : m_unk04(map), m_unk0C(map), m_outwardPoints{atArray<int32_t>(map), atArray<int32_t>(map)}, m_unkA8(map),
      m_unkB0(map),
      m_unk128{atArray<uint32_t>(map), atArray<uint32_t>(map), atArray<uint32_t>(map), atArray<uint32_t>(map),
               atArray<uint32_t>(map), atArray<uint32_t>(map), atArray<uint32_t>(map), atArray<uint32_t>(map),
               atArray<uint32_t>(map)} {
    Relocate(m_simulation, map);
    if (m_simulation != nullptr) {
        rage::phVerletCloth_Place(m_simulation->AsVerletCloth(), &map);
    }
    Relocate(m_pointOfVertex, map);
    Relocate(m_vertexOfPoint, map);
    Relocate(m_pullOffsets, map);
    Relocate(m_maxDistances, map);
    Relocate(m_pullFactors, map);
    Relocate(m_drawable, map);
    rage::RelocateObject(m_restVertices, map);
    Relocate(m_unkC0, map);

    m_simulation->m_instance = nullptr;
    if (PARAM_fastcloth.IsSet()) {
        nop_8240E6D0("fxCloth::CreateClothSim() originally:  m_nIterations = %d, m_nIterationsPerCollision = %d",
                     m_simulation->m_iterations, m_simulation->m_iterationsPerCollision);
        m_simulation->m_iterations = 12;
        m_simulation->m_iterationsPerCollision = 3;
        nop_8240E6D0("fxCloth::CreateClothSim() changed to: m_nIterations = %d, m_nIterationsPerCollision = %d",
                     m_simulation->m_iterations, m_simulation->m_iterationsPerCollision);
    }
}

/** fxCloth::~fxCloth @ 0x820FA388 | size: 0x1D8 */
fxCloth::~fxCloth() {
    if (m_thread != -1) {
        StopThread();
    }
    if (m_simulation != nullptr) {
        phCloth_Destructor(m_simulation);
        rage_free(m_simulation);
    }
    m_simulation = nullptr;
    rage_free(m_pointOfVertex);
    rage_free(m_vertexOfPoint);
    delete m_restVertices;
    m_restVertices = nullptr;
    rage_free(m_unkC0);
}

/** fxCloth::Start @ 0x820FA560 | size: 0xC8 */
void fxCloth::Start(ClothInstance* instance, const AnimSkeleton* skeleton, int player, bool isSecond) {
    m_simulation->m_instance = instance;
    if (instance != nullptr) {
        m_simulation->SetMatrix(instance->m_matrix);
    }
    Reset(skeleton);
    if (!PARAM_nocloth.IsSet()) {
        StartThread(player, isSecond);
    }
}

// ---------------------------------------------------------------------------
// Thread
// ---------------------------------------------------------------------------

/** fxCloth::StartThread @ 0x820FAF28 | size: 0x100 */
void fxCloth::StartThread(int player, bool isSecond) {
    const uint32_t processor = g_clothProcessors[isSecond][player];
    m_isRunning = 0;
    nop_8240E6D0("Cloth Simulation thread for player %d starting on CPU %d", player, processor);
    m_stopEvent = xam_CreateEvent(nullptr, 0, 0, nullptr);
    m_stoppedEvent = xam_CreateEvent(nullptr, 0, 0, nullptr);
    m_startEvent = xam_CreateEvent(nullptr, 0, 0, nullptr);
    m_doneEvent = xam_CreateEvent(nullptr, 0, 0, nullptr);
    m_thread = static_cast<int32_t>(
        rage_RegisterThread(&fxCloth::RunThread, this, 0x50000, 9, "ClothThreadFunc", 1, processor));
}

/** fxCloth::StopThread @ 0x820FB320 | size: 0xA8. Waits until the thread has ended. */
void fxCloth::StopThread() {
    if (m_isRunning && m_thread != -1) {
        sysThread_WaitTimeout(m_doneEvent, kWaitForever);
    }
    m_isRunning = 0;
    m_thread = -1;
    sysIpcSetEvent(m_stopEvent);
    sysIpcSetEvent(m_startEvent);
    sysThread_WaitTimeout(m_stoppedEvent, kWaitForever);
    sysIpcHandle_Close(m_stopEvent);
    sysIpcHandle_Close(m_stoppedEvent);
    sysIpcHandle_Close(m_startEvent);
    sysIpcHandle_Close(m_doneEvent);
}

/**
 * fxCloth::RunThread @ 0x820FAE38 | size: 0xF0
 *
 * One step each time m_startEvent is set, until m_stopEvent is set as well.
 */
void fxCloth::RunThread(void* parameter) {
    fxCloth* const cloth = static_cast<fxCloth*>(parameter);
    for (;;) {
        while (sysThread_WaitTimeout(cloth->m_startEvent, kWaitForever) != 0) {
        }
        if (sysThread_WaitTimeout(cloth->m_stopEvent, 0) == 0) {
            break;
        }
        cloth->PushOutward(cloth->m_outwardPoints[0]);
        cloth->PushOutward(cloth->m_outwardPoints[1]);

        const bool movesFixedPointsInStep = cloth->m_unk64 == 0;
        if (!movesFixedPointsInStep) {
            MoveFixedPoints(cloth);
        }
        cloth->m_simulation->m_lastTimeStep = cloth->m_timeStep;
        if (movesFixedPointsInStep) {
            netCallback callback;
            callback.m_object = cloth;
            callback.m_function = reinterpret_cast<void*>(&fxCloth::MoveFixedPoints);
            callback.m_kind = netCallback::kPlain;
            cloth->m_simulation->AsVerletCloth()->UpdateAttached(cloth->m_timeStep, &callback);
        } else {
            cloth->m_simulation->AsVerletCloth()->UpdateAttached(cloth->m_timeStep, nullptr);
        }
        cloth->UpdateVertices();
        sysIpcSetEvent(cloth->m_doneEvent);
    }
    sysIpcSetEvent(cloth->m_stoppedEvent);
}

// ---------------------------------------------------------------------------
// Points
// ---------------------------------------------------------------------------

grmModel& fxCloth::GetModel() const {
    return *(*m_drawable->m_lodGroup.m_pLods[m_lod])[m_model];
}

grmGeometry& fxCloth::GetGeometry() const {
    return GetModel().m_pGeometries[m_geometry];
}

grcVertexBuffer& fxCloth::GetVertices() const {
    const grmGeometry& geometry = GetGeometry();
    return *geometry.m_pBuffers->m_pVertices[geometry.m_bUsesFrames ? g_grmWriteFrame : 0];
}

/** Writes the vertices as the skeleton alone would move them, for the current frame. Leaves the buffers locked. */
grcVertexBuffer& fxCloth::SkinVertices(const float (*matrices)[16]) const {
    grcVertexBuffer& vertices = GetVertices();
    m_restVertices->Skin(matrices, m_drawable->m_pSkeleton->m_boneCount, GetGeometry().m_pBuffers->m_pBones, 0,
                         vertices.m_count, &vertices);
    return vertices;
}

grcVertexBuffer& fxCloth::SkinVertices(const AnimSkeleton* skeleton) const {
    float (*const matrices)[16] =
        static_cast<float (*)[16]>(__builtin_alloca(m_drawable->m_pSkeleton->m_boneCount * sizeof(float[16])));
    AnimSkeleton_GetSkinMatrices(skeleton, matrices);
    return SkinVertices(matrices);
}

/**
 * fxCloth::Reset @ 0x820FAB78 | size: 0x2C0 (was pg_AB78_g)
 *
 * Without simulation the drawable is drawn relative to the bone of the model,
 * so the vertices are made relative to it too.
 */
void fxCloth::Reset(const AnimSkeleton* skeleton) {
    const int boneCount = m_drawable->m_pSkeleton->m_boneCount;
    float (*const matrices)[16] = static_cast<float (*)[16]>(__builtin_alloca(boneCount * sizeof(float[16])));
    AnimSkeleton_GetSkinMatrices(skeleton, matrices);
    if (PARAM_nocloth.IsSet()) {
        alignas(16) float inverse[16];
        std::memcpy(inverse, matrices[GetModel().m_bone], sizeof(inverse));
        Matrix_InvertOrthonormalInPlace(inverse);
        for (int i = 0; i < boneCount; ++i) {
            Matrix_PostMultiply(matrices[i], inverse);
        }
    }

    grcVertexBuffer& vertices = SkinVertices(matrices);
    for (int i = 0; i < vertices.m_count; ++i) {
        const phVec4 position = ReadPosition(vertices, i);
        const int point = m_pointOfVertex[i];
        AsVector(m_simulation->m_points.m_previousPositions[point]) = position;
        AsVector(m_simulation->m_points.m_positions[point]) = position;
    }
    m_restVertices->Unlock();
    vertices.Unlock();

    // Tell the bound of the instance and its parts that they have moved.
    const ClothInstance* const instance = m_simulation->m_instance;
    if (instance == nullptr || instance->m_archetype == nullptr || instance->m_archetype->m_bound == nullptr) {
        return;
    }
    phBoundCompositeLayout* const bound =
        static_cast<phBoundCompositeLayout*>(instance->m_archetype->m_bound);
    if (bound->m_type == PH_BOUND_COMPOSITE) {
        phGuestVCall<1>(bound, 1);
        for (int i = 0; i < m_simulation->m_collisionPartCount; ++i) {
            const uint32_t* const parts = phGuestPtr<const uint32_t>(bound->m_pChildren);
            phGuestVCall<1>(phGuestPtr<void>(parts[m_simulation->m_collisionParts[i]]), 1);
        }
    }
}

/**
 * fxCloth::PushOutward @ 0x820FA628 | size: 0x550 (was pg_A628_g)
 *
 * For some characters only, and only in one state of the game. Points whose
 * surface faces a vertical axis near the centre of the instance are pushed
 * away from that axis, the more directly it faces it the further.
 */
void fxCloth::PushOutward(const atArray<int32_t>& points) {
    const ShellView* const shell = static_cast<const ShellView*>(g_pShell);
    if (!shell->m_unk241 || shell->m_game->m_owner->m_stateMachine->m_state != 1) {
        return;
    }
    if (GetFirstCharacter() == 7) {
        AsVector(m_simulation->m_slowFriction) = phSplat(0.0f);
    }
    if (m_unk64 != 0) {
        Reset(m_skeleton);
    }

    static const int kCharacters[] = {1, 4, 5, 6, 8, 9};
    const int character = GetFirstCharacter();
    bool isPushed = false;
    for (const int candidate : kCharacters) {
        isPushed |= candidate == character;
    }
    if (!isPushed) {
        return;
    }

    grcVertexBuffer& vertices = SkinVertices(m_skeleton);
    const phMat44& instanceMatrix = *reinterpret_cast<const phMat44*>(m_simulation->m_instance->m_matrix);
    const float distance = character == 5 ? 0.06f : character == 4 ? 0.45f : 0.5f;  // @ 0x8202D194, 82079CD8, 8202D10C
    const float axisOffset = character == 4 ? 0.1f : 0.015f;                        // @ 0x8202CFE8, 825C807C
    const phVec4& forward = instanceMatrix.row[2];
    const phVec4 axis = instanceMatrix.row[3] + phVec4{forward.x * axisOffset, 0.0f, forward.z * axisOffset, 0.0f};

    for (int i = 0; i < points.GetCount(); ++i) {
        const int point = points[i];
        const int vertex = m_vertexOfPoint[point];
        const grcVector4 localNormal = m_restVertices->GetNormal(vertex);
        const phVec4 normal = phRotate(instanceMatrix, {localNormal.x, localNormal.y, localNormal.z, 0.0f});
        // The original leaves out the translation of the instance here, although the axis has it.
        const phVec4 position = phRotate(instanceMatrix, ReadPosition(*m_restVertices, vertex));
        const phVec4 direction = phNormalize3(position - axis);
        const phVec4 outward = phNormalize3({direction.x, 0.0f, direction.z, 0.0f});
        const float cosine = phDot3(normal, direction);
        const float facing = cosine < 0.0f ? cosine : 0.0f;
        phVec4& result = AsVector(m_simulation->m_points.m_positions[point]);
        const float shift = facing * distance * facing;
        result.x = outward.x * shift + result.x;
        result.z = outward.z * shift + result.z;
    }
    vertices.Unlock();
    m_restVertices->Unlock();
}

/**
 * fxCloth::MoveFixedPoints @ 0x820FB028 | size: 0x2F8 (was pg_B028_g)
 *
 * Also pulls back the other points that are too far from where the skeleton
 * alone would put them.
 */
void fxCloth::MoveFixedPoints(fxCloth* cloth) {
    grcVertexBuffer& vertices = cloth->SkinVertices(cloth->m_skeleton);
    ClothPoints& points = cloth->m_simulation->m_points;
    for (int i = 0; i < cloth->m_fixedVertexCount; ++i) {
        const phVec4 position = ReadPosition(vertices, i);
        const int point = cloth->m_pointOfVertex[i];
        AsVector(points.m_previousPositions[point]) = position;
        AsVector(points.m_positions[point]) = position;
    }

    if (cloth->m_limitsDistance) {
        for (int i = cloth->m_fixedVertexCount; i < vertices.m_count; ++i) {
            const phVec4 target = ReadPosition(vertices, i);
            phVec4& position = AsVector(points.m_positions[cloth->m_pointOfVertex[i]]);
            const float maxDistance = cloth->m_maxDistances[i][0];
            const phVec4 offset = position - target;
            if (!(LengthSquared(offset) - maxDistance * maxDistance > 0.0f)) {
                continue;
            }
            const phVec4 excess = position - (target + phNormalize3(offset) * maxDistance);
            const float pull = cloth->m_pullFactors[i][0] / sqrtf(LengthSquared(excess)) + cloth->m_pullOffsets[i][0];
            position = position - excess * (pull < 1.0f ? pull : 1.0f);
        }
    }
    cloth->m_restVertices->Unlock();
    vertices.Unlock();
}

/**
 * fxCloth::UpdateVertices @ 0x820FCD20 | size: 0x188 (was grc_CD20)
 *
 * Copies the points to the vertices that are drawn, relative to the first bone.
 */
void fxCloth::UpdateVertices() {
    float (*const matrices)[16] =
        static_cast<float (*)[16]>(__builtin_alloca(m_drawable->m_pSkeleton->m_boneCount * sizeof(float[16])));
    AnimSkeleton_GetSkinMatrices(m_skeleton, matrices);
    const phMat44& root = *reinterpret_cast<const phMat44*>(matrices[0]);

    grmGeometry& geometry = GetGeometry();
    grcVertexBuffer& vertices = GetVertices();
    for (int i = 0; i < vertices.m_count; ++i) {
        const int point = m_pointOfVertex[i];
        if (point != -1) {
            alignas(16) const phVec4 position =
                phUnrotate(root, AsVector(m_simulation->m_points.m_positions[point]) - root.row[3]);
            vertices.SetPosition(i, &position.x);
        }
    }
    grmGeometry_ComputeNormals(&geometry);
    vertices.Unlock();
    GetIndices().Unlock();
}
