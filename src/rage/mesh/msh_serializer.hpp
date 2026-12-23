/**
 * msh_serializer.hpp — reading and writing of meshes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/const_string.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/mesh/msh_mesh.hpp"

/** Passes each field of a mesh to a file, or takes it from there. The file is text or binary. 8 bytes. */
class mshSerializer {
public:
    mshSerializer(rage::fiAsciiTokenizer& tokenizer, bool isWriting) : m_tokenizer(tokenizer), m_bWriting(isWriting) {}

    // Structure of a text file. A null label is not written.
    void Label(const char* pName);        // @ 0x82132990
    void Separator(const char* pText);    // @ 0x82132BA0
    void BeginBlock();                    // @ 0x82132A40
    void EndBlock();                      // @ 0x82132AE8
    void EndLine() {
        if (m_bWriting) {
            m_tokenizer.WriteNewLine();
        }
    }

    void Value(uint8_t& value);        // @ 0x82132C90
    void Value(uint16_t& value);       // @ 0x8212BF40
    void Value(int32_t& value);        // @ 0x82132C18
    void Value(float& value);          // @ 0x82132D08
    void Value(ConstString& value);    // @ 0x82132F60
    void Vector2(float* pValue);       // @ 0x82132D80
    void Vector3(float* pValue);       // @ 0x82132E08
    void Vector4(float* pValue);       // @ 0x82132EA8
    /** A vector with coordinates from -1 to 1: 10 bits for each in a binary file. The last parameter is not used. */
    void UnitVector(float* pValue, bool unused);    // @ 0x82130998

    void Value(mshVector3& value) { Vector3(&value.x); }
    void Value(grcVector4& value) { Vector4(&value.x); }
    void Value(grcVector2& value) { Vector2(&value.x); }
    template <class T>
    void Value(T& value) { value.Serialize(*this); }

    /** The number of elements and the elements, each on its own line. */
    template <class T>
    void Array(mshArray<T>& array);
    /** The same for numbers: up to 14 are on one line, more are in lines of 15. */
    template <class T>
    void NumberArray(mshArray<T>& array);

    rage::fiAsciiTokenizer& m_tokenizer;    // +0x00
    bool                    m_bWriting;     // +0x04

private:
    template <class T>
    void ReadArray(mshArray<T>& array);
};

template <class T>
inline void mshSerializer::ReadArray(mshArray<T>& array) {
    int count = m_tokenizer.GetInt();
    array.Init(count);
    if (count == 0) {
        return;
    }
    m_tokenizer.SkipToken("{");
    do {
        --count;
        Value(array.Append());
    } while (count != 0);
    m_tokenizer.SkipToken("}");
}

/**
 * The original has a copy for each type of element: mshPosSkin 8212E240, positions 8212E498, tangents 8212E698,
 * colours 8212E900, texture coordinates 8212EB48, adjacencies 8212ED90, old materials 8212EFE8, old primitives
 * 8212DD90, mshMaterial 8212F1F0, mshPrimitive 82132388, vertices 82132590 and channels 82132790.
 */
template <class T>
inline void mshSerializer::Array(mshArray<T>& array) {
    if (!m_bWriting) {
        ReadArray(array);
        return;
    }
    m_tokenizer.WriteInt(array.m_count);
    if (array.m_count == 0) {
        return;
    }
    m_tokenizer.WriteString("{ ");
    m_tokenizer.WriteNewLine();
    m_tokenizer.SetIndentDepth(1);
    for (int i = 0; i < array.m_count; ++i) {
        m_tokenizer.WriteIndent();
        Value(array[i]);
        m_tokenizer.WriteNewLine();
    }
    m_tokenizer.SetIndentDepth(-1);
    m_tokenizer.WriteIndent();
    m_tokenizer.WriteString("}");
    m_tokenizer.WriteNewLine();
}

/** Copies for uint16_t 8212DF98 and int32_t 82134038. */
template <class T>
inline void mshSerializer::NumberArray(mshArray<T>& array) {
    constexpr int kLineLength = 15;
    if (!m_bWriting) {
        ReadArray(array);
        return;
    }
    m_tokenizer.WriteInt(array.m_count);
    if (array.m_count == 0) {
        return;
    }
    m_tokenizer.WriteString("{ ");
    if (array.m_count >= kLineLength) {
        m_tokenizer.SetIndentDepth(1);
        m_tokenizer.WriteNewLine();
        m_tokenizer.WriteIndent();
    }
    for (int i = 0; i < array.m_count; ++i) {
        Value(array[i]);
        if (array.m_count >= kLineLength && i % kLineLength == kLineLength - 1) {
            m_tokenizer.WriteNewLine();
            m_tokenizer.WriteIndent();
        }
    }
    if (array.m_count >= kLineLength) {
        m_tokenizer.SetIndentDepth(-1);
        m_tokenizer.WriteNewLine();
        m_tokenizer.WriteIndent();
    }
    m_tokenizer.WriteString("}");
}
