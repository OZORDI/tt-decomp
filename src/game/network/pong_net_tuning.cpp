/**
 * pong_net_tuning.cpp — settings of the network code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_tuning.hpp"

#include <cstdio>

#include "rage/data/dat_parser.hpp"

extern "C" {
void rage_free(void* block);                      // @ 0x820C00C0
char* rage_strDuplicate(const char* text);        // @ 0x820C29E0
}

namespace {

void Register(rage::datParser& parser, const char* name, bool& value) {
    parser.AddValue(rage::datParserRecord::kBool, name, &value);
}
void Register(rage::datParser& parser, const char* name, int32_t& value) {
    parser.AddValue(rage::datParserRecord::kInt, name, &value);
}
void Register(rage::datParser& parser, const char* name, float& value) {
    parser.AddValue(rage::datParserRecord::kFloat, name, &value);
}

}  // namespace

// ── netPoliciesDerived ──────────────────────────────────────────────────────

/** netPoliciesDerived::netPoliciesDerived @ 0x823D0A50 | size: 0x94 */
netPoliciesDerived::netPoliciesDerived(const char* name) : m_name(name) {
    m_values.m_keepAliveInterval = 0;
    m_values.m_retransTimeout = 1000;
}

/** netPoliciesDerived::RegisterFields @ 0x823D0AE8 | size: 0x1B0 */
void netPoliciesDerived::RegisterFields(rage::datParser& parser) {
    char name[100];
    const auto registerPolicy = [&](const char* policy, auto& value) {
        std::snprintf(name, sizeof(name), "%s.%s", m_name, policy);
        Register(parser, name, value);
    };
    registerPolicy("policies.retransTimeout", m_values.m_retransTimeout);
    registerPolicy("policies.connectTimeout", m_values.m_connectTimeout);
    registerPolicy("policies.maxRetries", m_values.m_maxRetries);
    registerPolicy("policies.keepAliveInterval", m_values.m_keepAliveInterval);
    registerPolicy("policies.QoSInterval", m_values.m_qosInterval);
    registerPolicy("policies.NotifyAcks", m_notifyAcks);
    registerPolicy("policies.IsCompressed", m_isCompressed);
}

void netPoliciesDerived::SetOnChanged(const netCallback& callback) {
    m_onChanged = callback;
    m_onChanged.Invoke(nullptr);
}

// ── NetTuningData ───────────────────────────────────────────────────────────

/** NetTuningData::NetTuningData @ 0x823D0C98 | size: 0x194 */
NetTuningData::NetTuningData() {
    rage_free(m_pFileName);
    m_pFileName = rage_strDuplicate("PongNet");
    parFileIO::Load();
}

/** NetTuningData::SetOnPoliciesChanged @ 0x823D0EA8 | size: 0x124 */
void NetTuningData::SetOnPoliciesChanged(const netCallback& callback) {
    m_initialPolicies.SetOnChanged(callback);
    m_loadingPolicies.SetOnChanged(callback);
    m_inGamePolicies.SetOnChanged(callback);
    m_spectatorPolicies.SetOnChanged(callback);
    m_spectatorLoadingPolicies.SetOnChanged(callback);
}

/** NetTuningData::GetDirectory @ 0x823D0FD0 | size: 0xC */
const char* NetTuningData::GetDirectory() const {
    return "tune/net";
}

/** NetTuningData::GetFileType @ 0x823D0FE0 | size: 0xC */
const char* NetTuningData::GetFileType() const {
    return "NetTuningData";
}

/** NetTuningData::RegisterFields @ 0x823D0FF0 | size: 0x32C. "latancy" is spelled like that in the file. */
void NetTuningData::RegisterFields(void* pParser) {
    auto& parser = *static_cast<rage::datParser*>(pParser);
    m_initialPolicies.RegisterFields(parser);
    m_loadingPolicies.RegisterFields(parser);
    m_inGamePolicies.RegisterFields(parser);
    m_spectatorPolicies.RegisterFields(parser);
    m_spectatorLoadingPolicies.RegisterFields(parser);

    Register(parser, "mergeTime", m_mergeTime);
    Register(parser, "timeSyncLimit", m_timeSyncLimit);
    Register(parser, "introWaitWarningLimit", m_introWaitWarningLimit);
    Register(parser, "serveTimeDelay", m_serveTimeDelay);
    Register(parser, "hitSamplesPerSecond", m_hitSamplesPerSecond);
    Register(parser, "junkSwingSpeedUp", m_junkSwingSpeedUp);
    Register(parser, "spectatorJoinCutoff", m_spectatorJoinCutoff);
    Register(parser, "maxMoveWithoutClothErr", m_maxMoveWithoutClothErr);
    Register(parser, "allowSpectatorJoinOnTie", m_allowSpectatorJoinOnTie);
    Register(parser, "ballRollingTimeout", m_ballRollingTimeout);
    Register(parser, "maxSpectatorJoinWindow", m_maxSpectatorJoinWindow);
    Register(parser, "LobbyCountdownSeconds", m_lobbyCountdownSeconds);
    Register(parser, "frameRateStallThreshold", m_frameRateStallThreshold);
    Register(parser, "latancyAmountToStartFrameDrop", m_latencyToStartFrameDrop);
    Register(parser, "latencyToFrameDropFactor", m_latencyToFrameDropFactor);
    Register(parser, "loadingLockQueryResendTime", m_loadingLockQueryResendTime);
    Register(parser, "playerMovementSamplesPerSecond", m_playerMovementSamplesPerSecond);
    Register(parser, "remotePlayerMaxVelocity", m_remotePlayerMaxVelocity);
    Register(parser, "remoteGoalTolerance", m_remoteGoalTolerance);
    Register(parser, "serverReadyRemoteGoalTolerance", m_serverReadyRemoteGoalTolerance);
    Register(parser, "maxSamplesForHelperVelocity", m_maxSamplesForHelperVelocity);
    Register(parser, "remoteServeReadyVelocity", m_remoteServeReadyVelocity);
}
