/**
 * rage_dat.cpp — text parser records, bit-buffer allocators, debug text and
 * the buttons of the polar camera
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_dat.hpp"

#include "game/camera/dcam_polar_cam.hpp"

#include <math.h>
#include <cstddef>
#include <cstdint>

extern "C" void sysMemAllocator_InitMainThread(void);
extern "C" void rage_free(void* ptr);
extern "C" std::uint32_t* g_sda_base;

// The descriptor of the debug font: line height in pixels at +0x08, scale at +0x24
extern "C" void* g_pGrcRenderer2;  // @ 0x825EBC3C

// Draws a string glyph by glyph
void util_84E8(void* font, float x, float y, float z, std::uint32_t color,
               float scaleX, float scaleY, const char* text);  // @ 0x821584E8

// Reads the pads into the input state of the camera
void SinglesNetworkClient_F090(void* inputState);  // @ 0x8221F090

namespace {

class MainThreadHeapAllocator {
public:
    virtual ~MainThreadHeapAllocator() = default;
    virtual void* Allocate(std::uint32_t sizeBytes, std::uint32_t alignment) = 0;
};

MainThreadHeapAllocator* GetMainThreadHeapAllocator() {
    if (g_sda_base == nullptr || g_sda_base[0] == 0u) {
        return nullptr;
    }

    auto* allocatorState = reinterpret_cast<std::uint32_t*>(
        static_cast<std::uintptr_t>(g_sda_base[0])
    );
    if (allocatorState[1] == 0u) {
        return nullptr;
    }

    return reinterpret_cast<MainThreadHeapAllocator*>(
        static_cast<std::uintptr_t>(allocatorState[1])
    );
}

constexpr std::uint32_t kBitBufferAlignment = 16u;

} // namespace

namespace rage {

bool datBitBufferDefaultAllocator::CanAllocate(std::uint32_t sizeBytes) const {
    return sizeBytes > 0u;
}

void* datBitBufferDefaultAllocator::Allocate(std::uint32_t sizeBytes) {
    sysMemAllocator_InitMainThread();

    MainThreadHeapAllocator* allocator = GetMainThreadHeapAllocator();
    if (allocator == nullptr) {
        return nullptr;
    }

    return allocator->Allocate(sizeBytes, kBitBufferAlignment);
}

void datBitBufferDefaultAllocator::Free(void* memory) {
    if (memory != nullptr) {
        rage_free(memory);
    }
}

datParser::~datParser() {
    datParserRecord* record = m_pFirstRecord;
    while (record != nullptr) {
        datParserRecord* next = record->m_pNext;
        if (record < m_records || record >= m_records + kNumPooledRecords) {
            delete record;
        }
        record = next;
    }
    // The pooled records are destroyed after this, last one first.
}

datParserRecord::~datParserRecord() {
    Cleanup();
}

datSerialize::~datSerialize() = default;

class netBBAllocator::Backend {
public:
    virtual ~Backend() = default;

    virtual void* Allocate(std::uint32_t sizeBytes, std::uint32_t allocationFlags) = 0;
    virtual void* GetBufferBase() = 0;
    virtual std::uint32_t GetAvailableBytes() const = 0;
};

netBBAllocator::~netBBAllocator() {
    delete m_pBackend;
    m_pBackend = nullptr;
}

bool netBBAllocator::CanAllocate(std::uint32_t sizeBytes) const {
    if (m_pBackend == nullptr) {
        return false;
    }

    return m_pBackend->GetAvailableBytes() >= sizeBytes;
}

void* netBBAllocator::Allocate(std::uint32_t sizeBytes) {
    if (m_pBackend == nullptr) {
        return nullptr;
    }

    return m_pBackend->Allocate(sizeBytes, 0u);
}

void* netBBAllocator::GetBufferBase() const {
    if (m_pBackend == nullptr) {
        return nullptr;
    }

    return const_cast<Backend*>(m_pBackend)->GetBufferBase();
}

/**
 * datParserRecord::Cleanup @ 0x82177A68 | size: 0x68
 */
void datParserRecord::Cleanup() {
    if (m_type == 10) {
        if (m_pOwnedObject != nullptr) {
            // Call scalar deleting destructor through vtable slot 0
            auto vtable = reinterpret_cast<void**>(m_pOwnedObject->m_pVtable);
            auto scalarDtor = reinterpret_cast<void(*)(datBase*, int)>(vtable[0]);
            scalarDtor(m_pOwnedObject, 1);  // 1 = delete self
        }
        m_pOwnedObject = nullptr;
    }
}

} // namespace rage

/**
 * DrawDebugText @ 0x8227DEC0 | size: 0x118
 *
 * Draws text at a screen position with a black shadow of the same opacity,
 * unless it is fully transparent. Returns the y position of the next line.
 */
int DrawDebugText(int x, int y, const char* text, std::uint32_t color) {
    auto* font = static_cast<std::uint8_t*>(g_pGrcRenderer2);

    const std::uint32_t alpha = color >> 24;
    if (alpha != 0) {
        const float screenX = static_cast<float>(x);
        const float screenY = static_cast<float>(y);
        util_84E8(font, screenX + 1.0f, screenY + 2.0f, 0.0f, alpha << 24, 1.0f, 1.0f, text);
        util_84E8(font, screenX, screenY, 0.0f, color, 1.0f, 1.0f, text);
    }

    const auto lineHeight = static_cast<float>(*reinterpret_cast<std::int32_t*>(font + 0x08));
    const float scale = *reinterpret_cast<float*>(font + 0x24);
    return y + static_cast<int>(lineHeight * scale) + 2;
}

namespace rage {

namespace {

// Buttons of the polar camera, four bytes each from +0x418
enum PolarCamButton {
    kMoveAway = 0,
    kMoveCloser = 1,
    kTurnLeft = 2,
    kTurnRight = 3,
    kTiltUp = 4,
    kTiltDown = 5,
    kPanMode = 6,
    kFast = 7,
    kFaster = 8,
    kRaiseTarget = 9,
    kLowerTarget = 10,
};

// The input state follows the members that dcamPolarCam declares.
constexpr std::size_t kInputStateOffset = 0x110;
constexpr std::size_t kButtonsOffset = 0x418;

bool IsActive(::dcamPolarCam* camera, PolarCamButton button) {
    const std::uint8_t* state = reinterpret_cast<std::uint8_t*>(camera) + kButtonsOffset + button * 4;
    return ((state[3] ^ state[0]) & 0xFF) > 0x7F;
}

/** vector += direction * amount, all four components */
void AddScaled(cmVec4& vector, const cmVec4& direction, float amount) {
    vector.x += direction.x * amount;
    vector.y += direction.y * amount;
    vector.z += direction.z * amount;
    vector.w += direction.w * amount;
}

}  // namespace

/**
 * dcamPolarCam_ProcessInput @ 0x823F7128 | size: 0x5D8
 *
 * Normally the buttons turn, tilt and zoom the camera and raise its target.
 * In pan mode they move the target instead: sideways along the x axis of the
 * camera, up and down, and forwards along its z axis made horizontal.
 */
bool dcamPolarCam_ProcessInput(::dcamPolarCam* camera, float deltaTime) {
    float turn = camera->m_turnSpeed * deltaTime;
    float move = camera->m_moveSpeed * deltaTime;

    SinglesNetworkClient_F090(reinterpret_cast<std::uint8_t*>(camera) + kInputStateOffset);

    if (IsActive(camera, kFast)) {
        turn *= 2.0f;
        move *= 10.0f;
    } else if (IsActive(camera, kFaster)) {
        turn *= 4.0f;
        move *= 100.0f;
    }

    bool changed = false;
    float& targetHeight = camera->m_zUp ? camera->m_target.z : camera->m_target.y;

    if (IsActive(camera, kPanMode)) {
        if (IsActive(camera, kTurnLeft)) {
            AddScaled(camera->m_target, camera->m_matrix.m_aRows[0], -move);
            changed = true;
        }
        if (IsActive(camera, kTurnRight)) {
            AddScaled(camera->m_target, camera->m_matrix.m_aRows[0], move);
            changed = true;
        }
        if (IsActive(camera, kTiltUp)) {
            targetHeight += move;
            changed = true;
        }
        if (IsActive(camera, kTiltDown)) {
            targetHeight -= move;
            changed = true;
        }
        if (!IsActive(camera, kMoveCloser) && !IsActive(camera, kMoveAway)) {
            return changed;
        }

        // y is cleared even when z is up. The original guards the reciprocal
        // square root of a zero length with constants set at run time
        // (0x82606750, 0x82619BF0), taken here to leave the direction zero.
        cmVec4 direction = camera->m_matrix.m_aRows[2];
        direction.y = 0.0f;
        const float lengthSquared = direction.x * direction.x + direction.z * direction.z;
        const float scale = lengthSquared != 0.0f ? 1.0f / sqrtf(lengthSquared) : 0.0f;
        const float amount = IsActive(camera, kMoveCloser) ? -move : move;
        direction.x *= scale;
        direction.y *= scale;
        direction.z *= scale;
        direction.w *= scale;
        AddScaled(camera->m_target, direction, amount);
        return true;
    }

    if (IsActive(camera, kRaiseTarget)) {
        targetHeight += move;
        changed = true;
    }
    if (IsActive(camera, kLowerTarget)) {
        targetHeight -= move;
        changed = true;
    }
    if (IsActive(camera, kMoveAway)) {
        camera->m_distance += move;
        changed = true;
    }
    if (IsActive(camera, kMoveCloser)) {
        camera->m_distance -= move;
        changed = true;
    }
    if (IsActive(camera, kTurnLeft)) {
        camera->m_azimuth -= turn;
        changed = true;
    }
    if (IsActive(camera, kTurnRight)) {
        camera->m_azimuth += turn;
        changed = true;
    }
    if (IsActive(camera, kTiltUp)) {
        camera->m_incline += turn;
        changed = true;
    }
    if (IsActive(camera, kTiltDown)) {
        camera->m_incline -= turn;
        changed = true;
    }
    return changed;
}

}  // namespace rage
