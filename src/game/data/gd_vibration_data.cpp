/**
 * gd_vibration_data.cpp — vibration of the controllers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_vibration_data.hpp"

#include <cstdlib>
#include <cstring>

#include "gd_game_data.hpp"
#include "gd_options_data.hpp"
#include "game/pong_controls.hpp"
#include "rage/game_loop_types.h"

extern gameLoop* g_pShell;                      // @ 0x825EAB30
extern ControllerRecords* g_pInputDataMgr;      // @ 0x8271A31C

/** One controller of the console. */
struct ioPad {
    uint8_t m_unk00[0x1E];
    bool m_bMotorsChanged;                      // +0x1E  the speeds have not been sent yet
    uint8_t m_unk1F;                            // +0x1F
    uint16_t m_motorSpeeds[VIB_MOTOR_COUNT];    // +0x20
};
extern "C" ioPad lbl_82619AF0[4];               // @ 0x82619AF0

// Asset path stack: folder names of 0x80 bytes each, then the current depth.
struct fiAssetManager {
    char m_folders[12][0x80];
    int32_t m_folderDepth;                      // +0x600
};
extern fiAssetManager g_assetManager;           // @ 0x825D0080
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);     // @ 0x822E2E60

/** Makes room for one more pointer in an array and returns its address. `growBy` is not used. @ 0x822665C0 */
extern "C" void* atFreeList_Alloc(void* array, int growBy);
/** 0 for an unknown name. @ 0x8225EA68 */
extern uint16_t GetMessageIdFromName(const char* messageName);
/** Number of the player that a message is about, -1 for neither. @ 0x8225E408 */
extern "C" int SinglesNetworkClient_GetPlayerID_E408(void* message, uint32_t reportError);
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, empty in the shipped game

namespace {

enum : uint32_t {
    TYPE_VIB_SAMPLE = 0x825C5DE8,
    TYPE_VIB_ACTUATOR = 0x825C5DEC,
    TYPE_VIB_EFFECT = 0x825C5DF0,
    TYPE_VIB_EVENT = 0x825C5DF4,
    TYPE_MSG_EVENT = 0x825C5800,
    TYPE_MSG_EVENT_HANDLER = 0x825C495C,
};

const int kArrayGrowth = 16;
const float kFrameSeconds = 1.0f / 60.0f;       // @ 0x825CAF0C, a writable global in the original

float Clamp01(float value) {
    const float positive = value >= 0.0f ? value : 0.0f;
    return positive >= 1.0f ? 1.0f : positive;
}

/** qsort callback. @ 0x8220ECF0 | size: 0x34 */
int CompareSamples(const void* a, const void* b) {
    const float timeA = (*static_cast<const gdVibSample* const*>(a))->m_time;
    const float timeB = (*static_cast<const gdVibSample* const*>(b))->m_time;
    if (timeA < timeB) {
        return -1;
    }
    return timeA > timeB ? 1 : 0;
}

template <typename Node>
void AppendNode(xmlArray<Node*>& array, Node* node) {
    *static_cast<Node**>(atFreeList_Alloc(&array, kArrayGrowth)) = node;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdVibSample
// ─────────────────────────────────────────────────────────────────────────────

/** gdVibSample::PostLoadProperties @ 0x8220E8F8 | size: 0x48 */
void gdVibSample::PostLoadProperties() {
    m_magnitude = Clamp01(m_magnitude);
    if (m_time < 0.0f) {
        m_time = 0.0f;
    }
    xmlDataNode::PostLoadProperties();
}

/** gdVibSample::IsType @ 0x8220E840 | size: 0x48 */
bool gdVibSample::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_VIB_SAMPLE);
}

/** gdVibSample::RegisterFields @ 0x8220E888 | size: 0x70 */
void gdVibSample::RegisterFields() {
    RegisterSerializedField(this, "Time", &m_time, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Magnitude", &m_magnitude, &g_floatFieldType, 0);
}

/** gdVibSample::GetTypeName @ 0x8220E7A0 | size: 0xC */
const char* gdVibSample::GetTypeName() const {
    return "gdVibSample";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdVibActuator
// ─────────────────────────────────────────────────────────────────────────────

/** gdVibActuator::PostLoadChildren @ 0x8220EBD8 | size: 0x118 */
void gdVibActuator::PostLoadChildren() {
    for (xmlNode* node = m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_VIB_SAMPLE)) {
            AppendNode(m_samples, static_cast<gdVibSample*>(node));
        }
    }
    qsort(m_samples.m_pData, m_samples.m_count, sizeof(gdVibSample*), CompareSamples);

    if (m_motor == VIB_MOTOR_LEFT) {
        for (int i = 0; i < m_samples.m_count; ++i) {
            m_samples[i]->m_magnitude = m_samples[i]->m_magnitude < 0.5f ? 0.0f : 1.0f;
        }
    }
}

/** gdVibActuator::IsType @ 0x8220EB70 | size: 0x48 */
bool gdVibActuator::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_VIB_ACTUATOR);
}

/** gdVibActuator::RegisterFields @ 0x8220EBB8 | size: 0x20 */
void gdVibActuator::RegisterFields() {
    RegisterSerializedField(this, "Type", &m_motor, &g_xmlType_Int, 0);
}

/** gdVibActuator::GetTypeName @ 0x8220EAD0 | size: 0xC */
const char* gdVibActuator::GetTypeName() const {
    return "gdVibActuator";
}

/** gdVibActuator::GetMagnitude @ 0x8220E9A8 | size: 0x128 */
float gdVibActuator::GetMagnitude(float time) const {
    const int count = static_cast<int16_t>(m_samples.m_count);
    if (count <= 0 || !(time < m_samples[count - 1]->m_time)) {
        return 0.0f;
    }
    int next = -1;
    for (int i = 0; i < count; ++i) {
        if (m_samples[i]->m_time >= time) {
            next = i;
            break;
        }
    }

    const gdVibSample* const to = m_samples[next];
    if (next < 1) {
        // Before the first sample the strength grows from 0.
        return m_motor == VIB_MOTOR_LEFT ? 0.0f : time / to->m_time * to->m_magnitude;
    }
    const gdVibSample* const from = m_samples[next - 1];
    if (m_motor == VIB_MOTOR_LEFT) {
        return from->m_magnitude;
    }
    return (time - from->m_time) / (to->m_time - from->m_time) * (to->m_magnitude - from->m_magnitude) +
           from->m_magnitude;
}

// ─────────────────────────────────────────────────────────────────────────────
// gdVibEffect
// ─────────────────────────────────────────────────────────────────────────────

/** gdVibEffect::PostLoadChildren @ 0x8220EE28 | size: 0x80. The type of an actuator is not checked. */
void gdVibEffect::PostLoadChildren() {
    for (xmlNode* node = m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_VIB_ACTUATOR)) {
            gdVibActuator* const actuator = static_cast<gdVibActuator*>(node);
            m_pActuators[actuator->m_motor] = actuator;
        }
    }
    AppendNode(g_pVibMgr->m_effects, this);
}

/** gdVibEffect::IsType @ 0x8220EDC0 | size: 0x48 */
bool gdVibEffect::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_VIB_EFFECT);
}

/** gdVibEffect::RegisterFields @ 0x8220EE08 | size: 0x20 */
void gdVibEffect::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
}

/** gdVibEffect::GetTypeName @ 0x8220ED28 | size: 0xC */
const char* gdVibEffect::GetTypeName() const {
    return "gdVibEffect";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdVibEvent
// ─────────────────────────────────────────────────────────────────────────────

/** gdVibEvent::PostLoadProperties @ 0x8220FB18 | size: 0x108 */
void gdVibEvent::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    m_messageId = GetMessageIdFromName(m_pMessageName);
    if (m_messageId == 0) {
        rage_debugLog("Could not find message %s", m_pMessageName);
    }

    const xmlArray<gdVibEffect*>& effects = g_pVibMgr->m_effects;
    const int count = static_cast<int16_t>(effects.m_count);
    int index = 0;
    while (index < count && strcmp(m_pEffectName, effects[index]->m_pName) != 0) {
        ++index;
    }
    m_effectIndex = index;
    m_pEffect = index < count ? effects[index] : nullptr;
    if (m_pEffect == nullptr) {
        rage_debugLog("gdVibEvent::PostLoadProperties - Could not find effect '%s'", m_pEffectName);
    }
}

/** gdVibEvent::IsType @ 0x8220FA50 | size: 0x58 */
bool gdVibEvent::IsType(uint32_t typeId) const {
    return typeId == TYPE_VIB_EVENT || IsTypeOrBase(typeId, TYPE_MSG_EVENT);
}

/** gdVibEvent::RegisterFields @ 0x8220FAA8 | size: 0x70 */
void gdVibEvent::RegisterFields() {
    RegisterSerializedField(this, "MsgName", &m_pMessageName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "EffectName", &m_pEffectName, &g_stringFieldType, 0);
}

/** gdVibEvent::GetTypeName @ 0x8220F9B0 | size: 0xC */
const char* gdVibEvent::GetTypeName() const {
    return "gdVibEvent";
}

/** gdVibEvent::Fire @ 0x8220F918 | size: 0x98 */
void gdVibEvent::Fire(const pongMessage* message) {
    if (m_pEffect == nullptr) {
        return;
    }
    const int player = SinglesNetworkClient_GetPlayerID_E408(const_cast<pongMessage*>(message), 1);
    if (g_pGameData->m_controlModes[player] == gdGameData::CONTROL_HUMAN) {
        g_pVibMgr->Start(g_pInputDataMgr->m_playerControllers[player], m_pEffect);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// gdVibrator
// ─────────────────────────────────────────────────────────────────────────────

/** Off by the gamer's choice, or while the game says so. */
bool gdVibrator::IsEnabled() const {
    return g_pOptionsData->m_profiles[m_controller].m_bVibration && g_pShell->m_bSystemUIOpen == 0;
}

void gdVibrator::SetMotor(int motor, float magnitude) {
    if (magnitude < 0.0f) {
        magnitude = 0.0f;
    } else if (magnitude > 1.0f) {
        magnitude = 1.0f;
    }
    ioPad& pad = lbl_82619AF0[m_controller];
    pad.m_motorSpeeds[motor] = static_cast<uint16_t>(static_cast<int64_t>(magnitude * 65535.0f));
    pad.m_bMotorsChanged = true;
}

void gdVibrator::Stop() {
    m_time = 0.0f;
    m_pEffect = nullptr;
    m_bPulse = false;
    m_pulse[VIB_MOTOR_LEFT] = 0.0f;
    m_pulse[VIB_MOTOR_RIGHT] = 0.0f;
    SetMotor(VIB_MOTOR_LEFT, 0.0f);
    SetMotor(VIB_MOTOR_RIGHT, 0.0f);
}

/** gdVibrator::Update @ 0x8220F5C8 | size: 0x258 */
void gdVibrator::Update() {
    if (!IsEnabled() || (!m_bPulse && m_pEffect == nullptr)) {
        return;
    }
    if (lbl_82619AF0[m_controller].m_bMotorsChanged) {
        rage_debugLog("Could not set pad actuator this frame -- another vibration is pending!");
        return;
    }

    if (m_bPulse) {
        SetMotor(VIB_MOTOR_LEFT, m_pulse[VIB_MOTOR_LEFT]);
        SetMotor(VIB_MOTOR_RIGHT, m_pulse[VIB_MOTOR_RIGHT]);
        m_bPulse = false;
    } else if (m_pEffect != nullptr) {
        m_time += kFrameSeconds;
        for (int i = 0; i < VIB_MOTOR_COUNT; ++i) {
            if (const gdVibActuator* const actuator = m_pEffect->m_pActuators[i]) {
                SetMotor(i, actuator->GetMagnitude(m_time));
            }
        }
        if (IsFinished()) {
            m_pEffect = nullptr;
        }
    }
}

/** gdVibrator::IsFinished @ 0x8220F820 | size: 0x90 */
bool gdVibrator::IsFinished() const {
    if (m_pEffect == nullptr) {
        return true;
    }
    float duration = 0.0f;
    for (const gdVibActuator* actuator : m_pEffect->m_pActuators) {
        if (actuator != nullptr) {
            const float actuatorDuration = actuator->GetDuration();
            duration = duration >= actuatorDuration ? duration : actuatorDuration;
        }
    }
    return duration <= m_time;
}

// ─────────────────────────────────────────────────────────────────────────────
// gdVibMgr
// ─────────────────────────────────────────────────────────────────────────────

/** gdVibMgr::gdVibMgr @ 0x8220EEA8 | size: 0xF0 */
gdVibMgr::gdVibMgr() {
    for (int i = 0; i < kControllerCount; ++i) {
        m_pVibrators[i] = new gdVibrator(i);
    }
}

/** gdVibMgr::~gdVibMgr @ 0x8220EFE8 | size: 0xC0 (scalar deleting wrapper at 0x8220EF98) */
gdVibMgr::~gdVibMgr() {
    for (gdVibrator* vibrator : m_pVibrators) {
        delete vibrator;
    }
    delete[] m_effects.m_pData;
    m_effects.m_pData = nullptr;
}

/** gdVibMgr::AddNodeTypes @ 0x8220F0A8 | size: 0x160 */
void gdVibMgr::AddNodeTypes() {
    m_tree.AddNodeType<gdVibSample>("gdVibSample");             // creator @ 0x8220E7B0
    m_tree.AddNodeType<gdVibActuator>("gdVibActuator");         // creator @ 0x8220EAE0
    m_tree.AddNodeType<gdVibEffect>("gdVibEffect");             // creator @ 0x8220ED38
    m_tree.AddNodeType<msgEventHandler>("msgEventHandler");     // creator @ 0x8225EC68
    m_tree.AddNodeType<gdVibEvent>("gdVibEvent");               // creator @ 0x8220F9C0
}

void gdVibMgr::Load() {
    Clear();
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/input");
    m_tree.Load("vibration.xml", 0, 1);
    --g_assetManager.m_folderDepth;
    m_pEventHandler = nullptr;
    for (xmlNode* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_MSG_EVENT_HANDLER)) {
            m_pEventHandler = static_cast<msgEventHandler*>(node);
            break;
        }
    }
}

/** gdVibMgr::StopAll @ 0x8220F208 | size: 0x88 */
void gdVibMgr::StopAll() {
    for (gdVibrator* vibrator : m_pVibrators) {
        vibrator->Stop();
    }
}

/** gdVibMgr::Clear @ 0x8220F290 | size: 0x110 */
void gdVibMgr::Clear() {
    for (int i = 0; i < m_effects.m_count; ++i) {
        for (gdVibActuator*& actuator : m_effects[i]->m_pActuators) {
            if (actuator != nullptr) {
                actuator->m_samples.Clear();
            }
            actuator = nullptr;
        }
    }
    m_effects.Clear();
}

/** gdVibMgr::Start @ 0x8220F480 | size: 0xD0 */
bool gdVibMgr::Start(int controller, const gdVibEffect* effect) {
    gdVibrator* const vibrator = m_pVibrators[controller];
    if (!vibrator->IsEnabled() || vibrator->m_bPulse || !vibrator->IsFinished()) {
        return false;
    }
    vibrator->m_pEffect = effect;
    vibrator->m_time = 0.0f;
    return true;
}

/** gdVibMgr::FindEffect @ 0x8220F550 | size: 0x78 */
const gdVibEffect* gdVibMgr::FindEffect(const char* name) const {
    for (int i = 0; i < m_effects.m_count; ++i) {
        if (strcmp(name, m_effects[i]->m_pName) == 0) {
            return m_effects[i];
        }
    }
    return nullptr;
}
