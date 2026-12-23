/**
 * grc_texture.cpp — Texture references, the texture registry and the factory base
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_texture.hpp"

#include <cstring>

#include "rage/fiAsciiTokenizer.hpp"
#include "rage/memory/alternate_allocator.hpp"

extern "C" char* rage_strDuplicate(const char* text);          // @ 0x820C29E0
extern "C" void  rage_free(void* memory);                      // @ 0x820C00C0
extern "C" void  nop_8240E6D0(const char* format, ...);        // @ 0x8240E6D0  debug log, empty in this build
extern "C" uint16_t atHashMap_ChooseBucketCount(uint16_t entryCount);  // @ 0x8223A710
namespace rage {
uint32_t ComputeHash(const char* text);                        // @ 0x8223A818
uint32_t cmHashName(const char* pName, uint32_t seed);         // @ 0x82165388
}

/** Folders in which files are looked for. The part used here. */
struct fiAssetManager;
extern fiAssetManager g_assetManager;                          // @ 0x825D0080
/** Null if there is no such file. @ 0x822E3040 */
extern "C" fiStreamBuf* fiStreamBuf_OpenAll(void* manager, const char* name, const char* extension, int unk1,
                                            int unk2);
extern "C" int _stricmp(const char* a, const char* b);         // @ 0x82433A40

namespace rage { extern bool g_bTextureEndianDirty; }         // @ 0x82606562  write files for the other byte order

// ── grcTexture ───────────────────────────────────────────────────────────────────────────────────

/** grcTexture::GetLodBias @ 0x82151250 | size: 0x18 */
void grcTexture::GetLodBias(float& bias, int& unk) const {
    bias = 0.0f;
    unk = 0;
}

static void DeclareField(grcStructDeclaration& declaration, uint32_t offset, uint32_t size) {
    if (declaration.m_size != offset) {
        nop_8240E6D0("Unexpected padding before a field in %s?", declaration.m_pName);
    }
    declaration.m_size += size;
}

/** grcTexture::DeclareStruct @ 0x82151B38 | size: 0x138 */
void grcTexture::DeclareStruct(grcStructDeclaration& declaration) {
    declaration.m_pName = "grcTexture";
    if (declaration.m_size == 0) {
        declaration.m_size = 4;
    }
    DeclareField(declaration, 4, sizeof(m_resourceType));
    DeclareField(declaration, 5, sizeof(m_extraLayers));

    const bool swap = rage::g_bTextureEndianDirty != 0;
    DeclareField(declaration, 6, sizeof(m_refCount));
    if (swap) {
        m_refCount = static_cast<uint16_t>(m_refCount << 8 | m_refCount >> 8);
    }
    DeclareField(declaration, 8, sizeof(m_lastUsedFrame));
    if (swap) {
        const uint32_t v = m_lastUsedFrame;
        m_lastUsedFrame = v << 24 | (v & 0xFF00) << 8 | (v >> 8 & 0xFF00) | v >> 24;
    }
    if (declaration.m_size != 12) {
        nop_8240E6D0("Unexpected padding at end of structure %s?", declaration.m_pName);
    }
}

// ── grcTextureReferenceBase ──────────────────────────────────────────────────────────────────────

grcTextureReferenceBase::grcTextureReferenceBase(const char* pName)
    : grcTexture(kReference), m_pName(rage_strDuplicate(pName)) {}

grcTextureReferenceBase::grcTextureReferenceBase(const grcResourceMap& map) : grcTexture(map) {
    map.Fixup(m_pName);
}

/** grcTextureReferenceBase::~grcTextureReferenceBase @ 0x8215D580 | size: 0x6C */
grcTextureReferenceBase::~grcTextureReferenceBase() {
    rage_free(m_pName);
}

/** grcTextureReferenceBase::GetName @ 0x8215D6A8 | size: 0x8 */
const char* grcTextureReferenceBase::GetName() const {
    return m_pName;
}

/** grcTextureReferenceBase::vfn_5 @ 0x8215D8A0 | size: 0x44 */
void grcTextureReferenceBase::vfn_5() {
    if (grcTexture* pTexture = GetReference()) {
        pTexture->vfn_5();
    }
}

/** grcTextureReferenceBase::vfn_6 @ 0x8215D8E8 | size: 0x58 */
int grcTextureReferenceBase::vfn_6() const {
    const grcTexture* pTexture = GetReference();
    return pTexture != nullptr ? pTexture->vfn_6() : 0;
}

/** grcTextureReferenceBase::Bind @ 0x8215D6B0 | size: 0x6C */
void grcTextureReferenceBase::Bind(int sampler) {
    if (grcTexture* pTexture = GetReference()) {
        pTexture->Bind(sampler);
    } else {
        g_pNoneTexture->Bind(sampler);
    }
}

/** grcTextureReferenceBase::GetWidth @ 0x8215D720 | size: 0x58 */
int grcTextureReferenceBase::GetWidth() const {
    const grcTexture* pTexture = GetReference();
    return pTexture != nullptr ? pTexture->GetWidth() : 0;
}

/** grcTextureReferenceBase::GetHeight @ 0x8215D778 | size: 0x58 */
int grcTextureReferenceBase::GetHeight() const {
    const grcTexture* pTexture = GetReference();
    return pTexture != nullptr ? pTexture->GetHeight() : 0;
}

/** grcTextureReferenceBase::SetWrap @ 0x8215D7D0 | size: 0x64 */
void grcTextureReferenceBase::SetWrap(bool wrapU, bool wrapV) {
    if (grcTexture* pTexture = GetReference()) {
        pTexture->SetWrap(wrapU, wrapV);
    }
}

/** grcTextureReferenceBase::GetWrap @ 0x8215D838 | size: 0x64 */
void grcTextureReferenceBase::GetWrap(bool& wrapU, bool& wrapV) const {
    if (const grcTexture* pTexture = GetReference()) {
        pTexture->GetWrap(wrapU, wrapV);
    }
}

/** grcTextureReferenceBase::GetFilter @ 0x8215D998 | size: 0x58 */
int grcTextureReferenceBase::GetFilter() const {
    const grcTexture* pTexture = GetReference();
    return pTexture != nullptr ? pTexture->GetFilter() : 0;
}

/** grcTextureReferenceBase::SetFilter @ 0x8215D940 | size: 0x54 */
void grcTextureReferenceBase::SetFilter(int filter) {
    if (grcTexture* pTexture = GetReference()) {
        pTexture->SetFilter(filter);
    }
}

/** grcTextureReferenceBase::SetLodBias @ 0x8215D9F0 | size: 0x64 */
void grcTextureReferenceBase::SetLodBias(float bias) {
    if (grcTexture* pTexture = GetReferenceNonConst()) {
        pTexture->SetLodBias(bias);
    }
}

/** grcTextureReferenceBase::GetLodBias @ 0x8215DA58 | size: 0x64 */
void grcTextureReferenceBase::GetLodBias(float& bias, int& unk) const {
    if (const grcTexture* pTexture = GetReference()) {
        pTexture->GetLodBias(bias, unk);
    }
}

/** grcTextureReferenceBase::GetTexturePtr @ 0x8215D510 | size: 0x6C */
D3DResource* grcTextureReferenceBase::GetTexturePtr() {
    grcTexture* pTexture = GetReference();
    return pTexture != nullptr ? pTexture->GetTexturePtr() : g_pNoneTexture->GetTexturePtr();
}

/** grcTextureReferenceBase::LockRect @ 0x8215D458 | size: 0x60 */
bool grcTextureReferenceBase::LockRect(int layer, int mipLevel, grcTextureLock& lock) {
    grcTexture* pTexture = GetReference();
    return pTexture != nullptr && pTexture->LockRect(layer, mipLevel, lock);
}

/** grcTextureReferenceBase::UnlockRect @ 0x8215D4B8 | size: 0x54 */
void grcTextureReferenceBase::UnlockRect(const grcTextureLock& lock) {
    if (grcTexture* pTexture = GetReference()) {
        pTexture->UnlockRect(lock);
    }
}

// ── grcTextureReference ──────────────────────────────────────────────────────────────────────────

/** grcTextureReference::grcTextureReference @ 0x8215DB70 | size: 0x90 */
grcTextureReference::grcTextureReference(const char* pName, grcTexture* pTexture)
    : grcTextureReferenceBase(pName), m_pTexture(pTexture) {
    if (pTexture != nullptr) {
        pTexture->AddRef();
    }
}

/** grcTextureReference::grcTextureReference @ 0x8215DC00 | size: 0xF0 — after loading from a resource. */
grcTextureReference::grcTextureReference(const grcResourceMap& map) : grcTextureReferenceBase(map) {
    if (m_pName != nullptr) {
        // As in the original: what is found by name is itself a new reference to the texture.
        if (grcTexture* pFound = g_pGrcTextureFactory->LookupReference(m_pName)) {
            m_pTexture = pFound;
            pFound->AddRef();
            return;
        }
    }
    map.Fixup(m_pTexture);
}

/** grcTextureReference::~grcTextureReference @ 0x8215D658 | size: 0x50, body @ 0x8215D5F0 | size: 0x68 */
grcTextureReference::~grcTextureReference() {
    if (m_pTexture != nullptr) {
        m_pTexture->Release();
    }
}

/** grcTextureReference::GetReference @ 0x8215DAC0 | size: 0x28 */
grcTexture* grcTextureReference::GetReference() const {
    return m_pTexture != nullptr ? m_pTexture->GetReferenceNonConst() : nullptr;
}

/** grcTextureReference::GetReferenceNonConst — the same code, @ 0x8215DAC0 */
grcTexture* grcTextureReference::GetReferenceNonConst() {
    return m_pTexture != nullptr ? m_pTexture->GetReferenceNonConst() : nullptr;
}

/** grcTextureReference::vfn_25 @ 0x8215DB48 | size: 0x24 */
void grcTextureReference::vfn_25() {
    if (m_pTexture != nullptr) {
        m_pTexture->vfn_25();
    }
}

/** grcTextureReference::SetReference @ 0x8215DAE8 | size: 0x5C */
void grcTextureReference::SetReference(grcTexture* pTexture) {
    if (pTexture != nullptr) {
        pTexture->AddRef();
    }
    if (m_pTexture != nullptr) {
        m_pTexture->Release();
    }
    m_pTexture = pTexture;
}

// ── grcTextureDictionary ─────────────────────────────────────────────────────────────────────────

/** grcTextureDictionary::grcTextureDictionary @ 0x820C32B8 | size: 0xF0 */
grcTextureDictionary::grcTextureDictionary(uint32_t capacity)
    : m_pParent(nullptr), m_refCount(1), m_pHashes(capacity != 0 ? new uint32_t[capacity] : nullptr), m_count(0),
      m_capacity(static_cast<uint16_t>(capacity)),
      m_ppTextures(capacity != 0 ? new grcTexture*[capacity]() : nullptr), m_textureCount(0),
      m_textureCapacity(static_cast<uint16_t>(capacity)) {}

/** grcTextureDictionary::Add @ 0x820C3540 | size: 0x118 */
bool grcTextureDictionary::Add(const char* pName, grcTexture* pTexture) {
    const uint32_t hash = rage::cmHashName(pName, 0);
    int index = 0;
    while (index < m_count && m_pHashes[index] <= hash) {
        if (m_pHashes[index] == hash) {
            return false;
        }
        ++index;
    }

    for (int i = m_count; i > index; --i) {
        m_pHashes[i] = m_pHashes[i - 1];
    }
    ++m_count;
    m_pHashes[index] = hash;
    for (int i = m_textureCount; i > index; --i) {
        m_ppTextures[i] = m_ppTextures[i - 1];
    }
    ++m_textureCount;
    m_ppTextures[index] = pTexture;
    return true;
}

int grcTextureDictionary::Find(uint32_t hash) const {
    int low = 0;
    int high = m_count - 1;
    while (low <= high) {
        const int middle = (low + high) >> 1;
        if (m_pHashes[middle] == hash) {
            return middle;
        }
        if (hash < m_pHashes[middle]) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }
    return -1;
}

// ── grcTextureDictionaryReference ────────────────────────────────────────────────────────────────

grcTextureDictionaryReference::grcTextureDictionaryReference(const char* pName, grcTexture* pTexture,
                                                             grcTextureDictionary* pDictionary)
    : grcTextureReference(pName, pTexture), m_pDictionary(pDictionary) {
    pDictionary->AddRef();
}

/** grcTextureDictionaryReference::~grcTextureDictionaryReference @ 0x8215DCF0 | size: 0x68 */
grcTextureDictionaryReference::~grcTextureDictionaryReference() {
    m_pDictionary->Release();
}

// ── grcTextureString ─────────────────────────────────────────────────────────────────────────────

/** grcTextureString::grcTextureString @ 0x8215FF68 | size: 0x60 */
grcTextureString::grcTextureString(const char* pName) : grcTexture(kStandard), m_pName(rage_strDuplicate(pName)) {}

/** grcTextureString::~grcTextureString @ 0x8215FFC8 | size: 0x6C */
grcTextureString::~grcTextureString() {
    rage_free(m_pName);
}

/** grcTextureString::GetWrap @ 0x8215FE70 | size: 0x10 */
void grcTextureString::GetWrap(bool& wrapU, bool& wrapV) const {
    wrapV = false;
    wrapU = false;
}

// ── Registry of named textures, and settings by texture name ─────────────────────────────────────

extern "C" {
grcNameMap<grcTexture*>    g_textureRegistry;
grcNameMap<grcTextureTune> g_textureTunes;
}

template <class T>
grcNameMap<T>::Node::Node(const char* pName, const T& value, Node* pNext) : m_value(value), m_pNext(pNext) {
    // The original copies the string twice.
    char* const pCopy = rage_strDuplicate(pName);
    m_pName = rage_strDuplicate(pCopy);
    rage_free(pCopy);
}

template <class T>
typename grcNameMap<T>::Node* grcNameMap<T>::Find(const char* pName) const {
    for (Node* p = m_ppBuckets[rage::ComputeHash(pName) % m_bucketCount]; p != nullptr; p = p->m_pNext) {
        if (strcmp(pName, p->m_pName) == 0) {
            return p;
        }
    }
    return nullptr;
}

template <class T>
T* grcNameMap<T>::Lookup(const char* pName) const {
    if (m_bucketCount == 0) {
        return nullptr;
    }
    Node* const pNode = Find(pName);
    return pNode != nullptr ? &pNode->m_value : nullptr;
}

template <class T>
void grcNameMap<T>::CreateBuckets() {
    if (m_bucketCount == 0) {
        m_bucketCount = 11;
        m_ppBuckets = new Node*[m_bucketCount];
        for (uint32_t i = 0; i < m_bucketCount; ++i) {
            m_ppBuckets[i] = nullptr;
        }
    }
}

template <class T>
typename grcNameMap<T>::Node* grcNameMap<T>::Insert(const char* pName, const T& value) {
    CreateBuckets();
    if (++m_count == m_bucketCount) {
        Rehash(atHashMap_ChooseBucketCount(m_bucketCount));
    }
    const uint32_t bucket = rage::ComputeHash(pName) % m_bucketCount;
    Node* const pNode = new Node(pName, value, m_ppBuckets[bucket]);
    m_ppBuckets[bucket] = pNode;
    return pNode;
}

template <class T>
T* grcNameMap<T>::LookupOrInsert(const char* pName) {
    CreateBuckets();
    Node* pNode = Find(pName);
    if (pNode == nullptr) {
        pNode = Insert(pName, T());
    }
    return &pNode->m_value;
}

template <class T>
void grcNameMap<T>::Rehash(uint16_t bucketCount) {
    Node** const ppBuckets = new Node*[bucketCount];
    for (uint32_t i = 0; i < bucketCount; ++i) {
        ppBuckets[i] = nullptr;
    }
    for (uint32_t i = 0; i < m_bucketCount; ++i) {
        for (Node* p = m_ppBuckets[i]; p != nullptr;) {
            Node* const pNext = p->m_pNext;
            Node*& pBucket = ppBuckets[rage::ComputeHash(p->m_pName) % bucketCount];
            p->m_pNext = pBucket;
            pBucket = p;
            p = pNext;
        }
    }
    m_bucketCount = bucketCount;
    if (m_ppBuckets != nullptr) {
        rage_free(m_ppBuckets);
    }
    m_ppBuckets = ppBuckets;
}

template <class T>
void grcNameMap<T>::Clear() {
    for (uint32_t i = 0; i < m_bucketCount; ++i) {
        for (Node* p = m_ppBuckets[i]; p != nullptr;) {
            Node* const pNext = p->m_pNext;
            if (p->m_pName != nullptr) {
                rage_free(p->m_pName);
            }
            rage_free(p);
            p = pNext;
        }
    }
    if (m_ppBuckets != nullptr) {
        rage_free(m_ppBuckets);
    }
    m_ppBuckets = nullptr;
    m_count = 0;
    m_bucketCount = 0;
}

// Textures: Lookup @ 0x82151DA0 (0xB4), Insert @ 0x82151E58 (0x198), Rehash @ 0x82152318 (0x128),
// Clear @ 0x82151C70 (0x130).
template struct grcNameMap<grcTexture*>;
// Settings: LookupOrInsert @ 0x82152120 (0x1F8), Rehash @ 0x82152440 (0x128), Clear @ 0x82151FF0 (0x12C).
// Lookup is inlined in grcTextureFactory::FindTune.
template struct grcNameMap<grcTextureTune>;

/**
 * grcTextureFactory::LookupReference @ 0x82151990 | size: 0x1A4
 *
 * Makes a reference to a texture that already exists: the "none" texture, one from the registry, or
 * one from the current dictionaries. Null = there is no such texture.
 */
grcTexture* grcTextureFactory::LookupReference(const char* pName) {
    if (strcmp(pName, "none") == 0 && g_pNoneTexture != nullptr) {
        return new grcTextureReference(pName, g_pNoneTexture);
    }
    if (grcTexture** ppTexture = g_textureRegistry.Lookup(pName)) {
        return new grcTextureReference(pName, *ppTexture);
    }

    grcTextureDictionary* const pCurrent = g_pTextureDictionary;
    if (pCurrent != nullptr) {
        const uint32_t hash = rage::cmHashName(pName, 0);
        for (const grcTextureDictionary* p = pCurrent; p != nullptr; p = p->m_pParent) {
            const int index = p->Find(hash);
            if (index != -1) {
                // The reference is held on the current dictionary, also when a parent has the texture.
                return p->m_ppTextures[index] != nullptr
                           ? new grcTextureDictionaryReference(pName, p->m_ppTextures[index], pCurrent)
                           : nullptr;
            }
        }
    }
    return nullptr;
}

// ── grcTextureFactory ────────────────────────────────────────────────────────────────────────────

/** grcTextureFactory::FindTune @ 0x821514E8 | size: 0xB4 */
const grcTextureTune* grcTextureFactory::FindTune(const char* pName) const {
    return g_textureTunes.Lookup(pName);
}

/**
 * grcTextureFactory::LoadTune @ 0x821515A0 | size: 0x344
 *
 * Reads the settings of textures. Each entry is the name of a texture followed by a block of
 * settings in braces.
 */
bool grcTextureFactory::LoadTune(const char* pFileName) {
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pFileName, "textune", 1, 1);
    if (pStream == nullptr) {
        return false;
    }

    grcTextureTune tune;
    rage::fiAsciiTokenizer tokenizer;
    tokenizer.m_pStream = pStream;
    tokenizer.m_lineNumber = 1;
    tokenizer.m_currentChar = ' ';
    tokenizer.m_lineState = rage::fiAsciiTokenizer::kLineStart;
    {
        AlternateAllocatorScope alternateAllocator;
        char name[256];
        while (tokenizer.GetToken(name, sizeof(name)) != 0) {
            char brace[64];
            brace[0] = '\0';
            tokenizer.GetToken(brace, sizeof(brace));

            char token[32];
            while (tokenizer.GetToken(token, sizeof(token)) != 0 && strcmp(token, "}") != 0) {
                if (_stricmp(token, "clamps") == 0) {
                    tune.m_bWrapU = tokenizer.GetInt() != 0;
                } else if (_stricmp(token, "clampt") == 0) {
                    tune.m_bWrapV = tokenizer.GetInt() != 0;
                } else if (_stricmp(token, "d3d_bias") == 0) {
                    tune.m_lodBias = tokenizer.GetFloat();
                } else if (_stricmp(token, "ps2_bias") == 0) {
                    tune.m_ps2Bias = tokenizer.GetFloat();
                } else if (_stricmp(token, "ps2_inclination") == 0) {
                    tune.m_ps2Inclination = tokenizer.GetInt();
                } else {
                    nop_8240E6D0("ParseParameters(%s,%d) - Unknown token '%s'", pFileName, tokenizer.m_lineNumber, token);
                    tokenizer.SkipLine();
                }
            }
            *g_textureTunes.LookupOrInsert(name) = tune;
        }
    }
    fiStreamBuf_Close(pStream);
    return true;
}

/** grcTextureFactory::ShutdownTune @ 0x821518E8 | size: 0xA4 */
void grcTextureFactory::ShutdownTune() {
    AlternateAllocatorScope alternateAllocator;
    g_textureTunes.Clear();
}

// ── grcTextureFactoryString ──────────────────────────────────────────────────────────────────────

/** grcTextureFactoryString::Create @ 0x8215FEF8 | size: 0x6C */
grcTexture* grcTextureFactoryString::Create(const grcImage* pImage) {
    return new grcTextureString("image");
}

/** grcTextureFactoryString::Create @ 0x8215FE80 | size: 0x78 */
grcTexture* grcTextureFactoryString::Create(const char* pName) {
    return new grcTextureString(pName);
}

/** The three getters share one function @ 0x82160038 | size: 0x10 */
const grcTexture* grcTextureFactoryString::GetBackBuffer(bool resolve) {
    return g_pStringTexture;
}
const grcTexture* grcTextureFactoryString::GetFrontBuffer() {
    return g_pStringTexture;
}
const grcTexture* grcTextureFactoryString::GetBackBufferDepth(bool resolve) {
    return g_pStringTexture;
}
