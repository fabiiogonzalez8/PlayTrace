// The few parts of libnx that PlayData.cpp uses, for playdata_test.cpp
#pragma once
#include <cstdint>
#include <cstddef>
typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32; typedef int64_t s64; typedef u32 Result;
#define R_SUCCEEDED(rc) ((rc) == 0)
#define R_FAILED(rc) ((rc) != 0)
#define ACC_USER_LIST_SIZE 8
struct AccountUid { u64 uid[2]; };
enum { PdmPlayEventType_Applet, PdmPlayEventType_Account };
enum { PdmAppletEventType_Launch, PdmAppletEventType_Exit, PdmAppletEventType_InFocus, PdmAppletEventType_OutOfFocus, PdmAppletEventType_OutOfFocus4, PdmAppletEventType_Exit5, PdmAppletEventType_Exit6 };
enum { PdmPlayLogPolicy_All };
struct PdmPlayEvent {
    struct { struct { u32 program_id[2]; u8 log_policy, event_type; } applet; struct { u32 uid[4]; u8 type; } account; } event_data;
    u8 play_event_type; u64 timestamp_user, timestamp_steady;
};
struct PdmPlayStatistics { u64 first_timestamp_user, last_timestamp_user, playtime; u32 total_launches; };
Result pdmqryQueryPlayEvent(s32, PdmPlayEvent *, s32, s32 *);
Result pdmqryQueryPlayStatisticsByApplicationIdAndUserAccountId(u64, AccountUid, bool, PdmPlayStatistics *);
Result accountListAllUsers(AccountUid *, s32, s32 *);
