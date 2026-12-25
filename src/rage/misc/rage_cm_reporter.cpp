/**
 * rage_cm_reporter.cpp — values that the blocks of a machine report to the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_reporter.hpp"

#include "rage/debug_log.h"

#include <cmath>
#include <cstdlib>

namespace rage {

namespace {

/** The fsel instruction: NaN counts as negative. */
float Select(float test, float ifPositive, float ifNegative) {
    return test >= 0.0f ? ifPositive : ifNegative;
}

float DistanceSquared(const cmVec4& a, const cmVec4& b) {
    const cmVec4 offset = a - b;
    return cmDot3(offset, offset);
}

}  // namespace

// ── cmReporter ───────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmReporter::Reset @ 0x82273990 | size: 0x78 */
void cmReporter::Reset() {
    m_count = 0;
    switch (m_value.m_dim) {
        case CM_DIM_INT:    m_value.m_int = 0; break;
        case CM_DIM_FLOAT:  m_value.m_float = 0.0f; break;
        case CM_DIM_BOOL:   m_value.m_bool = false; break;
        case CM_DIM_VECTOR: m_value.m_vector = {}; break;
        default: break;
    }
}

/** cmReporter::Finish @ 0x82273A08 | size: 0x20 */
void cmReporter::Finish() {
    if (m_count == 0) {
        m_value.SetFromPort(m_default);
    }
}

/** cmReporter::SetDefault @ 0x82273E68 | size: 0x58 */
void cmReporter::SetDefault(const cmNodePort& port) {
    m_default = port;
    m_value.m_dim = static_cast<uint8_t>(port.GetDim());
}

}  // namespace rage

// ── Reporters ────────────────────────────────────────────────────────────────────────────────────────────────────────
//
// These classes are global in the original.

using namespace rage;

/** cmNoneReporter — the default value, whatever is reported. vtable @ 0x820564FC */
class cmNoneReporter : public cmReporter {
    /** cmNoneReporter::Finish @ 0x82273A28 | size: 0x18 */
    void Finish() override {
        m_count = 0;
        m_value.SetFromPort(m_default);
    }
    void Report(const cmNodePort& /*port*/) override {}
};

/** cmFirstReporter — vtable @ 0x82056514 */
class cmFirstReporter : public cmReporter {
    /** cmFirstReporter::Report @ 0x82273A40 | size: 0x18 */
    void Report(const cmNodePort& port) override {
        if (m_count == 1) {
            m_value.SetFromPort(port);
        }
    }
};

/** cmLastReporter — vtable @ 0x8205652C */
class cmLastReporter : public cmReporter {
    /** cmLastReporter::Report @ 0x82273A58 | size: 0x8 */
    void Report(const cmNodePort& port) override { m_value.SetFromPort(port); }
};

/** cmAndReporter — vtable @ 0x82056544. The value starts as false, so it never becomes true. */
class cmAndReporter : public cmReporter {
    /** cmAndReporter::Report @ 0x82273A60 | size: 0x54 */
    void Report(const cmNodePort& port) override {
        if (m_value.m_bool) {
            m_value.m_bool = port.GetBool();
        }
    }
};

/** cmOrReporter — vtable @ 0x8205655C */
class cmOrReporter : public cmReporter {
    /** cmOrReporter::Report @ 0x82273AB8 | size: 0x54 */
    void Report(const cmNodePort& port) override {
        if (!m_value.m_bool) {
            m_value.m_bool = port.GetBool();
        }
    }
};

/** cmBitwiseAndReporter — vtable @ 0x82056574. The value starts as 0 and stays 0. */
class cmBitwiseAndReporter : public cmReporter {
    /** cmBitwiseAndReporter::Report @ 0x82273B10 | size: 0x44 */
    void Report(const cmNodePort& port) override { m_value.m_int &= port.GetInt(); }
};

/** cmBitwiseOrReporter — vtable @ 0x8205658C */
class cmBitwiseOrReporter : public cmReporter {
    /** cmBitwiseOrReporter::Report @ 0x82273B58 | size: 0x44 */
    void Report(const cmNodePort& port) override { m_value.m_int |= port.GetInt(); }
};

/** cmSumReporter — vtable @ 0x82056424, constructor @ 0x82273BA0 */
class cmSumReporter : public cmReporter {
    void Report(const cmNodePort& port) override;       // @ 0x82273C00
};

/** cmAvgReporter — vtable @ 0x8205643C */
class cmAvgReporter : public cmSumReporter {
    void Finish() override;                             // @ 0x82273CB0
};

/** cmMostReporter — whether most of the reports are true. vtable @ 0x820565A4 */
class cmMostReporter : public cmReporter {
    void Reset() override;                              // @ 0x82273D98
    void Finish() override;                             // @ 0x82273DC8
    void Report(const cmNodePort& port) override;       // @ 0x82273E10
};

/** cmMinReporter — the least value, for vectors of each component. vtable @ 0x820565BC */
class cmMinReporter : public cmReporter {
    void Report(const cmNodePort& port) override;       // @ 0x82273EC0
};

/** cmMaxReporter — the greatest value, for vectors of each component. vtable @ 0x820565D4 */
class cmMaxReporter : public cmReporter {
    void Report(const cmNodePort& port) override;       // @ 0x82273FE8
};

/**
 * cmTargetReporter — the report nearest to a target, 0x80 bytes. The common part of the next two classes: the original
 * has it only once too, but both of its classes derive from cmReporter itself.
 *
 * The target is meant to be the default value. Nothing gives m_target a type, though, so it keeps what it had at first:
 * 0 here. The original clears only the first word, y and z of a vector are what the memory held before.
 */
class cmTargetReporter : public cmReporter {
    void Reset() override;                              // @ 0x82274110
    void Report(const cmNodePort& port) override;       // @ 0x82274138

    cmValue m_target;                                   // +0x50
    bool    m_hasTarget = false;                        // +0x70  not set by the constructor of the original
};

/** cmNearestToReporter — vtable @ 0x820565EC */
class cmNearestToReporter : public cmTargetReporter {};

/** cmFurthestFromReporter — vtable @ 0x82056604. Does the same as cmNearestToReporter in the original too. */
class cmFurthestFromReporter : public cmTargetReporter {};

/** cmSumReporter::Report @ 0x82273C00 | size: 0xB0 */
void cmSumReporter::Report(const cmNodePort& port) {
    switch (m_value.m_dim) {
        case CM_DIM_INT:    m_value.m_int += port.GetInt(); break;
        case CM_DIM_FLOAT:  m_value.m_float += port.GetFloat(); break;
        case CM_DIM_VECTOR: m_value.m_vector = m_value.m_vector + port.GetVector(); break;
        default: break;
    }
}

/** cmAvgReporter::Finish @ 0x82273CB0 | size: 0xE4 — an integer without reports stops the original. */
void cmAvgReporter::Finish() {
    switch (m_value.m_dim) {
        case CM_DIM_INT:
            m_value.m_int /= m_count;
            break;
        case CM_DIM_FLOAT:
            m_value.m_float /= static_cast<float>(m_count);
            break;
        case CM_DIM_VECTOR:
            m_value.m_vector = m_value.m_vector * (1.0f / static_cast<float>(m_count));
            break;
        default:
            break;
    }
    if (m_count == 0) {
        m_value.SetFromPort(m_default);
    }
}

/** cmMostReporter::Reset @ 0x82273D98 | size: 0x30 — counts in the value, as an integer. */
void cmMostReporter::Reset() {
    cmReporter::Reset();
    m_value.m_dim = CM_DIM_INT;
    m_value.m_int = 0;
}

/** cmMostReporter::Finish @ 0x82273DC8 | size: 0x48 */
void cmMostReporter::Finish() {
    m_value.m_dim = CM_DIM_BOOL;
    m_value.m_bool = m_value.m_int > m_count / 2;
    if (m_count == 0) {
        m_value.SetFromPort(m_default);
    }
}

/**
 * cmMostReporter::Report @ 0x82273E10 | size: 0x54
 *
 * The number never gets above 1, so the result is wrong for more than two reports. The original does this.
 */
void cmMostReporter::Report(const cmNodePort& port) {
    m_value.m_int = m_value.m_int + (port.GetBool() ? 1 : 0) != 0 ? 1 : 0;
}

/** cmMinReporter::Report @ 0x82273EC0 | size: 0x128 */
void cmMinReporter::Report(const cmNodePort& port) {
    if (m_count == 1) {
        m_value.SetFromPort(port);
        return;
    }
    switch (m_value.m_dim) {
        case CM_DIM_INT: {
            const int32_t value = port.GetInt();
            if (value < m_value.m_int) {
                m_value.m_int = value;
            }
            break;
        }
        case CM_DIM_FLOAT: {
            const float value = port.GetFloat();
            m_value.m_float = Select(value - m_value.m_float, m_value.m_float, value);
            break;
        }
        case CM_DIM_VECTOR: {
            const cmVec4 value = port.GetVector();
            cmVec4& least = m_value.m_vector;
            least.x = Select(least.x - value.x, value.x, least.x);
            least.y = Select(least.y - value.y, value.y, least.y);
            least.z = Select(least.z - value.z, value.z, least.z);
            break;
        }
        default:
            break;
    }
}

/** cmMaxReporter::Report @ 0x82273FE8 | size: 0x128 */
void cmMaxReporter::Report(const cmNodePort& port) {
    if (m_count == 1) {
        m_value.SetFromPort(port);
        return;
    }
    switch (m_value.m_dim) {
        case CM_DIM_INT: {
            const int32_t value = port.GetInt();
            if (value > m_value.m_int) {
                m_value.m_int = value;
            }
            break;
        }
        case CM_DIM_FLOAT: {
            const float value = port.GetFloat();
            m_value.m_float = Select(value - m_value.m_float, value, m_value.m_float);
            break;
        }
        case CM_DIM_VECTOR: {
            const cmVec4 value = port.GetVector();
            cmVec4& greatest = m_value.m_vector;
            greatest.x = Select(greatest.x - value.x, greatest.x, value.x);
            greatest.y = Select(greatest.y - value.y, greatest.y, value.y);
            greatest.z = Select(greatest.z - value.z, greatest.z, value.z);
            break;
        }
        default:
            break;
    }
}

/** cmTargetReporter::Reset @ 0x82274110 | size: 0x28 */
void cmTargetReporter::Reset() {
    cmReporter::Reset();
    m_hasTarget = false;
}

/** cmTargetReporter::Report @ 0x82274138 | size: 0x178 */
void cmTargetReporter::Report(const cmNodePort& port) {
    if (!m_hasTarget) {
        m_target.SetFromPort(m_default);
        m_hasTarget = true;
    }
    if (m_count == 1) {
        m_value.SetFromPort(port);
        return;
    }
    switch (m_value.m_dim) {
        case CM_DIM_INT: {
            const int32_t distance = std::abs(m_value.m_int - m_target.m_int);
            const int32_t value = port.GetInt();
            if (std::abs(value - m_target.m_int) < distance) {
                m_value.m_int = value;
            }
            break;
        }
        case CM_DIM_FLOAT: {
            const float distance = std::fabs(m_value.m_float - m_target.m_float);
            const float value = port.GetFloat();
            if (std::fabs(value - m_target.m_float) < distance) {
                m_value.m_float = value;
            }
            break;
        }
        case CM_DIM_VECTOR: {
            const float distance = DistanceSquared(m_value.m_vector, m_target.m_vector);
            const cmVec4 value = port.GetVector();
            if (DistanceSquared(value, m_target.m_vector) < distance) {
                m_value.m_vector = value;
            }
            break;
        }
        default:
            break;
    }
}

namespace rage {

// ── Construction ─────────────────────────────────────────────────────────────────────────────────────────────────────

/**
 * cmReporterCtor — vtables @ 0x82056454 to 0x820564F0
 *
 * Create is at 0x82274A60 for cmNoneReporter, and then for the others in the order of RegisterAll at 0x82274B00,
 * 0x82274BA0, 0x82274C40, 0x82274CE0, 0x82274D80, 0x82274E20, 0x82274EC0, 0x82274F28, 0x82274FB0, 0x82275050,
 * 0x822750F0, 0x82275190 and 0x82275240.
 */
template <typename T>
struct cmReporterCtor : public cmReporterCtorBase {
    cmReporter* Create() const override { return new T; }
};

/** cmReporterFactory::RegisterAll @ 0x822742B0 | size: 0x4B4 */
void cmReporterFactory::RegisterAll() {
    m_ctors.Add("none", new cmReporterCtor<cmNoneReporter>);
    m_ctors.Add("first", new cmReporterCtor<cmFirstReporter>);
    m_ctors.Add("last", new cmReporterCtor<cmLastReporter>);
    m_ctors.Add("and", new cmReporterCtor<cmAndReporter>);
    m_ctors.Add("or", new cmReporterCtor<cmOrReporter>);
    m_ctors.Add("bitwiseand", new cmReporterCtor<cmBitwiseAndReporter>);
    m_ctors.Add("bitwiseor", new cmReporterCtor<cmBitwiseOrReporter>);
    m_ctors.Add("sum", new cmReporterCtor<cmSumReporter>);
    m_ctors.Add("avg", new cmReporterCtor<cmAvgReporter>);
    m_ctors.Add("most", new cmReporterCtor<cmMostReporter>);
    m_ctors.Add("min", new cmReporterCtor<cmMinReporter>);
    m_ctors.Add("max", new cmReporterCtor<cmMaxReporter>);
    m_ctors.Add("nearestto", new cmReporterCtor<cmNearestToReporter>);
    m_ctors.Add("furthestfrom", new cmReporterCtor<cmFurthestFromReporter>);
    m_ctors.Sort();
}

/** cmReporterFactory::Create @ 0x822747C8 | size: 0xA8 */
cmReporter* cmReporterFactory::Create(const char* pName) const {
    const cmReporterCtorBase* const* const ppCtor = m_ctors.Find(pName);
    if (ppCtor == nullptr) {
        rage_DebugLog("Couldn't create reporter named %s", pName);
        return nullptr;
    }
    return (*ppCtor)->Create();
}

/** cmReporterTable::Find @ 0x82274870 | size: 0x90 */
cmReporter* cmReporterTable::Find(const char* pName) const {
    cmReporter* const* const ppReporter = cmNameTable::Find(pName);
    return ppReporter != nullptr ? *ppReporter : nullptr;
}

}  // namespace rage
