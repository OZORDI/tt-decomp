/**
 * dat_parser.cpp — reads and writes named values in text files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "dat_parser.hpp"

#include <cstdio>
#include <cstring>

#include "asset_folders.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "rage/fiBinTokenizer.hpp"
#include "rage/fiStreamBuf.h"

/** Opens a file in one of the asset folders. @ 0x822E3040 */
extern "C" fiStreamBuf* fiStreamBuf_OpenAll(fiAssetManager* pManager, const char* pName, const char* pExtension,
                                            int unused, bool isReadOnly);
/** Makes a file in the first asset folder. @ 0x822E30B8 */
fiStreamBuf* fiAssetManager_Create(fiAssetManager* pManager, const char* pName, const char* pExtension);
/** Makes a file name. @ 0x822E2B50 */
void fiAssetManager_BuildPath(fiAssetManager* pManager, char* pOut, int outSize, const char* pName,
                              const char* pExtension, int root);

namespace rage {

namespace {

constexpr int kTokenSize = 0x40;

/** Starts the tokenizer at the present place of a stream. Expanded inline in the original. */
void StartTokenizer(fiAsciiTokenizer& tokenizer, const char* pFileName, fiStreamBuf* pStream) {
    tokenizer.m_pFileName = pFileName;
    tokenizer.m_lineNumber = 1;
    tokenizer.m_pStream = pStream;
    tokenizer.m_currentChar = ' ';
    tokenizer.m_lineState = fiAsciiTokenizer::kLineStart;
    tokenizer.m_pushbackCount = 0;
    tokenizer.m_aPushbackBuffer[0] = '\0';
    tokenizer.m_pAdditionalTokenDelimiters = nullptr;
}

/** Skips a block whose opening brace has been read. */
void SkipBlock(fiAsciiTokenizer& tokenizer) {
    char token[kTokenSize];
    int depth = 1;
    while (depth != 0) {
        tokenizer.GetToken(token, sizeof(token));
        if (std::strcmp(token, "{") == 0) {
            ++depth;
        } else if (std::strcmp(token, "}") == 0) {
            --depth;
        }
    }
}

}  // namespace

// ── datParserRecord ─────────────────────────────────────────────

/** datParserRecord::~datParserRecord @ 0x82177A68 | size: 0x68 (scalar deleting wrapper at 0x82177850) */
datParserRecord::~datParserRecord() {
    if (m_type == kParser) {
        delete static_cast<datParser*>(m_pValue);
        m_pValue = nullptr;
    }
}

void datParserRecord::Read(fiAsciiTokenizer& tokenizer) {
    if (m_type == kParser) {
        static_cast<datParser*>(m_pValue)->ReadBlock(tokenizer);
        return;
    }

    char* pValue = static_cast<char*>(m_pValue);
    for (int i = 0; i < m_count; ++i) {
        switch (m_type) {
            case kString:
                tokenizer.GetToken(pValue, m_stride);
                pValue += m_stride;
                break;
            case kBool:
                *reinterpret_cast<bool*>(pValue) = tokenizer.GetInt() != 0;
                pValue += sizeof(bool);
                break;
            case kChar:
            case kByte:
                *pValue = static_cast<char>(tokenizer.GetInt());
                pValue += sizeof(char);
                break;
            case kShort:
                *reinterpret_cast<std::int16_t*>(pValue) = static_cast<std::int16_t>(tokenizer.GetInt());
                pValue += sizeof(std::int16_t);
                break;
            case kInt:
                *reinterpret_cast<std::int32_t*>(pValue) = tokenizer.GetInt();
                pValue += sizeof(std::int32_t);
                break;
            case kFloat:
                *reinterpret_cast<float*>(pValue) = tokenizer.GetFloat();
                pValue += sizeof(float);
                break;
            case kVector2:
                tokenizer.GetVector2(reinterpret_cast<float*>(pValue));
                pValue += 2 * sizeof(float);
                break;
            case kVector3:
                tokenizer.GetVector3NoStage(reinterpret_cast<float*>(pValue));
                pValue += 4 * sizeof(float);
                break;
            case kVector4:
                tokenizer.GetVector4NoStage(reinterpret_cast<float*>(pValue));
                pValue += 4 * sizeof(float);
                break;
            default:
                return;
        }
    }
}

void datParserRecord::Write(fiAsciiTokenizer& tokenizer, int unused) const {
    if (m_type == kParser) {
        static_cast<const datParser*>(m_pValue)->WriteBlock(tokenizer, unused);
        return;
    }
    if (m_type < kString || m_type > kParser) {
        return;
    }

    const char* pValue = static_cast<const char*>(m_pValue);
    for (int i = 0; i < m_count; ++i) {
        switch (m_type) {
            case kString:
                tokenizer.WriteStringPadded(pValue, 1);
                pValue += m_stride;
                break;
            case kBool:
            case kByte:
                tokenizer.WriteInt(*reinterpret_cast<const std::uint8_t*>(pValue));
                pValue += sizeof(std::uint8_t);
                break;
            case kChar:
                tokenizer.m_lineState = fiAsciiTokenizer::kMidLine;
                fiStreamBuf_WriteByte(tokenizer.m_pStream, *reinterpret_cast<const std::uint8_t*>(pValue));
                pValue += sizeof(char);
                break;
            case kShort:
                tokenizer.WriteInt(*reinterpret_cast<const std::int16_t*>(pValue));
                pValue += sizeof(std::int16_t);
                break;
            case kInt:
                tokenizer.WriteInt(*reinterpret_cast<const std::int32_t*>(pValue));
                pValue += sizeof(std::int32_t);
                break;
            case kFloat:
                tokenizer.WriteFloat(*reinterpret_cast<const float*>(pValue));
                pValue += sizeof(float);
                break;
            case kVector2:
                tokenizer.WriteVector2(reinterpret_cast<const float*>(pValue));
                pValue += 2 * sizeof(float);
                break;
            case kVector3:
                tokenizer.WriteVector3(reinterpret_cast<const float*>(pValue));
                pValue += 4 * sizeof(float);
                break;
            case kVector4:
                tokenizer.WriteVector4(reinterpret_cast<const float*>(pValue));
                pValue += 4 * sizeof(float);
                break;
        }
    }
    tokenizer.WriteString("\n");
}

// ── datParser ───────────────────────────────────────────────────

/** datParser::datParser @ 0x821778A0 | size: 0xAC */
datParser::datParser(const char* pName) {
    std::snprintf(m_name, sizeof(m_name), "%s", pName);
}

/** datParser::~datParser @ 0x821779A0 | size: 0xC4 (scalar deleting wrapper at 0x82177950) */
datParser::~datParser() {
    datParserRecord* pRecord = m_pFirstRecord;
    while (pRecord != nullptr) {
        datParserRecord* const pNext = pRecord->m_pNext;
        if (pRecord < m_records || pRecord >= m_records + kPooledRecordCount) {
            delete pRecord;
        }
        pRecord = pNext;
    }
    // The pooled records are destroyed after this, last one first.
}

/** datParser::AddParser @ 0x82177AD0 | size: 0x8C */
datParser* datParser::AddParser(const char* pName) {
    datParser* const pParser = new datParser(pName);
    pParser->m_indent = m_indent + 2;
    AddValue(datParserRecord::kParser, pName, pParser);
    return pParser;
}

/** datParser::AddValue @ 0x82177B60 | size: 0x124 */
void datParser::AddValue(std::int32_t type, const char* pName, void* pValue, int /*count*/, int /*unused*/) {
    datParserRecord* const pRecord =
        m_pooledRecordCount < kPooledRecordCount ? &m_records[m_pooledRecordCount++] : new datParserRecord;

    int length = 0;
    while (length < datParserRecord::kNameSize - 1 && *pName != '\0') {
        const char c = *pName++;
        if (c != ' ') {
            pRecord->m_name[length++] = c;
        }
    }
    pRecord->m_name[length] = '\0';
    pRecord->m_pValue = pValue;
    pRecord->m_type = type;
    pRecord->m_count = 1;
    pRecord->m_pOnRead = nullptr;

    datParserRecord** ppLink = &m_pFirstRecord;
    while (*ppLink != nullptr) {
        ppLink = &(*ppLink)->m_pNext;
    }
    *ppLink = pRecord;
    ++m_recordCount;
}

datParserRecord* datParser::FindRecord(const char* pName) const {
    datParserRecord* pRecord = m_pFirstRecord;
    while (pRecord != nullptr && std::strcmp(pName, pRecord->m_name) != 0) {
        pRecord = pRecord->m_pNext;
    }
    return pRecord;
}

/** datParser::Read @ 0x82177C88 | size: 0x60 */
bool datParser::Read(fiAsciiTokenizer& tokenizer) {
    tokenizer.GetToken(m_name, sizeof(m_name));
    ReadBlock(tokenizer);
    return true;
}

/**
 * datParser::ReadBlock @ 0x82177F18 | size: 0x444
 *
 * Values that have no record are skipped. The original compares names through the
 * function pointer at 0x825C89E0, which is strcmp.
 */
void datParser::ReadBlock(fiAsciiTokenizer& tokenizer) {
    char token[kTokenSize];
    for (;;) {
        tokenizer.GetToken(token, sizeof(token));
        if (token[0] == '\0' || std::strcmp(token, "}") == 0) {
            return;
        }
        if (std::strcmp(token, "{") == 0) {
            continue;
        }

        if (datParserRecord* const pRecord = FindRecord(token)) {
            pRecord->Read(tokenizer);
            if (pRecord->m_pOnRead != nullptr) {
                pRecord->m_pOnRead->Invoke(nullptr);
            }
            continue;
        }

        tokenizer.GetToken(token, sizeof(token));
        if (std::strcmp(token, "{") == 0) {
            SkipBlock(tokenizer);
        } else {
            tokenizer.SkipLine();
        }
    }
}

/** datParser::WriteBlock @ 0x82178360 | size: 0x4B4 */
void datParser::WriteBlock(fiAsciiTokenizer& tokenizer, int unused) const {
    tokenizer.WriteStringPadded("{\n", 0);
    for (const datParserRecord* pRecord = m_pFirstRecord; pRecord != nullptr; pRecord = pRecord->m_pNext) {
        for (int i = 0; i < m_indent; ++i) {
            tokenizer.WriteString(" ");
        }
        tokenizer.WriteString("  ");
        tokenizer.WriteStringPadded(pRecord->m_name, 0);
        tokenizer.WriteString(" ");
        pRecord->Write(tokenizer, unused);
    }
    for (int i = 0; i < m_indent; ++i) {
        tokenizer.WriteString(" ");
    }
    tokenizer.WriteStringPadded("}\n", 0);
}

/** datParser::Load @ 0x82177CE8 | size: 0xA0 */
bool datParser::Load(const char* pFileName, const char* pExtension) {
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pFileName, pExtension, 0, true);
    if (pStream == nullptr) {
        return false;
    }
    fiTokenizerPair tokenizers;
    Read(*tokenizers.Start(pFileName, pStream));
    fiStreamBuf_Close(pStream);
    return true;
}

/** datParser::Write @ 0x82177D88 | size: 0x108 */
bool datParser::Write(fiStreamBuf* pStream, const char* pFileName, int unused) {
    fiAsciiTokenizer tokenizer;
    StartTokenizer(tokenizer, pFileName, pStream);
    tokenizer.WriteStringPadded("type: a", 0);
    tokenizer.WriteString("\n");
    tokenizer.WriteStringPadded(m_name, 0);
    tokenizer.WriteString(" ");
    WriteBlock(tokenizer, unused);
    return true;
}

/** datParser::Save @ 0x82177E90 | size: 0x88 */
bool datParser::Save(const char* pFileName, const char* pExtension, bool /*unused*/) {
    fiStreamBuf* const pStream = fiAssetManager_Create(&g_assetManager, pFileName, pExtension);
    if (pStream == nullptr) {
        char path[0x100];   // for a message that is not in the shipped game
        fiAssetManager_BuildPath(&g_assetManager, path, sizeof(path), pFileName, pExtension, 0);
        return false;
    }
    Write(pStream, pFileName, 0);
    fiStreamBuf_Close(pStream);
    return true;
}

} // namespace rage

extern "C" void RegisterTuningField(void* pParser, int type, const char* pName, void* pValue, int count, int unused) {
    static_cast<rage::datParser*>(pParser)->AddValue(type, pName, pValue, count, unused);
}
