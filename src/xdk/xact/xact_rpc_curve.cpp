/**
 * xact_rpc_curve.cpp — XACT: curves that set the volume, the pitch and the reverb of a sound from a variable
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from. XACT calls these curves runtime parameter
 * controls (RPC). How they are attached and when they are evaluated is in msg_xact_prepare.cpp.
 */

#include <cmath>

#include "game/network/msg_xact_bank.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode = 0x82003DC8;

constexpr uint32_t kMemTagRpcInstances = 0x20840053;  // an array
constexpr uint32_t kMemTagRpcInstance  = 0x20848028;

constexpr uint32_t kSlotSettingsGetHeader = 0x2C;

/**
 * The curve between two points, for `x` between them. The bent shapes are quarters of a circle. On a falling line they
 * run backwards, from the second value to the first; the original does this too.
 */
float Interpolate(const RpcPoint& from, const RpcPoint& to, float x) {
    float position = (x - from.m_x) / (to.m_x - from.m_x);
    const bool rises = to.m_y >= from.m_y;
    if (from.m_shape == RpcPoint::kEaseIn) {
        if (!rises) {
            position = 1.0f - position;
        }
        position = 1.0f - std::sqrt(1.0f - position * position);
    } else if (from.m_shape == RpcPoint::kEaseOut) {
        if (rises) {
            position = 1.0f - position;
        }
        position = std::sqrt(1.0f - position * position);
    }
    return (to.m_y - from.m_y) * position + from.m_y;
}

/** The value of the curve at `x`. `isAtEnd` is set when `x` has reached the last point. */
float EvaluateCurve(const RpcData& curve, float x, bool* isAtEnd) {
    const RpcPoint* const points = curve.Points();
    const int32_t last = curve.m_pointCount - 1;
    *isAtEnd = false;
    if (x <= points[0].m_x) {
        return points[0].m_y;
    }
    if (x >= points[last].m_x) {
        *isAtEnd = true;
        return points[last].m_y;
    }
    for (int32_t i = 0; i < last; ++i) {
        if (x >= points[i].m_x && x <= points[i + 1].m_x) {
            return Interpolate(points[i], points[i + 1], x);
        }
    }
    return 0.0f;
}

/** 1/100 dB to a factor. The most is 64 dB. */
float VolumeToFactor(float volume) {
    constexpr int32_t kMaxVolume = 6400;

    int32_t hundredths = static_cast<int32_t>(volume);
    if (hundredths > kMaxVolume) {
        hundredths = kMaxVolume;
    }
    return static_cast<float>(std::pow(10.0, hundredths * 0.0005));
}

/** 1/100 semitones to octaves, at most two up or down. */
float PitchToOctaves(float pitch) {
    constexpr int16_t kMaxPitch = 2400;

    const auto hundredths = static_cast<int16_t>(static_cast<int32_t>(pitch));
    if (hundredths >= kMaxPitch) {
        return 2.0f;
    }
    if (hundredths <= -kMaxPitch) {
        return -2.0f;
    }
    return static_cast<float>(hundredths) * (1.0f / 1200.0f);
}

}  // namespace

// ── RpcInstance ─────────────────────────────────────────────────────────────

/**
 * RpcInstance::Apply @ 0x82452A30 | size: 0x4B0
 * Several curves can set the same parameter. Each takes the part back that it gave the last time, and adds the new one.
 */
void RpcInstance::Apply(float variable) {
    bool isAtEnd;
    float value = EvaluateCurve(*m_pData, variable, &isAtEnd);
    switch (m_pData->m_parameter) {
        case kRpcVolume:
        case kRpcReverbSend:
            value = VolumeToFactor(value);
            break;
        case kRpcPitch:
            value = PitchToOctaves(value);
            break;
        default:
            break;
    }

    const auto withoutLastFactor = [this](float factor) {
        return m_hasLastValue != 0 && m_lastValue != 0.0f ? factor / m_lastValue : factor;
    };
    const auto withoutLastPitch = [this](float pitch) { return m_hasLastValue != 0 ? pitch - m_lastValue : pitch; };

    GlobalSettings* const settings = m_pEngine->m_pSettings;
    if (m_pSound != nullptr) {
        switch (m_pData->m_parameter) {
            case kRpcVolume:
                m_pSound->SetRpcVolume(withoutLastFactor(m_pSound->m_rpcVolume) * value);
                break;
            case kRpcPitch:
                m_pSound->SetRpcPitch(withoutLastPitch(m_pSound->m_rpcPitch) + value);
                break;
            case kRpcReverbSend:
                if (CallSlot<const GlobalSettingsHeader*>(settings, kSlotSettingsGetHeader)->m_dspParameterCount != 0) {
                    m_pSound->SetReverbSend(withoutLastFactor(m_pSound->m_rpcReverbSend) * value);
                }
                break;
            default:
                break;
        }
    } else if (m_pTrack != nullptr) {
        if (m_pData->m_parameter == kRpcVolume) {
            m_pTrack->SetRpcVolume(withoutLastFactor(m_pTrack->m_rpcVolume) * value);
            if (isAtEnd) {
                if (m_pData->m_variable == kVariableReleaseTime) {
                    m_pTrack->Stop(true);
                } else {
                    m_isAttackRunning = 0;
                }
            }
        } else if (m_pData->m_parameter == kRpcPitch) {
            m_pTrack->SetRpcPitch(withoutLastPitch(m_pTrack->m_rpcPitch) + value);
        }
    } else {
        settings->SetReverbParameter(static_cast<uint16_t>(m_pData->m_parameter - kRpcFirstReverbParameter), value);
    }
    m_lastValue = value;
    m_hasLastValue = 1;
}

/** RpcInstance::AttachToEffect @ 0x82453308 | size: 0x94 — for a curve that sets a parameter of the reverb. */
Result RpcInstance::AttachToEffect(Engine* engine, RpcData* data) {
    m_pEngine = engine;
    m_pData = data;
    if ((engine->GetVariableData(data->m_variable)->m_flags & kVariablePerCue) == 0) {
        m_pVariable = m_pEngine->GetGlobalVariable(m_pData->m_variable);
        if (m_pVariable == nullptr) {
            return kInvalidVariable;
        }
    }
    m_pVariable->m_observers.PushBack(this);
    return kOk;
}

/** RpcInstance::Destroy @ 0x82453108 | size: 0x90 */
void RpcInstance::Destroy() {
    m_vtable = kVtableRpc;
    m_link.m_vtable = kVtableRpcLink;
    if (m_pVariable != nullptr) {
        ObserverNode* const node = m_pVariable->m_observers.Find(this);
        if (node != nullptr) {
            m_pVariable->m_observers.Remove(node);
        }
    }
    m_link.m_vtable = kVtableListNode;
}

/**
 * DeleteRpcInstance @ 0x8244BC40 | size: 0xB4
 * Bit 1 of the flags is set for an array; its length is in the word before it.
 */
void* DeleteRpcInstance(RpcInstance* rpc, uint32_t flags) {
    if ((flags & 2) != 0) {
        uint32_t* const pCount = reinterpret_cast<uint32_t*>(rpc) - 1;
        for (auto i = static_cast<int32_t>(*pCount) - 1; i >= 0; --i) {
            rpc[i].Destroy();
        }
        if ((flags & 1) != 0) {
            XMemFree(pCount, kMemTagRpcInstances);
        }
        return pCount;
    }
    rpc->Destroy();
    if ((flags & 1) != 0) {
        XMemFree(rpc, kMemTagRpcInstance);
    }
    return rpc;
}

/** DeleteRpcInstanceFromLink @ 0x82453100 | size: 0x8 — slot 0 of the table at 0x82004A48. */
void* DeleteRpcInstanceFromLink(ListNode* link, uint32_t flags) {
    auto* const rpc = reinterpret_cast<RpcInstance*>(reinterpret_cast<uint8_t*>(link) - offsetof(RpcInstance, m_link));
    return DeleteRpcInstance(rpc, flags);
}

// ── what the curves set ─────────────────────────────────────────────────────

/** Sound::GetPitch @ 0x82454148 | size: 0x10 */
float Sound::GetPitch() const {
    return m_rpcPitch + m_pitch;
}

/** Sound::UpdatePitch @ 0x82453E18 | size: 0x50 */
void Sound::UpdatePitch() {
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        reinterpret_cast<Track*>(link)->UpdatePitch();
    }
}

/** Sound::SetRpcVolume @ 0x82454020 | size: 0x24 */
void Sound::SetRpcVolume(float volume) {
    m_rpcVolume = volume >= 0.0f ? volume : 0.0f;
    UpdateVolume();
}

/** Sound::SetRpcPitch @ 0x824540C0 | size: 0x8 */
void Sound::SetRpcPitch(float pitch) {
    m_rpcPitch = pitch;
    UpdatePitch();
}

/** Track::UpdatePitch @ 0x82459C90 | size: 0x64 */
void Track::UpdatePitch() {
    if (m_pWave != nullptr) {
        m_pWave->SetPitch(m_pitch + m_pSound->GetPitch() + m_rpcPitch);
    }
}

/** Track::SetRpcVolume @ 0x82459E40 | size: 0x84 */
void Track::SetRpcVolume(float volume) {
    m_rpcVolume = volume >= 0.0f ? volume : 0.0f;
    UpdateVolume();
}

/** Track::SetRpcPitch @ 0x82459EC8 | size: 0x68 */
void Track::SetRpcPitch(float pitch) {
    m_rpcPitch = pitch;
    UpdatePitch();
}

/** Wave::SetPitch @ 0x82458DC0 | size: 0x20 */
void Wave::SetPitch(float pitch) {
    if (m_pPlayEvent != nullptr) {
        CallSlot(m_pPlayEvent, kPlayEventSetPitch, pitch);
    }
}

}  // namespace xact
