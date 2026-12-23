/**
 * rage_cm_reporter.hpp — values that the blocks of a machine report to the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each frame, every running block passes its values on to the reporters of the machine. A reporter
 * makes one value of all that it gets.
 */
#pragma once

#include "rage_cm_name_table.hpp"
#include "rage_cm_types.hpp"

namespace rage {

/** cmReporter — vtable @ 0x8205640C, 0x50 bytes */
class cmReporter {
public:
    virtual void Reset();                                    // [0] @ 0x82273990  before the reports of a frame
    virtual void Finish();                                   // [1] @ 0x82273A08  after them
    virtual void SetDefault(const cmNodePort& port);         // [2] @ 0x82273E68  also sets the type of the value
    virtual void Report(const cmNodePort& port) = 0;         // [3]  m_count includes this report

    alignas(16) cmNodePort m_default;                        // +0x10  the value if there are no reports
    cmValue    m_value;                                      // +0x20
    int32_t    m_count = 0;                                  // +0x40  reports in this frame
};

/** cmReporterCtorBase — makes reporters of one class. */
struct cmReporterCtorBase {
    virtual cmReporter* Create() const = 0;                  // [0]
};

/** cmReporterFactory — makes reporters by the name of their class. The original has no vtable for it. */
class cmReporterFactory {
public:
    void RegisterAll();                                      // @ 0x822742B0
    /** Null for an unknown name. @ 0x822747C8 */
    cmReporter* Create(const char* pName) const;

private:
    cmNameTable<const cmReporterCtorBase*> m_ctors;          // +0x00
};

/** The reporters of a machine by the name of their value. */
class cmReporterTable : public cmNameTable<cmReporter*> {
public:
    /** Null for an unknown name. @ 0x82274870 */
    const cmReporter* Find(const char* pName) const;
};

}  // namespace rage
