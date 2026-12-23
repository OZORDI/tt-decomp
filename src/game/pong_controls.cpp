/**
 * pong_controls.cpp — button queries on the per-controller records
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_controls.hpp"

extern float g_audRealFrameTime;                         // @ 0x825CAF0C  not changed by slow motion
extern "C" void nop_8240E6D0(const char* format, ...);      // @ 0x8240E6D0, empty in the shipped game

namespace {

// Buttons 0x22..0x29 and 0x2A..0x31 are two groups of eight that behave like
// the eight directions of a stick, clockwise. Which direction comes first is
// not known.
enum {
    STICK1_FIRST = 0x22,
    STICK2_FIRST = 0x2A,
    STICK_DIRECTIONS = 8,
};

bool IsDown(uint8_t sample, uint8_t flip) {
    return (sample ^ flip) > 0x7F;
}

// Swaps directions 0/4, 1/3 and 5/7.
int MirrorA(int direction) {
    return (12 - direction) % STICK_DIRECTIONS;
}

// Swaps directions 1/7, 2/6 and 3/5.
int MirrorB(int direction) {
    return (8 - direction) % STICK_DIRECTIONS;
}

int RemapDirection(int button, int first, bool mirrorA, bool mirrorB) {
    int direction = button - first;
    if (mirrorA) {
        direction = MirrorA(direction);
    }
    if (mirrorB) {
        direction = MirrorB(direction);
    }
    return first + direction;
}

}  // namespace

/** ControllerRecord::ControllerRecord @ 0x821E0138 | size: 0xBC */
ControllerRecord::ControllerRecord() {
    m_buttonCapacity = kButtonCount;
    m_pButtons = new ButtonState[kButtonCount]();
    m_buttonCount = kButtonCount;
}

/**
 * ControllerRecord::RemapButton @ 0x821E0270 | size: 0x240
 *
 * Applies the stick mirroring of this controller to a button code. The
 * original is four jump tables.
 */
int ControllerRecord::RemapButton(int button) const {
    if (button >= STICK1_FIRST && button < STICK1_FIRST + STICK_DIRECTIONS) {
        return RemapDirection(button, STICK1_FIRST, m_bMirrorStick1A != 0, m_bMirrorStick1B != 0);
    }
    if (button >= STICK2_FIRST && button < STICK2_FIRST + STICK_DIRECTIONS) {
        return RemapDirection(button, STICK2_FIRST, m_bMirrorStick2A != 0, m_bMirrorStick2B != 0);
    }
    return button;
}

/** ControllerRecord::IsButtonDown @ 0x821E04B0 | size: 0x54 */
bool ControllerRecord::IsButtonDown(int button) const {
    const ButtonState& state = m_pButtons[RemapButton(button)];
    return IsDown(state.m_current, state.m_flip);
}

/** CheckButtonPressed @ 0x821DFFF8 | size: 0x6C */
bool CheckButtonPressed(void* record) {
    const ButtonState* state = static_cast<const ButtonState*>(record);
    return IsDown(state->m_current, state->m_flip) && !IsDown(state->m_previous, state->m_flip);
}

/** CheckButtonReleased @ 0x821E0068 | size: 0x70 */
bool CheckButtonReleased(void* record) {
    const ButtonState* state = static_cast<const ButtonState*>(record);
    return !IsDown(state->m_current, state->m_flip) && IsDown(state->m_previous, state->m_flip);
}

/** ButtonState::GetAxis @ 0x821E00D8 | size: 0x60 (was game_00D8) */
float ButtonState::GetAxis() const {
    const float value = (static_cast<float>(m_current ^ m_flip) - 127.5f) * 0.007843138f;   // 1 / 127.5
    if (value < -1.0f)
        return -1.0f;
    return value > 1.0f ? 1.0f : value;
}

/** ControllerRecords::Update @ 0x821E0B00 | size: 0xA8 */
void ControllerRecords::Update() {
    for (ControllerRecord& record : m_records) {
        record.m_mapper.Update();

        ControllerSequences* const sequences = record.m_pSequences;
        if (sequences == nullptr || !sequences->m_isOn || sequences->m_pOwner == nullptr ||
            sequences->m_pSet == nullptr) {
            continue;
        }
        for (ControllerSequences::Entry& entry : sequences->m_entries) {
            entry.Update(g_audRealFrameTime, *sequences->m_pOwner, sequences->m_onEntered);
        }
    }
}

// ── ControllerSequences ─────────────────────────────────────────────────────

/** Expanded inline in the original, as are the other two. */
ControllerSequences::ControllerSequences() {
    for (Entry& entry : m_entries) {
        entry = {Entry::ON, nullptr, 0.0f, 0};
    }
}

void ControllerSequences::SetSequences(ControllerSequenceSet* set) {
    m_pSet = set;
    for (int i = 0; i < kMaxSequences; ++i) {
        Entry& entry = m_entries[i];
        entry.m_flags &= ~Entry::USABLE;
        if (i >= set->m_count) {
            entry.m_pSequence = nullptr;
            entry.Restart();
            continue;
        }
        const gdInputSeq* const sequence = entry.m_pSequence = set->m_pSequences[i];
        if (m_pOwner == nullptr) {
            continue;
        }
        if (sequence->m_firstButton < ControllerRecord::kButtonCount &&
            sequence->m_lastButton < ControllerRecord::kButtonCount) {
            entry.m_flags |= Entry::USABLE;
        } else {
            nop_8240E6D0("desired range for sequence %s is invalid - min: %d max: %d, got: %d", sequence->m_pName,
                         sequence->m_firstButton, sequence->m_lastButton, ControllerRecord::kButtonCount);
        }
    }
}

void ControllerSequences::Restart() {
    m_isOn = true;
    for (Entry& entry : m_entries) {
        entry.Restart();
    }
}

/**
 * ControllerSequences::Entry::Update @ 0x8220D418 | size: 0x228 (was game_D418)
 *
 * Every step has a button and the times before which it is too early and after which it is
 * too late. Another button of the range that the sequence watches starts it over.
 */
void ControllerSequences::Entry::Update(float seconds, const ControllerRecord& controller,
                                        const netCallback& callback) {
    m_flags &= ~ENTERED;
    gdInputSeq* const sequence = m_pSequence;
    if (!(m_flags & ON) || sequence == nullptr || !(m_flags & USABLE)) {
        return;
    }
    if (sequence->m_isEnabled != ((m_flags & STARTED) != 0)) {
        Restart();
        m_flags = sequence->m_isEnabled ? m_flags | STARTED : m_flags & ~STARTED;
        if (!sequence->m_isEnabled) {
            return;
        }
    }

    const gdInputSeqStep& step = sequence->m_pSteps[m_step];
    m_time += seconds;
    if (m_time > step.m_maxSeconds) {
        Restart();
        return;
    }

    bool isRightPressed = false;
    bool isOtherPressed = false;
    for (int button = sequence->m_firstButton; button <= sequence->m_lastButton; ++button) {
        if (button == step.m_button) {
            isRightPressed = CheckButtonPressed(&controller.m_pButtons[controller.RemapButton(button)]);
        } else if (!isOtherPressed) {
            isOtherPressed = CheckButtonPressed(&controller.m_pButtons[controller.RemapButton(button)]);
        }
    }

    if (!(m_time >= step.m_minSeconds)) {
        if (isRightPressed || isOtherPressed) {
            Restart();
        }
        return;
    }
    if (isOtherPressed) {
        Restart();
        return;
    }
    if (!isRightPressed) {
        return;
    }
    m_time = 0.0f;
    ++m_step;
    if (m_step == sequence->m_stepCount) {
        m_flags |= ENTERED;
        callback.Invoke(m_pSequence);
        Restart();
    }
}
