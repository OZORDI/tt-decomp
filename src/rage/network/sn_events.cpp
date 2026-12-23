/**
 * sn_events.cpp — types of the events of the sessions
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Addresses of the vtable, of the type and of GetType(); GetName() follows after 0x10 bytes. The
 * names begin with "Evt". The destructor of an event is 0x823DD6E8; those of Join and
 * FindSessionSyslink (0x823EE170), RemoteJoin and JoinRequest (0x823E7EE8) and JoinReply,
 * JoinAccepted and JoinDenied (0x823F0F20) also destroy the data of the gamer. The functions that
 * link the types are 0x40 bytes long and start at 0x82581968.
 *
 *   HostChangePresenceSucceeded    8207288C  825D18AC  823DD508
 *   ChangePresenceSucceeded        820728A0  825D18B8  823DD528
 *   ChangePresenceFailed           820728B4  825D18C4  823DD548
 *   MigrateSucceeded               820728C8  825D18D0  823DD568
 *   MigrateFailed                  820728DC  825D18DC  823DD588
 *   Start                          820728F0  825D1900  823DD5A8
 *   StartSucceeded                 82072904  825D190C  823DD5C8
 *   StartFailed                    82072918  825D1918  823DD5E8
 *   End                            8207292C  825D1924  823DD608
 *   EndSucceeded                   82072940  825D1930  823DD628
 *   EndFailed                      82072954  825D193C  823DD648
 *   Destroy                        82072968  825D1948  823DD668
 *   DestroySucceeded               8207297C  825D1954  823DD688
 *   DestroyFailed                  82072990  825D1960  823DD6A8
 *   HostCreate                     820729A4  825D187C  823DD6C8
 *   GuestCreate                    820729B8  825D1888  823DD730
 *   OfflineCreate                  (none)    825D1894  (none: never created)
 *   ChangePresence                 820729CC  825D18A0  823DD750
 *   KillConnection                 820729E0  -         -
 *   DroppedConnection              820729F4  825D1978  823DD8A0
 *   ClosedConnection               82072A08  825D1984  823DD8C0
 *   CreateFailed                   82072A28  825D1A68  823DD928
 *   GuestCreateSucceeded           82072A3C  825D1A74  823DD948
 *   RequestConfigFailed            82072A50  825D1A80  823DD968
 *   ApplyConfigFailed              82072A64  825D1A8C  823DD988
 *   StartInProgressSession         82072A78  825D1AA4  823DD9A8
 *   StartSessionFailed             82072A8C  825D1AB0  823DD9C8
 *   CreateSucceeded                82072AA0  825D1A5C  823DD9E8
 *   JoinSucceeded                  82072CF4  825D17A4  823DED68
 *   JoinFailed                     82072D08  825D17B0  823DED88
 *   LocalJoinSucceeded             82072D1C  825D17BC  823DEDA8
 *   LocalJoinFailed                82072D30  825D17C8  823DEDC8
 *   RemoteJoinSucceeded            82072D44  825D17D4  823DEDE8
 *   RemoteJoinFailed               82072D58  825D17E0  823DEE08
 *   RequestJoinSucceeded           82072D6C  825D17EC  823DEE28
 *   RequestJoinFailed              82072D80  825D17F8  823DEE48
 *   AcceptJoinRequestSucceeded     82072D94  825D1804  823DEE68
 *   AcceptJoinRequestFailed        82072DA8  825D1810  823DEE88
 *   SessionJoinSucceeded           82072DBC  825D181C  823DEEA8
 *   SessionJoinFailed              82072DD0  825D1828  823DEEC8
 *   Join                           82072DE4  825D1834  823DEEE8
 *   RemoteJoin                     82072DF8  825D1840  823DEF08
 *   JoinRequest                    82072E0C  825D184C  823DEF28
 *   JoinReply                      82072E20  825D1858  823DEF48
 *   LeaveSucceeded                 820730BC  825D1990  823E0578
 *   LeaveFailed                    820730D0  825D199C  823E0598
 *   LocalLeaveSucceeded            820730E4  825D19A8  823E05B8
 *   LocalLeaveFailed               820730F8  825D19B4  823E05D8
 *   RemoteLeaveSucceeded           8207310C  825D19C0  823E05F8
 *   RemoteLeaveFailed              82073120  825D19CC  823E0618
 *   RequestLeaveSucceeded          82073134  825D19D8  823E0638
 *   RequestLeaveFailed             82073148  825D19E4  823E0658
 *   AcceptLeaveRequestSucceeded    8207315C  825D19F0  823E0678
 *   AcceptLeaveRequestFailed       82073170  825D19FC  823E0698
 *   SessionLeaveSucceeded          82073184  825D1A20  823E06B8
 *   SessionLeaveFailed             82073198  825D1A2C  823E06D8
 *   Leave                          820731AC  825D1A38  823E06F8
 *   RemoteLeave                    820731C0  825D1A44  823E0718
 *   LeaveRequest                   820731D4  825D1A50  823E0738
 *   ArbGuestRegister               820733E4  825D1B28  823E1818
 *   MigrateSession                 82073444  825D1ABC  823E1848
 *   AcquireHostSucceeded           82073458  825D1AEC  823E1868
 *   AcquireHostFailed              8207346C  825D1AF8  823E1888
 *   MigrateAsGuestSucceeded        82073480  825D1B04  823E18A8
 *   MigrateAsGuestFailed           82073494  825D1B10  823E18C8
 *   FindSessionCancel              820740C4  825D196C  823EE130
 *   FindSessionSyslink             820740D8  825D18E8  823EE150
 *   FindSessionOnline              820740EC  825D18F4  823EE1D0
 *   JoinAccepted                   82074388  825D1864  823EFD48
 *   JoinDenied                     8207439C  825D1870  823EFD68
 *   LeaveAccepted                  82074440  825D1A08  823F1510
 *   LeaveDenied                    82074454  825D1A14  823F1530
 *   ReceivedConfig                 820744E4  825D1A98  823F2158
 *   DoGuestMigrate                 82074540  825D1AC8  823F2588
 *   SessionMigrateSucceeded        82074554  825D1AD4  823F25A8
 *   SessionMigrateFailed           82074568  825D1AE0  823F25C8
 *   ArbRegisterSucceeded           820746BC  825D1B34  823F3278
 *   ArbRegisterFailed              820746D0  825D1B40  823F3298
 */
#include "rage/network/sn_events.hpp"

namespace rage {

netMessageTypeRegistry& GetEventTypes() {
    static netMessageTypeRegistry s_registry;   // @ 0x8271A848
    return s_registry;
}

} // namespace rage
