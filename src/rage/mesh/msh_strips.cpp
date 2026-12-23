/**
 * msh_strips.cpp — turns a list of triangles into one strip
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "msh_strips.hpp"

#include <climits>
#include <cstring>

namespace {

constexpr int kMaxStripIndexCount = 0x400;

template <class T> void Exchange(T& a, T& b) {
    const T old = a;
    a = b;
    b = old;
}

}  // namespace

// ---------------------------------------------------------------------------
// mshStrip
// ---------------------------------------------------------------------------

/** mshStrip::mshStrip @ 0x821342A0 | size: 0xB0 (was cmOperatorCtor_42A0_w) */
mshStrip::mshStrip(int triangleCount, int indexCount) {
    m_triangleCount = triangleCount;
    m_pTriangles = new int32_t[static_cast<uint32_t>(triangleCount)];
    m_indexCount = static_cast<uint32_t>(indexCount);
    m_pIndices = new uint16_t[static_cast<uint32_t>(indexCount)];
}

mshStrip::~mshStrip() {
    delete[] m_pTriangles;
    delete[] m_pIndices;
}

// ---------------------------------------------------------------------------
// mshVertexCache
// ---------------------------------------------------------------------------

mshVertexCache::mshVertexCache() : m_hitCount(0), m_next(0) {
    std::memset(m_indices, 0xFF, sizeof(m_indices));
}

/** mshVertexCache::Access @ 0x821357B8 | size: 0x100 (was cmOperatorCtor_57B8_w) */
mshVertexCache::Result mshVertexCache::Access(int use, int index) {
    for (int i = 0; i < kSize; ++i) {
        if (m_indices[i] == index) {
            if (m_uses[i] != use) {
                ++m_hitCount;
                m_uses[i] = use;
                m_wasHit[i] = true;
            }
            return kHit;
        }
    }
    const bool replacesUnused = m_indices[m_next] != 0xFFFF && m_uses[m_next] == use && !m_wasHit[m_next];
    m_indices[m_next] = static_cast<uint16_t>(index);
    m_uses[m_next] = use;
    m_wasHit[m_next] = false;
    m_next = (m_next + 1) % kSize;
    return replacesUnused ? kReplacedUnused : kMiss;
}

// ---------------------------------------------------------------------------
// mshStripList
// ---------------------------------------------------------------------------

/** mshStripList::mshStripList @ 0x82134408 | size: 0x84 (was xe_4408) */
mshStripList::mshStripList(uint32_t capacity) : m_pStrips(new mshStrip*[capacity]), m_count(0) {}

/** mshStripList::~mshStripList @ 0x821350B8 | size: 0x80 (was atSingleton_50B8) */
mshStripList::~mshStripList() {
    for (uint32_t i = 0; i < m_count; ++i) {
        delete m_pStrips[i];
    }
    delete[] m_pStrips;
}

/** mshStripList::Remove @ 0x82134350 | size: 0xB8 (was pongNetMessageHolder_4350_wrh) */
void mshStripList::Remove(mshStrip** pPosition) {
    for (uint32_t i = 0; i < m_count; ++i) {
        if (&m_pStrips[i] == pPosition) {
            delete m_pStrips[i];
            --m_count;
            for (; i < m_count; ++i) {
                m_pStrips[i] = m_pStrips[i + 1];
            }
            return;
        }
    }
}

/** mshStripList::ChooseNext @ 0x82134C10 | size: 0x280 (was cmOperatorCtor_4C10_wrh) */
mshStrip** mshStripList::ChooseNext(const mshVertexCache& cache) {
    if (m_count == 0) {
        return nullptr;
    }
    const mshStrip& first = *m_pStrips[0];
    uint32_t best = 0;
    int mostHits = -1;
    bool isBestReversed = false;
    for (uint32_t i = 0; i < m_count; ++i) {
        const mshStrip& strip = *m_pStrips[i];
        if (strip.m_winding != first.m_winding || strip.m_indexCount % 2 != first.m_indexCount % 2) {
            continue;
        }
        mshVertexCache tried = cache;
        for (uint32_t k = 0; k < strip.m_indexCount; ++k) {
            tried.Access(mshVertexCache::kTried, strip.m_pIndices[k]);
        }
        int hitCount = tried.m_hitCount;
        bool isReversed = false;
        if (strip.m_indexCount % 2 == 0) {  // the winding stays the same from the other end
            mshVertexCache triedReversed = cache;
            for (int k = static_cast<int>(strip.m_indexCount) - 1; k >= 0; --k) {
                triedReversed.Access(mshVertexCache::kTried, strip.m_pIndices[k]);
            }
            if (triedReversed.m_hitCount > hitCount) {
                hitCount = triedReversed.m_hitCount;
                isReversed = true;
            }
        }
        hitCount -= cache.m_hitCount;
        if (hitCount > mostHits) {
            mostHits = hitCount;
            best = i;
            isBestReversed = isReversed;
        }
    }
    if (isBestReversed) {
        const mshStrip& strip = *m_pStrips[best];
        for (int i = 0, k = static_cast<int>(strip.m_indexCount) - 1; i < k; ++i, --k) {
            Exchange(strip.m_pIndices[i], strip.m_pIndices[k]);
        }
    }
    if (best != 0) {
        Exchange(m_pStrips[best], m_pStrips[0]);
    }
    return m_pStrips;
}

// ---------------------------------------------------------------------------
// mshTriangleNeighbours
// ---------------------------------------------------------------------------

/** mshTriangleNeighbours::mshTriangleNeighbours @ 0x82135648 | size: 0x170 (was cmOperatorCtor_5648_w) */
mshTriangleNeighbours::mshTriangleNeighbours(int count, const uint16_t* pIndices)
    : m_count(count), m_pIndices(pIndices) {
    m_pMarks = new int32_t[static_cast<uint32_t>(count)];
    m_pEntries = new Entry[static_cast<uint32_t>(count)];
    for (int i = 0; i < count; ++i) {
        for (int32_t& triangle : m_pEntries[i].m_triangle) {
            triangle = -1;
        }
    }
    // For now a bit for each edge whose neighbour is known.
    std::memset(m_pMarks, 0, m_count * sizeof(int32_t));
    for (int triangle = 0; triangle < count; ++triangle) {
        for (int edge = 0; edge < 3; ++edge) {
            if ((m_pMarks[triangle] & (1 << edge)) == 0) {
                FindNeighbour(triangle, edge);
            }
        }
    }
    std::memset(m_pMarks, 0, m_count * sizeof(int32_t));
}

mshTriangleNeighbours::~mshTriangleNeighbours() {
    delete[] m_pMarks;
    delete[] m_pEntries;
}

/** mshTriangleNeighbours::FindNeighbour @ 0x821354D0 | size: 0x178 (was cmOperatorCtor_54D0_wrh) */
void mshTriangleNeighbours::FindNeighbour(int triangle, int edge) {
    constexpr int kAllEdges = 7;
    const int start = GetIndex(triangle, edge);
    const int end = GetIndex(triangle, edge + 1);
    for (int other = triangle + 1; other < m_count; ++other) {
        if (m_pMarks[other] == kAllEdges) {
            continue;
        }
        for (int otherEdge = 0; otherEdge < 3; ++otherEdge) {
            // The neighbour has the edge in the opposite direction.
            if (GetIndex(other, otherEdge) == end && GetIndex(other, otherEdge + 1) == start) {
                m_pEntries[triangle].m_triangle[edge] = other;
                m_pEntries[triangle].m_edge[edge] = otherEdge;
                m_pMarks[triangle] |= 1 << edge;
                m_pEntries[other].m_triangle[otherEdge] = triangle;
                m_pEntries[other].m_edge[otherEdge] = edge;
                m_pMarks[other] |= 1 << otherEdge;
                return;
            }
        }
    }
}

/** mshTriangleNeighbours::CountFree @ 0x82134490 | size: 0xA4 (was atSingleton_4490_2hr) */
int mshTriangleNeighbours::CountFree(int triangle) const {
    int count = 0;
    for (const int32_t neighbour : m_pEntries[triangle].m_triangle) {
        count += IsFree(neighbour);
    }
    return count;
}

/** mshTriangleNeighbours::Follow @ 0x82134538 | size: 0x39C (was atSingleton_4538_h) */
int mshTriangleNeighbours::Follow(int triangle, int edge, int maxIndexCount, int* pTurnCount, bool turnsForFewerFree,
                                  bool turnsAtEnd, int winding, int* pTriangles) {
    *pTurnCount = 0;
    if (m_pMarks[triangle] != 0) {
        return 0;
    }
    m_pMarks[triangle] = 1;
    pTriangles[0] = triangle;
    int  triangleCount = 1;
    int  turnCount = 0;
    bool isReversed = winding == 0;

    // The edges of a triangle that was entered through `from`: the one where a strip goes on, and the other one.
    const auto exitOf = [&](int from) { return (from + (isReversed ? 2 : 1)) % 3; };
    const auto otherOf = [&](int from) { return (from + (isReversed ? 1 : 2)) % 3; };

    int exit = exitOf(edge);
    int current = m_pEntries[triangle].m_triangle[exit];
    int from = m_pEntries[triangle].m_edge[exit];
    for (int indexCount = 3; indexCount < maxIndexCount && IsFree(current); ++indexCount) {
        const Entry& entry = m_pEntries[current];
        const int added = current;
        isReversed = !isReversed;

        exit = exitOf(from);
        const int next = entry.m_triangle[exit];
        const int nextFrom = entry.m_edge[exit];
        const int otherExit = otherOf(from);
        const int other = entry.m_triangle[otherExit];
        const int otherFrom = entry.m_edge[otherExit];

        bool isOtherBetter = !IsFree(next);
        if (!isOtherBetter && turnsForFewerFree && IsFree(other)) {
            const int otherFree = CountFree(other);
            const int nextFree = CountFree(next);
            isOtherBetter = otherFree < nextFree;
            if (otherFree == nextFree) {  // look one triangle further
                const int afterOther = m_pEntries[other].m_triangle[exitOf(otherFrom)];
                const int afterNext = m_pEntries[next].m_triangle[otherOf(nextFrom)];
                isOtherBetter = !IsFree(afterNext) || (IsFree(afterOther) && CountFree(afterOther) < CountFree(afterNext));
            }
        }
        current = next;
        from = nextFrom;
        if (isOtherBetter && turnsAtEnd) {
            current = other;
            from = otherFrom;
            if (IsFree(other)) {
                isReversed = !isReversed;
                ++indexCount;
                ++turnCount;
            }
        }
        pTriangles[triangleCount++] = added;
        m_pMarks[added] = 1;
    }
    for (int i = 0; i < triangleCount; ++i) {
        m_pMarks[pTriangles[i]] = 0;
    }
    *pTurnCount = turnCount;
    return triangleCount;
}

/** mshTriangleNeighbours::WriteIndices @ 0x821348D8 | size: 0x334 (was atSingleton_48D8_2h_48D8_1) */
int mshTriangleNeighbours::WriteIndices(int winding, int triangleCount, const int* pTriangles,
                                        uint16_t* pStrip) const {
    int  indexCount = 0;
    int  from = -1;  // the edge that leads into the triangle
    bool isForward = winding != 0;
    const auto append = [&](int triangle, int corner) {
        pStrip[indexCount++] = static_cast<uint16_t>(GetIndex(triangle, corner));
    };
    for (int i = 0; i < triangleCount; ++i) {
        const int triangle = pTriangles[i];
        const Entry& entry = m_pEntries[triangle];
        const int straightExit = (from + (isForward ? 1 : 2)) % 3;
        int exit = straightExit;
        if (i < triangleCount - 1) {
            for (exit = 0; exit < 3 && entry.m_triangle[exit] != pTriangles[i + 1]; ++exit) {
            }
        }
        if (i == 0) {
            append(triangle, exit + 2);
            append(triangle, isForward ? exit : exit + 1);
            append(triangle, isForward ? exit + 1 : exit);
        } else if (exit == straightExit) {
            append(triangle, from + 2);
        } else {  // the strip turns
            append(triangle, isForward ? from : from + 1);
            append(triangle, from + 2);
            isForward = !isForward;
        }
        isForward = !isForward;
        from = entry.m_edge[exit];
    }
    return indexCount;
}

/** mshTriangleNeighbours::FindStrips @ 0x82135138 | size: 0x394 (was atSingleton_5138) */
void mshTriangleNeighbours::FindStrips(mshStripList& strips, int maxIndexCount, bool turnsForFewerFree,
                                       bool turnsAtEnd, bool alternatesWinding) {
    uint16_t* const indices = new uint16_t[kMaxStripIndexCount + 1];
    int* const triangles = new int[kMaxStripIndexCount + 1];
    std::memset(m_pMarks, 0, m_count * sizeof(int32_t));

    int winding = 1;
    for (;;) {
        // Starts with the triangle that has the fewest free neighbours. Of several, the one with the fewest turns for
        // the length of its strip is taken. Triangles without any free neighbour come last.
        int   leastFree = INT_MAX;
        float leastTurns = 2.0f;
        int   start = 0;
        int   startEdge = 0;
        for (int triangle = 0; triangle < m_count; ++triangle) {
            if (m_pMarks[triangle] != 0) {
                continue;
            }
            int freeCount = CountFree(triangle);
            if (freeCount == 0) {
                freeCount = 4;
            }
            if (freeCount > leastFree) {
                continue;
            }
            for (int edge = 0; edge < 3; ++edge) {
                int turnCount;
                const int triangleCount = Follow(triangle, edge, maxIndexCount, &turnCount, turnsForFewerFree,
                                                 turnsAtEnd, winding, triangles);
                const int indexCount = turnCount + triangleCount + 2;
                const float turns =
                    indexCount == 3 ? 1.0f : static_cast<float>(turnCount) / static_cast<float>(indexCount);
                if (freeCount < leastFree || (freeCount == leastFree && turns < leastTurns)) {
                    leastFree = freeCount;
                    leastTurns = turns;
                    start = triangle;
                    startEdge = edge;
                }
            }
        }
        if (leastFree == INT_MAX) {
            break;
        }

        int turnCount;
        const int triangleCount = Follow(start, startEdge, maxIndexCount, &turnCount, turnsForFewerFree, turnsAtEnd,
                                         winding, triangles);
        for (int i = 0; i < triangleCount; ++i) {
            m_pMarks[triangles[i]] = 1;
        }
        const int indexCount = WriteIndices(winding, triangleCount, triangles, indices);
        mshStrip* const strip = new mshStrip(triangleCount, indexCount);
        strip->m_winding = winding;
        for (int i = 0; i < triangleCount; ++i) {
            strip->m_pTriangles[i] = triangles[i];
        }
        for (int i = 0; i < indexCount; ++i) {
            strip->m_pIndices[i] = indices[i];
        }
        strips.m_pStrips[strips.m_count++] = strip;
        if (alternatesWinding && indexCount % 2 != 0) {
            winding = winding == 0;
        }
    }
    delete[] triangles;
    delete[] indices;
}

/**
 * mshTriangleNeighbours::JoinStrips @ 0x82134E90 | size: 0x228 (was cmOperatorCtor_4E90_w)
 *
 * Triangles without area lead from one strip to the next.
 */
uint32_t mshTriangleNeighbours::JoinStrips(mshStripList& strips, uint16_t** ppIndices) const {
    uint32_t capacity = strips.m_count * 3 + 2;
    for (uint32_t i = 0; i < strips.m_count; ++i) {
        capacity += strips.m_pStrips[i]->m_indexCount;
    }
    uint16_t* const indices = new uint16_t[capacity];
    uint32_t count = 0;
    mshVertexCache cache;
    const auto append = [&](const mshStrip& strip) {
        for (uint32_t i = 0; i < strip.m_indexCount; ++i) {
            indices[count++] = strip.m_pIndices[i];
            cache.Access(mshVertexCache::kUsed, strip.m_pIndices[i]);
        }
    };

    append(*strips.m_pStrips[0]);
    strips.Remove(strips.m_pStrips);
    while (strips.m_count != 0) {
        mshStrip** const next = strips.ChooseNext(cache);
        const mshStrip& strip = **next;
        const uint16_t last = indices[count - 1];
        const uint16_t first = strip.m_pIndices[0];
        if (first != last) {
            indices[count] = last;
            indices[count + 1] = first;
            count += 2;
        }
        if (strip.m_winding != static_cast<int>(~count & 1)) {
            indices[count++] = first;
        }
        append(strip);
        strips.Remove(next);
    }
    *ppIndices = indices;
    return count;
}

// ---------------------------------------------------------------------------

/** mshMakeStrip @ 0x821358B8 | size: 0x128 (was xe_58B8) */
uint32_t mshMakeStrip(int triangleCount, const uint16_t* pIndices, int /*unused1*/, uint16_t** ppStrip,
                      int /*unused2*/) {
    if (triangleCount == 0 || pIndices == nullptr) {
        return 0;
    }
    *ppStrip = nullptr;
    mshTriangleNeighbours neighbours(triangleCount, pIndices);
    mshStripList* const strips = new mshStripList(static_cast<uint32_t>(triangleCount));
    neighbours.FindStrips(*strips, kMaxStripIndexCount, false, true, true);
    const uint32_t indexCount = neighbours.JoinStrips(*strips, ppStrip);
    delete strips;
    return indexCount;
}
