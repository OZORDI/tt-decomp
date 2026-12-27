/**
 * resource_writer.cpp — turns a resource file into the image of the same objects on the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. See tools/assets/image.py. The objects keep their order. Each gets the host's layout:
 * little-endian, pointers of 64 bits that hold an address of 32 bits, as if the file was at the address in its header.
 * Vertices, indices and textures follow behind the objects.
 */
#include "installer/resource_writer.hpp"

#include <algorithm>
#include <cstring>
#include <map>
#include <tuple>
#include <unordered_map>

#include "installer/resource_reader.hpp"
#include "installer/texture_tiles.hpp"

namespace installer {

namespace {

bool IsLoose(int32_t kind) {
    return kKinds[kind].m_sort == kText || kKinds[kind].m_sort == kActions;
}

uint32_t RoundUp(uint32_t value, uint32_t unit) {
    return (value + unit - 1) / unit * unit;
}

/** What to copy of one object. */
struct Plan {
    struct Numbers {
        uint32_t m_from, m_to, m_size, m_count;
        bool operator<(const Numbers& other) const {
            return std::tie(m_from, m_to, m_size, m_count) < std::tie(other.m_from, other.m_to, other.m_size, other.m_count);
        }
    };
    struct Bits {
        uint32_t m_from, m_to, m_size, m_shift, m_hostShift, m_count;
    };
    struct Pointer {
        uint32_t m_from, m_to, m_size;
    };
    std::vector<Numbers> m_numbers;
    std::vector<Bits> m_bits;
    std::vector<Pointer> m_pointers;
};

class Image {
public:
    explicit Image(const Resource& resource) : m_r(resource) {
        Place();
        m_memory = Buffer(m_end - m_r.Base());
        for (const Placed& placed : m_placed) {
            Convert(*placed.m_pRegion, placed.m_to);
        }
        WriteBlobs();
    }

    ConvertedFile Finish() {
        uint8_t* const pHeader = m_memory.Data();
        std::memcpy(pHeader, "csrr", 4);            // the game reads the header as the console has it
        WriteBig32(pHeader + 4, m_r.Version());
        WriteBig32(pHeader + 8, m_r.Base());
        WriteBig32(pHeader + 12, m_size);
        WriteBig32(pHeader + 16, kResourceMark);
        ConvertedFile file;
        file.m_size = m_size;
        file.m_pieces.push_back({0, std::move(m_memory)});
        for (FilePiece& piece : m_pieces) {
            file.m_pieces.push_back(std::move(piece));
        }
        std::vector<bool> isUsed(static_cast<size_t>(kClassTableCount));
        for (const Region& region : m_r.Regions()) {
            if (kKinds[region.m_kind].m_sort == kClass) {
                isUsed[static_cast<size_t>(kKinds[region.m_kind].m_element)] = true;
            }
        }
        for (int32_t i = 0; i < kClassTableCount; ++i) {
            if (isUsed[static_cast<size_t>(i)]) {
                file.m_classes.push_back(i);
            }
        }
        return file;
    }

private:
    struct Placed {
        const Region* m_pRegion;
        uint32_t      m_to;
    };

    // ── Places ───────────────────────────────────────────────────────────────────────────────────

    void Place() {
        const Region* pLast = nullptr;
        uint64_t at = m_r.Base() + Resource::kHeaderSize;
        for (const Region& region : m_r.Regions()) {
            if (pLast != nullptr && region.m_address < pLast->End()) {
                if (region.End() > pLast->End()) {
                    throw Error(std::string(region.m_user.m_pName) + " and " + pLast->m_user.m_pName + " overlap");
                }
                continue;
            }
            uint64_t size = IsLoose(region.m_kind) ? region.m_size : uint64_t{GetHostSize(region.m_kind)} * region.m_count;
            if (const Class* const pClass = GetTailClass(region)) {
                const uint32_t end = m_r.GetTailEnd(region.m_address, kKinds[region.m_kind].m_element);
                size = std::max<uint64_t>(size, pClass->m_hostTail + end - pClass->m_tail);
            }
            const uint32_t alignment = region.m_address % 16 == 0                 ? 16
                                       : kKinds[region.m_kind].m_sort == kText    ? 1
                                       : kKinds[region.m_kind].m_sort == kActions ? 2
                                                                                  : 8;
            at = (at + alignment - 1) / alignment * alignment;
            m_placed.push_back({&region, static_cast<uint32_t>(at)});
            at += size;
            if (at > 0xFFFFFFFFu) {
                throw Error("the converted file would be too large");
            }
            pLast = &region;
        }
        m_end = static_cast<uint32_t>(at);
    }

    static const Class* GetTailClass(const Region& region) {
        const Kind& kind = kKinds[region.m_kind];
        return kind.m_sort == kClass && kClasses[kind.m_element].m_tail != 0 ? &kClasses[kind.m_element] : nullptr;
    }

    /** Where something that the console has at an address is on the host. */
    uint32_t Map(uint32_t address, const char* pUser) const {
        if (address == 0 || address < m_r.Base() || address - m_r.Base() >= m_r.Size()) {
            return 0;
        }
        auto next = std::upper_bound(m_placed.begin(), m_placed.end(), address,
                                     [](uint32_t a, const Placed& placed) { return a < placed.m_pRegion->m_address; });
        if (next != m_placed.begin()) {
            const Placed& placed = *--next;
            const Region& region = *placed.m_pRegion;
            const uint32_t offset = address - region.m_address;
            if (offset < region.m_size) {
                if (IsLoose(region.m_kind)) {
                    return placed.m_to + offset;
                }
                const uint32_t size = GetConsoleSize(region.m_kind);
                return placed.m_to + offset / size * GetHostSize(region.m_kind) + MapInside(region.m_kind, offset % size);
            }
        }
        throw Error(std::string(pUser) + " leads to something that is not converted");
    }

    static uint32_t MapInside(int32_t kind, uint32_t offset) {
        if (offset == 0) {
            return 0;
        }
        const Kind& k = kKinds[kind];
        if (k.m_sort == kArray) {
            const uint32_t size = GetConsoleSize(k.m_element);
            return offset / size * GetHostSize(k.m_element) + MapInside(k.m_element, offset % size);
        }
        if (k.m_sort == kClass) {
            const Class& c = kClasses[k.m_element];
            for (int32_t i = c.m_firstMember; i < c.m_firstMember + c.m_memberCount; ++i) {
                const Member& m = kMembers[i];
                if (m.m_bitCount == 0 && m.m_offset <= offset && offset < m.m_offset + GetConsoleSize(m.m_kind)) {
                    return m.m_hostOffset + MapInside(m.m_kind, offset - m.m_offset);
                }
            }
        }
        return offset;
    }

    // ── Values ───────────────────────────────────────────────────────────────────────────────────

    const Plan& GetPlan(int32_t kind) {
        const auto [place, isNew] = m_plans.try_emplace(kind);
        Plan& plan = place->second;
        if (isNew) {
            Collect(kind, 0, 0, plan);
            std::sort(plan.m_numbers.begin(), plan.m_numbers.end());
            std::vector<Plan::Numbers> merged;          // neighbours of the same size are one entry
            for (const Plan::Numbers& n : plan.m_numbers) {
                if (!merged.empty() && merged.back().m_size == n.m_size
                    && merged.back().m_from + n.m_size * merged.back().m_count == n.m_from
                    && merged.back().m_to + n.m_size * merged.back().m_count == n.m_to) {
                    merged.back().m_count += n.m_count;
                } else {
                    merged.push_back(n);
                }
            }
            plan.m_numbers = std::move(merged);
        }
        return plan;
    }

    static void Collect(int32_t kind, uint32_t from, uint32_t to, Plan& plan) {
        const Kind& k = kKinds[kind];
        const auto size = static_cast<uint32_t>(k.m_size);
        switch (k.m_sort) {
        case kBase:
            plan.m_numbers.push_back({from, to, size, 1});
            break;
        case kPointer:
        case kFunction:
            plan.m_pointers.push_back({from, to, 8});
            break;
        case kAddress:
            plan.m_pointers.push_back({from, to, 4});
            break;
        case kArray:
            if (kKinds[k.m_element].m_sort == kBase) {
                plan.m_numbers.push_back({from, to, static_cast<uint32_t>(kKinds[k.m_element].m_size), static_cast<uint32_t>(k.m_count)});
            } else {
                for (uint32_t i = 0; i < static_cast<uint32_t>(k.m_count); ++i) {
                    Collect(k.m_element, from + i * GetConsoleSize(k.m_element), to + i * GetHostSize(k.m_element), plan);
                }
            }
            break;
        default: {
            const Class& c = kClasses[k.m_element];
            for (int32_t i = c.m_firstMember; i < c.m_firstMember + c.m_memberCount; ++i) {
                const Member& m = kMembers[i];
                if (m.m_bitCount != 0) {
                    const auto unit = static_cast<uint32_t>(kKinds[m.m_kind].m_size), bits = unit * 8;
                    plan.m_bits.push_back({from + m.m_bit / bits * unit, to + m.m_hostBit / bits * unit, unit,
                                           bits - m.m_bit % bits - m.m_bitCount, m.m_hostBit % bits, m.m_bitCount});
                    continue;
                }
                if (m.m_isAddress != 0) {
                    const uint32_t count = kKinds[m.m_kind].m_sort == kArray ? static_cast<uint32_t>(kKinds[m.m_kind].m_count) : 1;
                    for (uint32_t n = 0; n < count; ++n) {
                        plan.m_pointers.push_back({from + m.m_offset + 4 * n, to + m.m_hostOffset + 4 * n, 4});
                    }
                }
                Collect(m.m_kind, from + m.m_offset, to + m.m_hostOffset, plan);
            }
            break;
        }
        }
    }

    void Convert(const Region& region, uint32_t to) {
        const uint8_t* const pSource = m_r.At(region.m_address, region.m_size);
        uint8_t* const pTarget = m_memory.Data() + (to - m_r.Base());
        if (IsLoose(region.m_kind)) {
            std::memcpy(pTarget, pSource, region.m_size);
            if (kKinds[region.m_kind].m_sort == kActions) {         // only the counter is a number of the console
                std::swap(pTarget[0], pTarget[1]);
            }
            return;
        }
        if (const Class* const pClass = GetTailClass(region)) {
            const uint32_t end = m_r.GetTailEnd(region.m_address, kKinds[region.m_kind].m_element);
            std::memcpy(pTarget + pClass->m_hostTail, pSource + pClass->m_tail, end - pClass->m_tail);
        }
        const uint32_t size = GetConsoleSize(region.m_kind), hostSize = GetHostSize(region.m_kind);
        const Plan& plan = GetPlan(region.m_kind);
        // An object in a file can be shorter than its class; the rest of the host's object is zero.
        const auto isThere = [&region](uint32_t offset, uint32_t bytes) { return offset + bytes <= region.m_size; };
        for (uint32_t i = 0; i < region.m_count; ++i) {
            const uint8_t* const pFrom = pSource + i * size;
            uint8_t* const pTo = pTarget + i * hostSize;
            for (const Plan::Numbers& n : plan.m_numbers) {
                for (uint32_t k = 0; k < n.m_count; ++k) {
                    const uint32_t offset = n.m_from + k * n.m_size;
                    if (!isThere(i * size + offset, n.m_size)) {
                        break;
                    }
                    for (uint32_t b = 0; b < n.m_size; ++b) {
                        pTo[n.m_to + k * n.m_size + b] = pFrom[offset + n.m_size - 1 - b];
                    }
                }
            }
            for (const Plan::Bits& bits : plan.m_bits) {
                if (!isThere(i * size + bits.m_from, bits.m_size)) {
                    continue;
                }
                uint64_t word = 0;
                for (uint32_t b = 0; b < bits.m_size; ++b) {
                    word = word << 8 | pFrom[bits.m_from + b];
                }
                word = (word >> bits.m_shift & ((uint64_t{1} << bits.m_count) - 1)) << bits.m_hostShift;
                for (uint32_t b = 0; b < bits.m_size; ++b) {
                    pTo[bits.m_to + b] = static_cast<uint8_t>(pTo[bits.m_to + b] | word >> 8 * b);
                }
            }
        }
        for (const Plan::Pointer& pointer : plan.m_pointers) {
            for (uint32_t i = 0; i < region.m_count; ++i) {
                const uint32_t offset = i * size + pointer.m_from;
                if (offset >= region.m_size) {
                    break;                  // not the next object's
                }
                const VectorEnd* const pEnd = m_r.GetVectorEnd(region.m_address + offset);
                uint32_t value = 0;
                if (pEnd != nullptr && pEnd->m_count != 0) {
                    value = Map(pEnd->m_begin, region.m_user.m_pName) + pEnd->m_count * GetElementSize(*pEnd);
                } else if (m_r.GetLink(region.m_address + offset, value)) {
                    value = Map(value, region.m_user.m_pName);
                } else {
                    continue;
                }
                uint8_t* const pPlace = pTarget + i * hostSize + pointer.m_to;
                WriteLittle32(pPlace, value);
                if (pointer.m_size == 8) {
                    WriteLittle32(pPlace + 4, 0);
                }
            }
        }
    }

    /** The host's size of the elements of a vector. */
    uint32_t GetElementSize(const VectorEnd& end) const {
        const std::vector<Region>& regions = m_r.Regions();
        auto region = std::lower_bound(regions.begin(), regions.end(), end.m_begin,
                                       [](const Region& r, uint32_t address) { return r.m_address < address; });
        for (; region != regions.end() && region->m_address == end.m_begin; ++region) {
            if (region->m_count >= end.m_count) {
                return GetHostSize(region->m_kind);
            }
        }
        throw Error("the elements of a vector are missing");
    }

    // ── Vertices, indices, textures ──────────────────────────────────────────────────────────────

    uint32_t Put(Buffer data, uint32_t alignment) {
        const uint64_t at = RoundUp(m_at, alignment);
        if (at + data.Size() > 0xFFFFFFFFu) {
            throw Error("the converted file would be too large");
        }
        m_at = static_cast<uint32_t>(at + data.Size());
        if (data.Size() != 0) {
            m_pieces.push_back({at - m_r.Base(), std::move(data)});
        }
        return static_cast<uint32_t>(at);
    }

    void WriteWord(uint32_t address, uint32_t value) {
        const uint32_t place = Map(address, "a buffer");
        if (place == 0) {
            throw Error("a buffer lies outside of the file");
        }
        WriteLittle32(m_memory.Data() + (place - m_r.Base()), value);
    }

    void WriteBlobs() {
        std::vector<Blob> blobs = m_r.Blobs();
        std::stable_sort(blobs.begin(), blobs.end(), [](const Blob& a, const Blob& b) { return a.m_sort < b.m_sort; });
        std::map<std::pair<int, uint32_t>, uint32_t> buffers;
        std::map<std::pair<uint32_t, uint32_t>, std::pair<uint32_t, uint32_t>> textures;
        m_at = m_end;
        for (const Blob& blob : blobs) {
            if (blob.m_sort == kTexture) {
                WriteTexture(blob.m_object, textures);
                continue;
            }
            const auto [place, isNew] = buffers.try_emplace({blob.m_sort, blob.m_address});
            if (isNew) {
                const uint8_t* const pData = m_r.At(blob.m_address, blob.m_size);
                place->second = Put(blob.m_sort == kIndices ? ConvertIndices(pData, blob) : ConvertVertices(pData, blob), 16);
            }
            WriteWord(m_r.Word(blob.m_object + (blob.m_sort == kIndices ? 0xC : 0x10)) + 0xC,
                      place->second | (blob.m_sort == kIndices ? 0 : 3));
        }
        m_size = m_at - m_r.Base();
    }

    void WriteTexture(uint32_t object, std::map<std::pair<uint32_t, uint32_t>, std::pair<uint32_t, uint32_t>>& done) {
        static const int32_t kNames[6] = {FindFieldName("m_format0"), FindFieldName("m_address"), FindFieldName("m_sizes"),
                                          FindFieldName("m_swizzle"), FindFieldName("m_levels"), FindFieldName("m_mipAddress")};
        static const int32_t kResource = FindClass("D3DResource");
        uint32_t words[6];
        for (int i = 0; i < 6; ++i) {
            words[i] = static_cast<uint32_t>(m_r.GetMember(object, kResource, kNames[i]));
        }
        const auto [place, isNew] = done.try_emplace({words[1] & 0xFFFFF000, words[5] & 0xFFFFF000});
        if (isNew) {
            HostTexture texture = ConvertTexture({words[0], words[1], words[2], words[3], words[4], words[5]},
                                                 [this](uint32_t address, size_t size) { return m_r.At(address, size); });
            place->second.first = Put(std::move(texture.m_first), 4096);
            place->second.second = texture.m_others.Size() != 0 ? Put(std::move(texture.m_others), 4096) : 0;
        }
        WriteWord(object + 0x14, place->second.first | (words[1] & 0xFFF));
        WriteWord(object + 0x24, place->second.second | (words[5] & 0xFFF));
    }

    static Buffer ConvertIndices(const uint8_t* pData, const Blob& blob) {
        if (blob.m_stride == 0 || blob.m_size % blob.m_stride != 0) {
            throw Error("an index buffer has a wrong size");
        }
        Buffer out(blob.m_size);
        for (uint32_t at = 0; at < blob.m_size; at += blob.m_stride) {
            std::reverse_copy(pData + at, pData + at + blob.m_stride, out.Data() + at);
        }
        return out;
    }

    /** Halves of 16 bits are turned one by one, everything else is made of words of 32 bits. */
    Buffer ConvertVertices(const uint8_t* pData, const Blob& blob) const {
        Buffer out(blob.m_size);
        for (uint32_t at = 0; at < blob.m_size; ++at) {
            out[at] = at < blob.m_size / 4 * 4 ? pData[at ^ 3] : pData[at];
        }
        if (blob.m_stride == 0) {
            throw Error("a vertex buffer has a wrong size");
        }
        const uint32_t fvf = m_r.Word(blob.m_object + 8), channels = m_r.Word(fvf);
        uint32_t formats[6];
        for (uint32_t i = 0; i < 6; ++i) {
            formats[i] = m_r.Half(fvf + 4 + 2 * i);
        }
        for (uint32_t channel = 0; channel < 30; ++channel) {
            uint32_t format = 0;                // three bits, which can lie in two of the numbers
            for (uint32_t b = 0; b < 3; ++b) {
                const uint32_t bit = 3 * channel + b;
                format |= (formats[bit / 16] >> bit % 16 & 1) << b;
            }
            if ((channels >> channel & 1) == 0 || (format != 6 && format != 7)) {
                continue;
            }
            const uint32_t first = *m_r.At(blob.m_object + 0x20 + channel, 1), size = format == 6 ? 4 : 8;
            if (first + size > blob.m_stride) {
                throw Error("a vertex is larger than its size");
            }
            for (uint32_t at = first; at + size <= blob.m_size / blob.m_stride * blob.m_stride; at += blob.m_stride) {
                for (uint32_t b = 0; b < size; ++b) {
                    out[at + b] = pData[at + (b ^ 1)];
                }
            }
        }
        return out;
    }

    const Resource& m_r;
    std::vector<Placed> m_placed;
    std::unordered_map<int32_t, Plan> m_plans;
    Buffer m_memory;
    std::vector<FilePiece> m_pieces;
    uint32_t m_end = 0, m_at = 0, m_size = 0;
};

}  // namespace

ConvertedFile ConvertResource(const Buffer& data, int rootClass) {
    const Resource resource(data, rootClass);
    ConvertedFile file = Image(resource).Finish();
    // The game reads most files into a buffer that was made for the largest original; the host makes it a quarter larger.
    const int32_t rule = kClasses[rootClass].m_sizeRule;
    if (rule != kAnySize && file.m_size * 4 > uint64_t{data.Size()} * (rule == kOriginalSize ? 4 : 5)) {
        throw Error("the converted file is too large for the game's memory");
    }
    return file;
}

}  // namespace installer
