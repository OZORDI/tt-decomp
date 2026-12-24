/**
 * sn_events.cpp — types of the events of the sessions
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Addresses of the vtable, of the type, of GetType(), of GetName() and of the copy of
 * hsmStateBase::Post() or hsmEventQueue::Post() for the event. "-": there is no such copy, Post()
 * is inlined or the event is not sent. The names begin with "Evt".
 *
 * The destructor of an event is 0x823DD6E8; those of Join and FindSessionSyslink (0x823EE170),
 * RemoteJoin and JoinRequest (0x823E7EE8) and JoinReply, JoinAccepted and JoinDenied (0x823F0F20)
 * also destroy the data of the gamer. The constructor of snEvent is 0x823DDA08.
 * The functions that link the types are 0x40 bytes long and start at 0x82581968.
 *
 *   HostChangePresenceSucceeded    8207288C  825D18AC  823DD508  823DD518  -
 *   ChangePresenceSucceeded        820728A0  825D18B8  823DD528  823DD538  823EAAC8
 *   ChangePresenceFailed           820728B4  825D18C4  823DD548  823DD558  823EAB70
 *   MigrateSucceeded               820728C8  825D18D0  823DD568  823DD578  823E9F08
 *   MigrateFailed                  820728DC  825D18DC  823DD588  823DD598  823E9FB0
 *   Start                          820728F0  825D1900  823DD5A8  823DD5B8  -
 *   StartSucceeded                 82072904  825D190C  823DD5C8  823DD5D8  -
 *   StartFailed                    82072918  825D1918  823DD5E8  823DD5F8  823EAC18
 *   End                            8207292C  825D1924  823DD608  823DD618  -
 *   EndSucceeded                   82072940  825D1930  823DD628  823DD638  -
 *   EndFailed                      82072954  825D193C  823DD648  823DD658  823EACC0
 *   Destroy                        82072968  825D1948  823DD668  823DD678  -
 *   DestroySucceeded               8207297C  825D1954  823DD688  823DD698  -
 *   DestroyFailed                  82072990  825D1960  823DD6A8  823DD6B8  823EAA20
 *   HostCreate                     820729A4  825D187C  823DD6C8  823DD6D8  823EB788
 *   GuestCreate                    820729B8  825D1888  823DD730  823DD740  823EB858
 *   OfflineCreate                  (none)    825D1894  (none: never created)
 *   ChangePresence                 820729CC  825D18A0  823DD750  823DD760  823EB950
 *   KillConnection                 820729E0  -         -
 *   DroppedConnection              820729F4  825D1978  823DD8A0  823DD8B0  823EBBD0
 *   ClosedConnection               82072A08  825D1984  823DD8C0  823DD8D0  823EBCB0
 *   CreateFailed                   82072A28  825D1A68  823DD928  823DD938  823E93D0
 *   GuestCreateSucceeded           82072A3C  825D1A74  823DD948  823DD958  -
 *   RequestConfigFailed            82072A50  825D1A80  823DD968  823DD978  -
 *   ApplyConfigFailed              82072A64  825D1A8C  823DD988  823DD998  823E9530
 *   StartInProgressSession         82072A78  825D1AA4  823DD9A8  823DD9B8  -
 *   StartSessionFailed             82072A8C  825D1AB0  823DD9C8  823DD9D8  823E95D8
 *   CreateSucceeded                82072AA0  825D1A5C  823DD9E8  823DD9F8  823E9478
 *   JoinSucceeded                  82072CF4  825D17A4  823DED68  823DED78  823E9728
 *   JoinFailed                     82072D08  825D17B0  823DED88  823DED98  823E97D0
 *   LocalJoinSucceeded             82072D1C  825D17BC  823DEDA8  823DEDB8  -
 *   LocalJoinFailed                82072D30  825D17C8  823DEDC8  823DEDD8  823E9878
 *   RemoteJoinSucceeded            82072D44  825D17D4  823DEDE8  823DEDF8  -
 *   RemoteJoinFailed               82072D58  825D17E0  823DEE08  823DEE18  823E99C8
 *   RequestJoinSucceeded           82072D6C  825D17EC  823DEE28  823DEE38  -
 *   RequestJoinFailed              82072D80  825D17F8  823DEE48  823DEE58  823E9920
 *   AcceptJoinRequestSucceeded     82072D94  825D1804  823DEE68  823DEE78  -
 *   AcceptJoinRequestFailed        82072DA8  825D1810  823DEE88  823DEE98  823E9A70
 *   SessionJoinSucceeded           82072DBC  825D181C  823DEEA8  823DEEB8  -
 *   SessionJoinFailed              82072DD0  825D1828  823DEEC8  823DEED8  823E9680
 *   Join                           82072DE4  825D1834  823DEEE8  823DEEF8  -
 *   RemoteJoin                     82072DF8  825D1840  823DEF08  823DEF18  823EBE68
 *   JoinRequest                    82072E0C  825D184C  823DEF28  823DEF38  823EBD90
 *   JoinReply                      82072E20  825D1858  823DEF48  823DEF58  -
 *   LeaveSucceeded                 820730BC  825D1990  823E0578  823E0588  823E9B18
 *   LeaveFailed                    820730D0  825D199C  823E0598  823E05A8  823E9BC0
 *   LocalLeaveSucceeded            820730E4  825D19A8  823E05B8  823E05C8  -
 *   LocalLeaveFailed               820730F8  825D19B4  823E05D8  823E05E8  823E9C68
 *   RemoteLeaveSucceeded           8207310C  825D19C0  823E05F8  823E0608  -
 *   RemoteLeaveFailed              82073120  825D19CC  823E0618  823E0628  823E9DB8
 *   RequestLeaveSucceeded          82073134  825D19D8  823E0638  823E0648  -
 *   RequestLeaveFailed             82073148  825D19E4  823E0658  823E0668  823E9D10
 *   AcceptLeaveRequestSucceeded    8207315C  825D19F0  823E0678  823E0688  -
 *   AcceptLeaveRequestFailed       82073170  825D19FC  823E0698  823E06A8  823E9E60
 *   SessionLeaveSucceeded          82073184  825D1A20  823E06B8  823E06C8  -
 *   SessionLeaveFailed             82073198  825D1A2C  823E06D8  823E06E8  -
 *   Leave                          820731AC  825D1A38  823E06F8  823E0708  -
 *   RemoteLeave                    820731C0  825D1A44  823E0718  823E0728  823EBF38
 *   LeaveRequest                   820731D4  825D1A50  823E0738  823E0748  823EBA30
 *   ArbGuestRegister               820733E4  825D1B28  823E1818  823E1828  -
 *   MigrateSession                 82073444  825D1ABC  823E1848  823E1858  823EBB00
 *   AcquireHostSucceeded           82073458  825D1AEC  823E1868  823E1878  823EA100
 *   AcquireHostFailed              8207346C  825D1AF8  823E1888  823E1898  823EA058
 *   MigrateAsGuestSucceeded        82073480  825D1B04  823E18A8  823E18B8  -
 *   MigrateAsGuestFailed           82073494  825D1B10  823E18C8  823E18D8  823EA1A8
 *   FindSessionCancel              820740C4  825D196C  823EE130  823EE140  -
 *   FindSessionSyslink             820740D8  825D18E8  823EE150  823EE160  -
 *   FindSessionOnline              820740EC  825D18F4  823EE1D0  823EE1E0  -
 *   JoinAccepted                   82074388  825D1864  823EFD48  823EFD58  -
 *   JoinDenied                     8207439C  825D1870  823EFD68  823EFD78  -
 *   LeaveAccepted                  82074440  825D1A08  823F1510  823F1520  -
 *   LeaveDenied                    82074454  825D1A14  823F1530  823F1540  -
 *   ReceivedConfig                 820744E4  825D1A98  823F2158  823F2168  -
 *   DoGuestMigrate                 82074540  825D1AC8  823F2588  823F2598  823F31A8
 *   SessionMigrateSucceeded        82074554  825D1AD4  823F25A8  823F25B8  -
 *   SessionMigrateFailed           82074568  825D1AE0  823F25C8  823F25D8  -
 *   ArbRegisterSucceeded           820746BC  825D1B34  823F3278  823F3288  823F3BD0
 *   ArbRegisterFailed              820746D0  825D1B40  823F3298  823F32A8  823F3B28
 */
#include "rage/network/sn_events.hpp"

#include <cstdlib>

namespace rage {

snEventTypeRegistry& GetEventTypes() {
    static snEventTypeRegistry s_registry;   // @ 0x8271A848
    return s_registry;
}

/** snEventTypeRegistry::AssignIds @ 0x823EF9A0 | size: 0x140. Only the first call does something. */
void snEventTypeRegistry::AssignIds() {
    snEventTypeRegistry& registry = GetEventTypes();
    if (registry.m_count != 0) {
        return;
    }
    int count = 0;
    for (const netMessageType* type = registry.m_pFirst; type != nullptr; type = type->m_next) {
        ++count;
    }
    if (registry.m_capacity == 0) {
        registry.m_capacity = static_cast<uint16_t>(count);
        registry.m_ppSorted = count != 0 ? new netMessageType*[count] : nullptr;
    }
    registry.m_count = static_cast<uint16_t>(count);
    if (count == 0) {
        return;
    }

    netMessageType** entry = registry.m_ppSorted;
    for (netMessageType* type = registry.m_pFirst; type != nullptr; type = type->m_next) {
        *entry++ = type;
    }
    std::qsort(registry.m_ppSorted, registry.m_count, sizeof(netMessageType*), CompareMessageTypes);

    for (int i = 0; i < registry.m_numberedCount; ++i) {
        registry.m_ppSorted[i]->m_id = static_cast<int32_t>(registry.m_firstId) + i;
    }
    registry.m_lastId = registry.m_firstId + static_cast<uint32_t>(registry.m_numberedCount) - 1;
}

} // namespace rage
