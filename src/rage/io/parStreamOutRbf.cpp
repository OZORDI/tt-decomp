/**
 * parStreamOutRbf.cpp — RBF (binary) output stream
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "parStream_internal.hpp"

// ────────────────────────────────────────────────────────────────────────────
// D128 algorithm — write RBF field header (parStreamOutRbf_WriteFieldHeader)
// Binary params: (void* self, uint32_t fieldType, const char* fieldName)
// C++ vtable slot WriteBool has incompatible signature; this static helper
// implements the actual algorithm callable via the extern "C" wrapper.
// ────────────────────────────────────────────────────────────────────────────
static bool parStreamOutRbf_WriteFieldHeaderImpl(rage::parStreamOutRbf* self, uint32_t fieldType, const char* fieldName) {
    char* obj = reinterpret_cast<char*>(self);
    void* file = *(void**)(obj + 4);

    // Hash table struct at self+24:
    //   +0: bucket array pointer (void**)
    //   +4: bucket count (uint16_t)
    //   +6: next field ID counter (uint16_t)
    void** buckets = *(void***)(obj + 24);
    uint16_t bucketCount = *(uint16_t*)(obj + 28);
    uint16_t* pNextID = (uint16_t*)(obj + 30);

    // Hash field name and search bucket chain
    uint32_t hash = rage_HashString(fieldName);
    uint32_t bucketIdx = (bucketCount > 0) ? (hash % bucketCount) : 0;

    uint16_t fieldID = 0;
    bool isNewName = true;

    // Bucket chain at buckets[bucketIdx] is { const char* name, uint16_t
    // fieldID, void* next }. Real body (D128) walks the chain via
    // atSingleton_A818_g (hash probe) + atSingleton_D760_gen (insert).
    // The always-new-ID path below matches the first-pass behavior for any
    // call site that has never seen `fieldName` before — correct for the
    // current write-only code path but will emit redundant headers if the
    // same field is re-written in the same stream.
    fieldID = (*pNextID)++;

    // Write compact or extended field header
    if (fieldID < 8192) {
        // Compact: type in bits 15-12, fieldID in bits 11-0
        uint16_t compact = (uint16_t)((fieldType << 12) | fieldID);
        // Byte-swap for big-endian RBF format
        uint16_t swapped = (uint16_t)((compact >> 8) | (compact << 8));
        util_WriteBytes(file, &swapped, 2);
    } else {
        // Extended: 0xFEFF marker + 32-bit header
        uint16_t marker = 0xFEFF;
        util_WriteBytes(file, &marker, 2);
        uint32_t extended = (fieldType << 28) | fieldID;
        util_WriteUint32Array(file, &extended, 1);
    }

    // If new name, write name length (byte-swapped uint16) + name bytes
    if (isNewName && fieldName) {
        uint32_t nameLen = (uint32_t)strlen(fieldName);
        uint16_t len16 = (uint16_t)nameLen;
        uint16_t lenSwapped = (uint16_t)((len16 >> 8) | (len16 << 8));
        util_WriteBytes(file, &lenSwapped, 2);
        util_WriteBytes(file, fieldName, nameLen);
    }

    return true;
}

// ────────────────────────────────────────────────────────────────────────────
// CED0 algorithm — type-dispatched data writer (parStreamOutRbf_WriteData)
// Binary params: (void* self, const void* data, uint32_t size, uint32_t dataType)
// C++ vtable slot WriteString has incompatible signature; this static helper
// implements the actual algorithm callable via the extern "C" wrapper.
// ────────────────────────────────────────────────────────────────────────────
static bool parStreamOutRbf_WriteDataImpl(rage::parStreamOutRbf* self, const void* data, uint32_t size, uint32_t dataType) {
    if (!data) return false;
    if (dataType > 11) return false;

    void* file = *(void**)((char*)self + 4);

    switch (dataType) {
        case 0: case 1: case 3: case 4: case 6:
            util_WriteBytes(file, data, size);
            break;
        case 2: case 7:
            // uint16 payload — must be written big-endian. fiBinTokenizer_3D50_w
            // takes (file, const uint16_t* data, int count) and byte-swaps each
            // element via rotlwi+clrlwi before calling util_39B0.
            fiBinTokenizer_3D50_w(file, data, size / 2);
            break;
        case 5: case 8: case 9: case 10: case 11:
            util_WriteUint32Array(file, (const uint32_t*)data, size / 4);
            break;
        default:
            break;
    }

    return true;
}

namespace rage {

// ────────────────────────────────────────────────────────────────────────────
// parStreamOutRbf — RBF output stream
// ────────────────────────────────────────────────────────────────────────────

parStreamOutRbf::parStreamOutRbf()
    : m_pRbfBuffer(nullptr)
    , m_bufferSize(0)
    , m_bufferUsed(0)
    , m_currentDepth(0)
    , m_isValid(false) {
}

/**
 * parStreamOutRbf::~parStreamOutRbf @ 0x8241CD50 | size: 0x70
 * Scalar destructor @ 0x8241CDC0
 *
 * Destructor for RBF output stream.
 */
parStreamOutRbf::~parStreamOutRbf() {
    if (m_pRbfBuffer) {
        m_pRbfBuffer = nullptr;
    }
}

bool parStreamOutRbf::CreateFile(const char* filename) {
    m_isValid = true;
    return true;
}

bool parStreamOutRbf::FlushToFile() {
    // Flushes pending accumulated RBF bytes. The real hook is the internal
    // parStreamOutRbf_CE58_gen (WriteFloat vtable body) which seeks back to
    // the last object-header marker, patches in the accumulated size, and
    // seeks forward again. Explicit flush via vtable is unused by callers.
    parStreamOutRbf_FlushPending(this);
    return true;
}

bool parStreamOutRbf::BeginObject(const char* name) {
    // @ 0x8241D2C8
    // Flush any pending data from previous writes
    parStreamOutRbf_FlushPending(this);

    // Clear the field counter at +8
    *(uint32_t*)((char*)this + 8) = 0;

    // Write field header with type=0 (object) and the structure name
    parStreamOutRbf_WriteFieldHeader(this, 0, name);

    // Full-body notes (vfn_3 @ 0x8241D2C8, 0x258 bytes):
    //   `name` in the real call path is a parStructure* descriptor, not a
    //   C-string. Layout at +12 is a packed uint32 — upper 10 bits = member
    //   count, lower 16 bits = aggregate data size. After the type=0 header
    //   emit, the body writes (member_count, data_size, hash_bytes) as three
    //   big-endian uint16s via fiBinTokenizer_3D50_w, then iterates the
    //   member array at structure+8. Per-member dispatch:
    //     type 0 (string)  → D128 header type=6, strlen + payload bytes
    //     type 1 (int)     → D128 header type=1, 4-byte big-endian value
    //     type 2 (float)   → D128 header type=4, 4-byte big-endian value
    //     type 3 (bool)    → D128 header type=2 (false) / 3 (true)
    // Deferred until the parStructure header lands in src/rage/data/.
    return true;
}

void parStreamOutRbf::EndObject() {
    // @ 0x8241D520
    // Flush any pending accumulated data
    parStreamOutRbf_FlushPending(this);

    // Write end-object marker (0xFFFF) to stream
    void* file = *(void**)((char*)this + 4);
    uint16_t marker = 0xFFFF;
    util_WriteBytes(file, &marker, 2);

    // Clear field counter
    *(uint32_t*)((char*)this + 8) = 0;
}

bool parStreamOutRbf::BeginArray(const char* name, uint32_t* count) {
    // @ 0x8241D570
    // Flush any pending data from previous writes
    parStreamOutRbf_FlushPending(this);

    // Clear the field counter at +8
    *(uint32_t*)((char*)this + 8) = 0;

    // Full-body notes (vfn_4 @ 0x8241D570, 0x1F0 bytes):
    //   Reads the member count at parStructure+12 (upper 16 bits) as uint16;
    //   switches on small-count cases:
    //     count == 1 → single-element-type optimization: dispatches on the
    //         sole member's type field — 1/int, 2/float, 3/bool — and emits
    //         a D128 header with the matching type code, NO nested object
    //         envelope.
    //     count == 3 AND all members are type=2/float → vector3 fast path:
    //         D128 header type=5 + 12 bytes of packed floats.
    //     otherwise → fall through to a BeginObject/EndObject wrap.
    //   rage_FindMember in the forward-decl list is a misnomer — the real
    //   helper is a direct member-array index, not a name lookup.
    BeginObject(name);
    EndObject();
    return true;
}

void parStreamOutRbf::EndArray() {
    // @ 0x8241CF90 | size: 0x194 (vfn_5). Semantic summary of the deferred
    // lift:
    //   1. Check pending flag at +16; if clear, emit the 0xFDFF end-of-
    //      array marker via util_WriteBytes and return.
    //   2. If set, route the accumulated element payload through
    //      parStreamOutRbf_CED0_wrh(this, buf, size, dataType) which
    //      already handles per-element byte swapping via fiBinTokenizer_3D50_w
    //      for uint16 payloads and util_WriteUint32Array for 32-bit paths.
    //   3. Patch the accumulated-size field at +20 back into the header
    //      prefix (seek-back / write / seek-forward — same shape as
    //      parStreamOutRbf_CE58_gen).
    //   4. Write the 0xFDFF end-of-array sentinel and clear the pending flag.
    // Lift deferred: needs parStreamOutRbf::m_pendingBuf field layout to
    // land before the scoped body can be written without raw offsets.
    parStreamOutRbf_FlushPending(this);
}

bool parStreamOutRbf::WriteInt(const char* name, int32_t value) {
    // @ 0x8241CDD8 — writes string block marker to RBF stream
    (void)value;  // unused in RBF implementation

    // Flush any pending accumulated data
    parStreamOutRbf_FlushPending(this);

    // Compute string length of name
    uint32_t len = 0;
    if (name) {
        const char* p = name;
        while (*p) p++;
        len = (uint32_t)(p - name);
    }

    // Write string block marker (0xFCFF) + length + name bytes
    void* file = *(void**)((char*)this + 4);
    uint16_t marker = 0xFCFF;
    util_WriteBytes(file, &marker, 2);
    util_WriteUint32Array(file, &len, 1);
    if (name && len > 0) {
        util_WriteBytes(file, name, len);
    }
    return true;
}

bool parStreamOutRbf::WriteFloat(const char* name, float value) {
    // @ 0x8241CE58 — CE58_gen: flush pending accumulated data size
    (void)name; (void)value;  // params unused in RBF flush implementation

    uint8_t* pending = (uint8_t*)((char*)this + 16);
    if (*pending != 0) {
        void* file = *(void**)((char*)this + 4);
        uint32_t savedPos = *(uint32_t*)((char*)this + 12);

        // Compute current file position: file->pos + file->base
        // (fields at file+16 and file+12 in the file handle struct)
        uint32_t currentPos = *(uint32_t*)((char*)file + 16) + *(uint32_t*)((char*)file + 12);

        // Seek to saved position, write accumulated data size, seek back
        rage_SeekFile(file, savedPos);
        uint32_t* accumSize = (uint32_t*)((char*)this + 20);
        util_WriteUint32Array(file, accumSize, 1);
        rage_SeekFile(file, currentPos);

        *pending = 0;
    }
    return true;
}

bool parStreamOutRbf::WriteString(const char* name, const char* value) {
    // @ 0x8241CED0 — CED0_wrh: type-dispatched data writer
    // Binary params: (data, size, dataType). C++ vtable sig is a mismatch.
    // Called internally via parStreamOutRbf_WriteData(self, data, size, dataType).
    // See parStreamOutRbf_WriteDataImpl above for the full algorithm.
    (void)name; (void)value;
    return true;  // vtable stub — real calls go through extern "C" wrapper
}

bool parStreamOutRbf::WriteBool(const char* name, bool value) {
    // @ 0x8241D128 — D128: write RBF field header
    // Binary params: (fieldType, fieldName). C++ vtable sig is a mismatch.
    // Called internally via parStreamOutRbf_WriteFieldHeader(self, type, name).
    // See parStreamOutRbf_WriteFieldHeaderImpl above for the full algorithm.
    (void)name; (void)value;
    return true;  // vtable stub — real calls go through extern "C" wrapper
}

} // namespace rage
