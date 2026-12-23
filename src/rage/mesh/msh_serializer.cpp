/**
 * msh_serializer.cpp — reading and writing of meshes: structure, numbers and texts
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/mesh/msh_serializer.hpp"

#include <cstring>

/** mshSerializer::Label @ 0x82132990 | size: 0xB0 (was FieldStream_FieldName) */
void mshSerializer::Label(const char* pName) {
    if (m_bWriting) {
        m_tokenizer.WriteIndent();
        if (pName != nullptr) {
            m_tokenizer.WriteString(pName);
            m_tokenizer.WriteString(" ");
        }
    } else if (pName != nullptr) {
        m_tokenizer.SkipToken(pName);
    }
}

/** mshSerializer::Separator @ 0x82132BA0 | size: 0x74 */
void mshSerializer::Separator(const char* pText) {
    if (m_bWriting) {
        m_tokenizer.WriteString(pText);
        m_tokenizer.WriteString(" ");
    } else {
        m_tokenizer.SkipToken(pText);
    }
}

/** mshSerializer::BeginBlock @ 0x82132A40 | size: 0xA8 (was FieldStream_BeginBlock) */
void mshSerializer::BeginBlock() {
    if (m_bWriting) {
        m_tokenizer.WriteIndent();
        m_tokenizer.WriteString("{");
        m_tokenizer.WriteNewLine();
        m_tokenizer.SetIndentDepth(1);
    } else {
        m_tokenizer.SkipToken("{");
    }
}

/** mshSerializer::EndBlock @ 0x82132AE8 | size: 0xB8 */
void mshSerializer::EndBlock() {
    if (m_bWriting) {
        m_tokenizer.SetIndentDepth(-1);
        m_tokenizer.WriteIndent();
        m_tokenizer.WriteString("}");
        m_tokenizer.WriteNewLine();
    } else {
        m_tokenizer.SkipToken("}");
    }
}

/** mshSerializer::Value(uint8_t&) @ 0x82132C90 | size: 0x74 */
void mshSerializer::Value(uint8_t& value) {
    if (m_bWriting) {
        m_tokenizer.WriteByte(value);
    } else {
        value = static_cast<uint8_t>(m_tokenizer.GetByte());
    }
}

/** mshSerializer::Value(uint16_t&) @ 0x8212BF40 | size: 0x74 (was FieldStream_Uint16) */
void mshSerializer::Value(uint16_t& value) {
    if (m_bWriting) {
        m_tokenizer.WriteShort(value);
    } else {
        value = static_cast<uint16_t>(m_tokenizer.GetShort());
    }
}

/** mshSerializer::Value(int32_t&) @ 0x82132C18 | size: 0x74 (was FieldStream_Int) */
void mshSerializer::Value(int32_t& value) {
    if (m_bWriting) {
        m_tokenizer.WriteInt(value);
    } else {
        value = m_tokenizer.GetInt();
    }
}

/** mshSerializer::Value(float&) @ 0x82132D08 | size: 0x74 */
void mshSerializer::Value(float& value) {
    if (m_bWriting) {
        m_tokenizer.WriteFloat(value);
    } else {
        value = m_tokenizer.GetFloat();
    }
}

/**
 * mshSerializer::Value(ConstString&) @ 0x82132F60 | size: 0x160
 *
 * A text is in quotes in a text file. In a binary file its length comes first, which includes the end mark. The length
 * is not checked against the size of the buffer.
 */
void mshSerializer::Value(ConstString& value) {
    if (m_bWriting) {
        if (m_tokenizer.IsBinary()) {
            m_tokenizer.WriteShort(static_cast<int>(strlen(value.m_pText)) + 1);
            m_tokenizer.WriteStringPadded(value.m_pText, 0);
        } else {
            m_tokenizer.Print("\"%s\" ", value.m_pText);
        }
        return;
    }

    char text[256];
    if (m_tokenizer.IsBinary()) {
        const int length = m_tokenizer.GetShort();
        for (int i = 0; i < length; ++i) {
            text[i] = static_cast<char>(m_tokenizer.GetByte());
        }
    } else {
        m_tokenizer.GetToken(text, sizeof(text));
    }
    value = text;
}

/** mshSerializer::Vector2 @ 0x82132D80 | size: 0x88 (was FieldStream_Vector2) */
void mshSerializer::Vector2(float* pValue) {
    if (m_bWriting) {
        m_tokenizer.WriteFloat(pValue[0]);
        m_tokenizer.WriteFloat(pValue[1]);
    } else {
        m_tokenizer.GetVector2(pValue);
    }
}

/** mshSerializer::Vector3 @ 0x82132E08 | size: 0xA0 */
void mshSerializer::Vector3(float* pValue) {
    if (m_bWriting) {
        m_tokenizer.WriteFloat(pValue[0]);
        m_tokenizer.WriteFloat(pValue[1]);
        m_tokenizer.WriteFloat(pValue[2]);
    } else {
        m_tokenizer.GetVector3NoStage(pValue);
    }
}

/** mshSerializer::Vector4 @ 0x82132EA8 | size: 0xB4 */
void mshSerializer::Vector4(float* pValue) {
    if (m_bWriting) {
        m_tokenizer.WriteFloat(pValue[0]);
        m_tokenizer.WriteFloat(pValue[1]);
        m_tokenizer.WriteFloat(pValue[2]);
        m_tokenizer.WriteFloat(pValue[3]);
    } else {
        m_tokenizer.GetVector4NoStage(pValue);
    }
}

namespace {

constexpr float kUnitScale = 256.0f;    // @ 0x8202D9E0; the reader has the reciprocal, at 0x820290EC

int PackUnit(float value) {
    if (value < -1.0f) {
        value = -1.0f;
    } else if (value > 1.0f) {
        value = 1.0f;
    }
    return static_cast<int>(value * kUnitScale) & 0x3FF;
}

/** Ten bits with a sign; `shift` moves them to the top. */
float UnpackUnit(int32_t packed, int shift) {
    return static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(packed) << shift) >> 22) * (1.0f / kUnitScale);
}

} // namespace

/** mshSerializer::UnitVector @ 0x82130998 | size: 0x1D0 */
void mshSerializer::UnitVector(float* pValue, bool /*unused*/) {
    if (!m_tokenizer.IsBinary()) {
        Vector3(pValue);
        return;
    }
    int32_t packed;
    if (m_bWriting) {
        packed = PackUnit(pValue[0]) << 20 | PackUnit(pValue[1]) << 10 | PackUnit(pValue[2]);
        Value(packed);
    } else {
        Value(packed);
        pValue[0] = UnpackUnit(packed, 2);
        pValue[1] = UnpackUnit(packed, 12);
        pValue[2] = UnpackUnit(packed, 22);
    }
}
