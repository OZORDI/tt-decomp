/**
 * grm_edge_model.hpp — The edges of a model, for shadow volumes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/data/dat_base.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiStreamBuf.h"

namespace rage { struct ResourceMap; }
using grcResourceMap = rage::ResourceMap;

namespace rage {

/** Edges and the triangles that they separate, in packets of limited size. [vtable @ 0x8206A070] 60 bytes. */
class grmEdgeModel : public rage::datBase {
public:
    static constexpr int kMaxPackets = 256;
    /** Of edges, of triangles and of vertices. */
    static constexpr int kMaxPacketSize = 996;

    struct Vertex {
        float   m_position[4] = {};    // +0x00
        int32_t m_bone        = 0;     // +0x10
        int32_t m_padding[3]  = {};    // +0x14
    };
    struct Triangle {
        int16_t m_vertices[3] = {-1, -1, -1};    // +0x00
        int16_t m_isOwned     = 1;               // +0x06  1 = no earlier packet has this triangle
    };
    struct Edge {
        int16_t m_vertices[2]  = {-1, -1};    // +0x00
        int16_t m_triangles[2] = {-1, -1};    // +0x04  the second one is -1 at a border
    };
    struct Packet {
        Packet();
        ~Packet();
        /** @ 0x82376130 */
        Packet& operator=(const Packet& other);

        Vertex*   m_pVertices;        // +0x00
        Triangle* m_pTriangles;       // +0x04
        Edge*     m_pEdges;           // +0x08
        uint32_t  m_reservedArray;    // +0x0C  only cleared; named by its place behind the arrays
        int32_t   m_vertexCount;      // +0x10
        int32_t   m_triangleCount;    // +0x14
        int32_t   m_edgeCount;        // +0x18
        uint32_t  m_reservedCount;    // +0x1C  only cleared; named by its place behind the counts
    };

    grmEdgeModel() : m_pPackets(nullptr), m_packetCount(0) {}
    /** For an object in a resource file. */
    explicit grmEdgeModel(const grcResourceMap& map);
    virtual ~grmEdgeModel();    // [0] @ 0x82375DB8

    /** Loads an *.em file, in text or in binary form. Returns null if it is neither. The name can have up to 39
     *  characters. @ 0x82375F40 */
    static grmEdgeModel* Create(fiStream* pStream, const char* pName);

    /** Reads the edges and divides them into packets. The alternate allocator of the thread is selected
     *  afterwards. @ 0x823764A0 */
    void Load(rage::fiBaseTokenizer& tokenizer);

    bool    m_bIsOptimized;    // +0x04  from the file
    Packet* m_pPackets;        // +0x08
    int32_t m_packetCount;     // +0x0C
    char    m_name[40];        // +0x10
    int32_t m_boneCount;       // +0x38

private:
    /** Moves an array of packets of an object in a resource file, and the arrays in them. */
    static void PlacePackets(const grcResourceMap& map, Packet*& pPackets, int count);    // @ 0x82378118
};

}  // namespace rage

using rage::grmEdgeModel;
