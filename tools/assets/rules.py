"""rules.py: what the pointers in a resource file lead to, where the type of the member does not say it.

One entry for each class, with the member and what it points to. Each follows the constructor that finishes the object
after loading; its address in the game is given. Members without an entry are pointers to one object of their type.

    "T"            one object            "T[n]"     an array; n may use the members of the object
    "T*[n]"        an array of pointers  "text"     characters up to a zero
    "none"         set when the game runs; becomes null

T is a class, or u8, u16, u32, i32, f32. Members that hold an address as uint32_t need an entry too.
"""

POINTERS = {
    # lvlLevel 0x82241C00, lvlLevelPiece 0x82241B30
    "lvlLevel": {"m_pPieces": "lvlLevelPiece*[m_pieceCount]"},
    "lvlLevelPiece": {"m_unk84": "none"},
    # sgPhysicalObject and what it has: 0x8227DB78 (phDemoObject), 0x82243DA0 (archetype)
    "sgPhysicalObject": {"m_pInstance": "rage::phInst", "m_pArchetype": "rage::phArchetype", "m_pObject": "phDemoObject"},
    "phDemoObject": {"m_pInstance": "rage::phInst", "m_pDrawable": "pongDrawable", "m_pTextureDictionary": "grcTextureDictionary",
                     "m_pMatrixOverride": "none", "m_pCloth": "none", "m_pFrameMatrices": "f32[16 * 4]"},
    "rage::phInst": {"m_pArchetype": "rage::phArchetype"},
    "rage::phArchetype": {"m_pName": "text", "m_pBound": "rage::phBound"},
    # Bounds: 0x822AFFD8, 0x82291310, 0x82290E50, 0x8229D5D0, 0x822A2668
    "rage::phBoundPolyhedron": {"m_pVertices": "phVec4[m_vertexCount]", "m_pWorldVertices": "phVec4[m_vertexCount]",
                                "m_pPolygons": "phPolygonLayout[m_polygonCount]",
                                "m_pWorldPolygons": "phPolygonLayout[m_polygonCount]",
                                "m_pListedPolygons": "none", "m_pListedVertices": "none"},
    "rage::phBoundGeometry": {"m_pMaterials": "u32[m_materialCount]"},
    "rage::phBoundGeomCullable": {"m_pTree": "phPolytree"},
    "rage::phBoundComposite": {"m_pChildMatrices": "phMat44[m_maxChildren]", "m_pLastChildMatrices": "phMat44[m_maxChildren]",
                               "m_pOwnMatrices": "phMat44[m_maxChildren]", "m_pChildren": "phBoundRef[m_maxChildren]"},
    "rage::phBoundOTGrid": {"m_pCells": "rage::phBoundOctree[m_cellCountZ * m_cellCountX]"},
    "phBoundRef": {"m_address": "rage::phBound"},
    "phPolytree": {"m_pRoot": "phPolytreeCell", "m_pBound": "rage::phBound", "m_pIndices": "u16[m_indexCount]"},
    # rmcDrawable 0x8225CAC0, pongDrawable 0x82224AD8
    "rmcDrawable": {"m_pBoneBuffers": "none", "m_pBoneMemory": "none", "m_pBoneMatrices": "none", "m_pPreviousBoneMatrices": "none"},
    "pongDrawable": {"m_pBound": "rage::phBound"},
    # 0x82228AF0
    "pongDrawable::Animation": {"m_pBones": "i32[m_boneCount]"},
    # grmModelGeom 0x820F1ED8. With more than one part there is a sphere for all and one for each.
    "grmModel": {"m_pGeometries": "grmGeometry[m_geometryCount]", "m_pShaderIndices": "u16[m_geometryCount]",
                 "m_pSpheres": "grcVector4[m_geometryCount + 1 if m_geometryCount > 1 else 1]"},
    "grmGeometry": {"m_pDeclaration": "none", "m_pExportDeclaration": "none"},
    "grmGeometryBuffers": {"m_pBones": "u16[m_boneCount]"},
    "grcVertexBuffer": {"m_pMemory": "none", "m_pCursor": "none", "m_pLocked": "none"},
    "grcIndexBuffer": {"m_pMemory": "none", "m_pLocked": "none"},
    # grmEdgeModel: no address of its own, inline
    "grmEdgeModel": {"m_pPackets": "grmEdgeModel::Packet[m_packetCount]"},
    "grmEdgeModel::Packet": {"m_pVertices": "grmEdgeModel::Vertex[m_vertexCount]",
                             "m_pTriangles": "grmEdgeModel::Triangle[m_triangleCount]", "m_pEdges": "grmEdgeModel::Edge[m_edgeCount]"},
    "grmShaderVar": {"m_pRows": "f32[16]"},
    # Shaders: 0x820F05F8, 0x820F6210, 0x820F3010
    "grcEffect": {"m_pEffect": "none", "m_pName": "none"},
    "grmShader": {"m_pNext": "none"},
    "grcTextureDictionary": {"m_pHashes": "u32[m_count]", "m_ppTextures": "grcTexture*[m_textureCount]"},
    "D3DResource": {"m_pParent": "none"},
    # Skeletons: 0x82248... AnimSkeleton(map), AnimSkeletonData(map)
    "AnimSkeleton": {"m_rootTransform": "f32[16]", "m_localBones": "AnimLocalBone[m_boneCount]",
                     "m_boneMatrices": "f32[16 * m_boneCount]", "m_poseSlots": "AnimSkeleton::PoseSlot[m_poseCount]"},
    "AnimSkeletonData": {"m_bones": "AnimBone[m_boneCount]", "m_parentIndices": "i32[m_boneCount]",
                         "m_jointFrames": "f32[16 * m_boneCount]", "m_boneIds": "AnimBoneId[m_boneIdCount]"},
}

# The class that an object really has: a number in it, and the class for each number.
_BOUNDS = {0: "Sphere", 1: "Capsule", 2: "Box", 3: "Geometry", 4: "Octree", 5: "Quadtree", 6: "OTGrid", 7: "Ribbon", 8: "Surface",
           9: "Composite"}
_CHANNELS = {1: "RawFloat", 2: "RawVector", 3: "RawQuaternion", 4: "StaticFloat", 5: "CurveFloat", 6: "QuantizeFloat", 7: "RawInt",
             8: "RawBool", 9: "StaticQuaternion"}
CLASSES = {
    "rage::phBound": ("m_type", {k: "rage::phBound" + v for k, v in _BOUNDS.items()}),                # 0x8228DBC0
    "rage::phArchetype": ("m_type", {0: "rage::phArchetype", 1: "rage::phArchetypePhys", 2: "rage::phArchetypeDamp"}),
    "grcTexture": ("m_resourceType", {0: "grcTextureXenon", 2: "grcTextureReference"}),               # 0x8215FCB0
    "grmModel": ("0", {0: "grmModelGeom"}),                                                           # 0x820F4CF0
    "grmShader": ("m_flags >> 10", {0: "grmShaderBasic", 2: "grmShaderFx"}),                          # 0x820F7190
    "AnimChannel": ("m_type", {k: "AnimChannel" + v for k, v in _CHANNELS.items()}),                  # 0x82245278
}

# Members of a union, chosen by the object that holds it: class -> function(members) -> names of the members to convert.
UNIONS = {
    # 0x820F6210: the type is a grcEffect::VarType, 6 = texture, 8 and 9 = matrices
    "grmShaderVar": lambda o: ["m_pTexture"] if o["m_type"] == 6 else ["m_pRows"] if o["m_type"] in (8, 9) else ["m_floats"],
}
