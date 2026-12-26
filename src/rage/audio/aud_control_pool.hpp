/**
 * aud_control_pool.hpp — controls for sounds that nobody owns
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "aud_control.hpp"

namespace rage {

/** Owner of a control  [vtable @ 0x82074B88]. */
struct audControlWrapper {
    explicit audControlWrapper(audControl* pControl) : m_pControl(pControl) {}
    virtual ~audControlWrapper();                // [0] @ 0x823F7C88
    /** The name follows from the values; no caller is known. */
    virtual bool Is3d() const { return false; }  // [1] @ 0x8210CAF8
    audControlWrapper(const audControlWrapper&) = delete;
    audControlWrapper& operator=(const audControlWrapper&) = delete;

    audControl* m_pControl;               // +0x04
    bool        m_isAutoReleased = false;  // +0x08  goes back to the pool when the sound has ended
};

/** [vtable @ 0x82074BA8] */
struct audControl2dWrapper : public audControlWrapper {
    audControl2dWrapper();  // @ 0x823F7D60
};

/** [vtable @ 0x82074B98] */
struct audControl3dWrapper : public audControlWrapper {
    audControl3dWrapper();                       // @ 0x823F7CD8
    bool Is3d() const override { return true; }  // [1] @ 0x8210CBD0
};

/** Array of fixed capacity. */
struct audWrapperList {
    audWrapperList() = default;
    ~audWrapperList();
    audWrapperList(const audWrapperList&) = delete;
    audWrapperList& operator=(const audWrapperList&) = delete;

    void Reserve(uint16_t capacity);
    void Push(audControlWrapper* pWrapper) { m_ppItems[m_count++] = pWrapper; }
    audControlWrapper* Pop() { return m_ppItems[--m_count]; }
    void RemoveAt(int32_t index);

    audControlWrapper** m_ppItems = nullptr;  // +0x00
    uint16_t            m_count = 0;          // +0x04
    uint16_t            m_capacity = 0;       // +0x06
};

/** audControlPool */
class audControlPool {
public:
    audControlPool(int32_t num2d, int32_t num3d);                // @ 0x823F7DE8
    ~audControlPool();                                           // @ 0x823F8208
    audControlPool(const audControlPool&) = delete;
    audControlPool& operator=(const audControlPool&) = delete;

    audControl* Get(bool is3d, bool isAutoReleased);             // @ 0x823F8310
    void Release(audControl* pControl);                          // @ 0x823F85A8
    void Update();                                               // @ 0x823F8780

private:
    static bool ReleaseFrom(audWrapperList& used, audWrapperList& unused, const audControl* pControl);
    static void ReleaseStopped(audWrapperList& used, audWrapperList& unused);

    audControl2dWrapper* m_p2dWrappers;  // +0x00
    audControl3dWrapper* m_p3dWrappers;  // +0x04
    audWrapperList       m_unused2d;     // +0x08
    audWrapperList       m_used2d;       // +0x10
    audWrapperList       m_unused3d;     // +0x18
    audWrapperList       m_used3d;       // +0x20
};

}  // namespace rage

void audControl_SetGroup(rage::audControl* pControl, rage::audControlGroup* pGroup);  // @ 0x821621B8
