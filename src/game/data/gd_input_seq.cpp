/**
 * gd_input_seq.cpp — series of buttons that turn something on: "in the zone" and the cheats
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_input_seq.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);      // @ 0x8240E6D0, prints a debug message

namespace {

const gdInputSeqStep kITZTopSpinStick[] = {    // @ 0x825C8180
    { { 0.0f, 1.0f }, 0x26 }, { { 0.0f, 1.0f }, 0x22 }, { { 0.0f, 1.0f }, 0x2A },
};
const gdInputSeqStep kITZBackSpinStick[] = {    // @ 0x825C81A4
    { { 0.0f, 1.0f }, 0x22 }, { { 0.0f, 1.0f }, 0x26 }, { { 0.0f, 1.0f }, 0x2E },
};
const gdInputSeqStep kITZLeftSpinStick[] = {    // @ 0x825C81C8
    { { 0.0f, 1.0f }, 0x24 }, { { 0.0f, 1.0f }, 0x28 }, { { 0.0f, 1.0f }, 0x30 },
};
const gdInputSeqStep kITZRightSpinStick[] = {    // @ 0x825C81EC
    { { 0.0f, 1.0f }, 0x28 }, { { 0.0f, 1.0f }, 0x24 }, { { 0.0f, 1.0f }, 0x2C },
};
const gdInputSeqStep kITZTopSpinButton[] = {    // @ 0x825C8210
    { { 0.0f, 1.0f }, 0x26 }, { { 0.0f, 1.0f }, 0x22 }, { { 0.0f, 1.0f }, 0x32 },
};
const gdInputSeqStep kITZBackSpinButton[] = {    // @ 0x825C8234
    { { 0.0f, 1.0f }, 0x22 }, { { 0.0f, 1.0f }, 0x26 }, { { 0.0f, 1.0f }, 0x33 },
};
const gdInputSeqStep kITZLeftSpinButton[] = {    // @ 0x825C8258
    { { 0.0f, 1.0f }, 0x24 }, { { 0.0f, 1.0f }, 0x28 }, { { 0.0f, 1.0f }, 0x34 },
};
const gdInputSeqStep kITZRightSpinButton[] = {    // @ 0x825C827C
    { { 0.0f, 1.0f }, 0x28 }, { { 0.0f, 1.0f }, 0x24 }, { { 0.0f, 1.0f }, 0x35 },
};
const gdInputSeqStep kCheatUnlockAllItems[] = {    // @ 0x825C82A0
    { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x15 }, { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x14 },
    { { 0.0f, 0.5f }, 0x1A }, { { 0.0f, 0.5f }, 0x15 }, { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x14 },
    { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x1B },
};
const gdInputSeqStep kCheatNoBallSpin[] = {    // @ 0x825C8318
    { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x13 },
    { { 0.0f, 0.5f }, 0x1D }, { { 0.0f, 0.5f }, 0x1B }, { { 0.0f, 0.5f }, 0x1D }, { { 0.0f, 0.5f }, 0x1B },
};
const gdInputSeqStep kCheatBigCrowds[] = {    // @ 0x825C8378
    { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x1B },
    { { 0.0f, 0.5f }, 0x1D }, { { 0.0f, 0.5f }, 0x1B }, { { 0.0f, 0.5f }, 0x1D },
};
const gdInputSeqStep kCheatSmallCrowds[] = {    // @ 0x825C83D0
    { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x1A },
    { { 0.0f, 0.5f }, 0x1C }, { { 0.0f, 0.5f }, 0x1A }, { { 0.0f, 0.5f }, 0x1C },
};
const gdInputSeqStep kCheatBigBall[] = {    // @ 0x825C8428
    { { 0.0f, 0.5f }, 0x14 }, { { 0.0f, 0.5f }, 0x15 }, { { 0.0f, 0.5f }, 0x14 }, { { 0.0f, 0.5f }, 0x15 },
    { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x10 },
};
const gdInputSeqStep kCheatVintageAudio[] = {    // @ 0x825C8488
    { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x13 },
    { { 0.0f, 0.5f }, 0x14 }, { { 0.0f, 0.5f }, 0x15 }, { { 0.0f, 0.5f }, 0x14 }, { { 0.0f, 0.5f }, 0x15 },
    { { 0.0f, 0.5f }, 0x1A }, { { 0.0f, 0.5f }, 0x1B },
};
const gdInputSeqStep kCheatSilhouetteMode[] = {    // @ 0x825C8500
    { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x11 }, { { 0.0f, 0.5f }, 0x11 },
    { { 0.0f, 0.5f }, 0x1A }, { { 0.0f, 0.5f }, 0x1C }, { { 0.0f, 0.5f }, 0x1D }, { { 0.0f, 0.5f }, 0x1B },
};
const gdInputSeqStep kCheatKnowYourEnemy[] = {    // @ 0x825C8560
    { { 0.0f, 0.5f }, 0x10 }, { { 0.0f, 0.5f }, 0x11 }, { { 0.0f, 0.5f }, 0x10 }, { { 0.0f, 0.5f }, 0x11 },
    { { 0.0f, 0.5f }, 0x10 }, { { 0.0f, 0.5f }, 0x11 }, { { 0.0f, 0.5f }, 0x1C }, { { 0.0f, 0.5f }, 0x1D },
    { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x13 },
};
const gdInputSeqStep kCheatHotNSweaty[] = {    // @ 0x825C8618
    { { 0.0f, 0.5f }, 0x1D }, { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x1C },
    { { 0.0f, 0.5f }, 0x14 }, { { 0.0f, 0.5f }, 0x15 }, { { 0.0f, 0.5f }, 0x11 }, { { 0.0f, 0.5f }, 0x10 },
    { { 0.0f, 0.5f }, 0x10 }, { { 0.0f, 0.5f }, 0x11 },
};
const gdInputSeqStep kCheatComet[] = {    // @ 0x825C8690
    { { 0.0f, 0.5f }, 0x14 }, { { 0.0f, 0.5f }, 0x15 }, { { 0.0f, 0.5f }, 0x1D }, { { 0.0f, 0.5f }, 0x12 },
    { { 0.0f, 0.5f }, 0x11 }, { { 0.0f, 0.5f }, 0x10 }, { { 0.0f, 0.5f }, 0x13 }, { { 0.0f, 0.5f }, 0x1C },
    { { 0.0f, 0.5f }, 0x10 }, { { 0.0f, 0.5f }, 0x11 },
};
const gdInputSeqStep kCheatNoHud[] = {    // @ 0x825C8708
    { { 0.0f, 0.5f }, 0x1A }, { { 0.0f, 0.5f }, 0x1A }, { { 0.0f, 0.5f }, 0x1B }, { { 0.0f, 0.5f }, 0x1B },
    { { 0.0f, 0.5f }, 0x1C }, { { 0.0f, 0.5f }, 0x1C }, { { 0.0f, 0.5f }, 0x1D }, { { 0.0f, 0.5f }, 0x1D },
    { { 0.0f, 0.5f }, 0x11 }, { { 0.0f, 0.5f }, 0x11 },
};
const gdInputSeqStep kCheatAIBattle[] = {    // @ 0x825C8780
    { { 0.0f, 0.5f }, 0x12 }, { { 0.0f, 0.5f }, 0x14 }, { { 0.0f, 0.5f }, 0x15 }, { { 0.0f, 0.5f }, 0x15 },
    { { 0.0f, 0.5f }, 0x14 }, { { 0.0f, 0.5f }, 0x15 }, { { 0.0f, 0.5f }, 0x15 }, { { 0.0f, 0.5f }, 0x10 },
    { { 0.0f, 0.5f }, 0x11 }, { { 0.0f, 0.5f }, 0x1D },
};

}  // namespace

const gdInputSeqDef g_inputSequences[gdInputSeq::kSequenceCount] = {
    { "ITZ_TopSpinStick", true, 34, 53, 3, kITZTopSpinStick },
    { "ITZ_BackSpinStick", true, 34, 53, 3, kITZBackSpinStick },
    { "ITZ_LeftSpinStick", true, 34, 53, 3, kITZLeftSpinStick },
    { "ITZ_RightSpinStick", true, 34, 53, 3, kITZRightSpinStick },
    { "ITZ_TopSpinButton", true, 34, 53, 3, kITZTopSpinButton },
    { "ITZ_BackSpinButton", true, 34, 53, 3, kITZBackSpinButton },
    { "ITZ_LeftSpinButton", true, 34, 53, 3, kITZLeftSpinButton },
    { "ITZ_RightSpinButton", true, 34, 53, 3, kITZRightSpinButton },
    { "Cheat_UnlockAllItems", true, 12, 29, 10, kCheatUnlockAllItems },
    { "Cheat_NoBallSpin", true, 12, 29, 8, kCheatNoBallSpin },
    { "Cheat_BigCrowds", true, 12, 29, 7, kCheatBigCrowds },
    { "Cheat_SmallCrowds", true, 12, 29, 7, kCheatSmallCrowds },
    { "Cheat_BigBall", true, 12, 29, 8, kCheatBigBall },
    { "Cheat_VintageAudio", true, 12, 29, 10, kCheatVintageAudio },
    { "Cheat_SilhouetteMode", true, 12, 29, 8, kCheatSilhouetteMode },
    { "Cheat_KnowYourEnemy", true, 12, 29, 11, kCheatKnowYourEnemy },
    { "Cheat_HotNSweaty", true, 12, 29, 10, kCheatHotNSweaty },
    { "Cheat_Comet", true, 12, 29, 10, kCheatComet },
    { "Cheat_NoHud", true, 12, 29, 10, kCheatNoHud },
    { "Cheat_AIBattle", true, 12, 29, 10, kCheatAIBattle },
};

/** gdInputSeq::CreateArray @ 0x8220D158 | size: 0x104 (was atSingleton_D158_h) */
gdInputSeq* gdInputSeq::CreateArray(int32_t count) {
    gdInputSeq* const sequences = new gdInputSeq[count];
    for (int32_t i = 0; i < count; ++i) {
        sequences[i].Set(g_inputSequences[i]);
    }
    return sequences;
}

/** gdInputSeq::Set @ 0x8220D318 | size: 0x100 (was atSingleton_D318_fw) */
void gdInputSeq::Set(const gdInputSeqDef& def) {
    bool isValid = true;
    for (int32_t i = 0; i < def.m_stepCount; ++i) {
        const float* const timeouts = def.m_pSteps[i].m_timeouts;
        if (timeouts[1] < 0.0f || timeouts[1] > 1.0f || timeouts[0] < 0.0f || timeouts[0] > 1.0f) {
            nop_8240E6D0("invalid timeouts found in sequence %s, forcing disabled state", def.m_pName);
            isValid = false;
        }
    }
    m_pName = def.m_pName;
    m_isEnabled = def.m_isEnabled && isValid;
    m_isValid = isValid;
    m_minFrames = def.m_minFrames;
    m_maxFrames = def.m_maxFrames;
    m_stepCount = def.m_stepCount;
    m_pSteps = def.m_pSteps;
}
