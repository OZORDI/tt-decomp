/**
 * message_names.hpp - names and argument formats of the game messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** Group of a message: the bits of its id from 11 up. */
enum MessageGroup {
    kMsgBall = 0,
    kMsgGame = 1,
    kMsgPlyr = 2,
    kMsgAudio = 3,
    kMsgUI = 4,
    kMsgCS = 5,
    kMsgCrowd = 6,
    kMsgNet = 7,
    kMsgIntensity = 8,
    kMsgInline = 9,
    kMsgTraining = 10,
    kMsgFace = 11,
    kMessageGroupCount = 12,
};

/** Id of the first message of a group; 0 is no message. */
constexpr int FirstMessageId(int group) { return group * 0x800 + 1; }

/** The name of a message without its group, for the log. "UNKNOWN_MESSAGE" if there is no such group. */
const char* GetMessageName(uint16_t id);

/** Id of the message that a data file calls "msgGroup::Name", or 0. */
uint16_t GetMessageIdFromName(const char* messageName);

// For each group: the name and the format of a message, whether an id belongs
// to the group (which also complains about a wrong format), and the id for a
// name without the group, or 0.

const char* GetMsgBallName(uint16_t id);
const char* GetMsgBallFormat(uint16_t id);
bool CheckMsgBallFormat(uint16_t id, const char* format);
uint16_t FindMsgBall(const char* name);

const char* GetMsgGameName(uint16_t id);
const char* GetMsgGameFormat(uint16_t id);
bool CheckMsgGameFormat(uint16_t id, const char* format);
uint16_t FindMsgGame(const char* name);

const char* GetMsgPlyrName(uint16_t id);
const char* GetMsgPlyrFormat(uint16_t id);
bool CheckMsgPlyrFormat(uint16_t id, const char* format);
uint16_t FindMsgPlyr(const char* name);

const char* GetMsgAudioName(uint16_t id);
const char* GetMsgAudioFormat(uint16_t id);
bool CheckMsgAudioFormat(uint16_t id, const char* format);
uint16_t FindMsgAudio(const char* name);

const char* GetMsgUIName(uint16_t id);
const char* GetMsgUIFormat(uint16_t id);
bool CheckMsgUIFormat(uint16_t id, const char* format);
uint16_t FindMsgUI(const char* name);

const char* GetMsgCSName(uint16_t id);
const char* GetMsgCSFormat(uint16_t id);
bool CheckMsgCSFormat(uint16_t id, const char* format);
uint16_t FindMsgCS(const char* name);

const char* GetMsgCrowdName(uint16_t id);
const char* GetMsgCrowdFormat(uint16_t id);
bool CheckMsgCrowdFormat(uint16_t id, const char* format);
uint16_t FindMsgCrowd(const char* name);

const char* GetMsgNetName(uint16_t id);
const char* GetMsgNetFormat(uint16_t id);
bool CheckMsgNetFormat(uint16_t id, const char* format);
uint16_t FindMsgNet(const char* name);

const char* GetMsgIntensityName(uint16_t id);
const char* GetMsgIntensityFormat(uint16_t id);
bool CheckMsgIntensityFormat(uint16_t id, const char* format);
uint16_t FindMsgIntensity(const char* name);

const char* GetMsgInlineName(uint16_t id);
const char* GetMsgInlineFormat(uint16_t id);
bool CheckMsgInlineFormat(uint16_t id, const char* format);
uint16_t FindMsgInline(const char* name);

const char* GetMsgTrainingName(uint16_t id);
const char* GetMsgTrainingFormat(uint16_t id);
bool CheckMsgTrainingFormat(uint16_t id, const char* format);
uint16_t FindMsgTraining(const char* name);

const char* GetMsgFaceName(uint16_t id);
const char* GetMsgFaceFormat(uint16_t id);
bool CheckMsgFaceFormat(uint16_t id, const char* format);
uint16_t FindMsgFace(const char* name);
