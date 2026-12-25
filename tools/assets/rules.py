"""rules.py: what the pointers in a resource file lead to, where the type of the member does not say it.

One entry for each class, with the member and what it points to. Each follows the constructor that finishes the object
after loading; its address in the game is given. Members without an entry are pointers to one object of their type.

    "T"            one object            "T[n]"     an array; n may use the members of the object
    "T*[n]"        an array of pointers  "text"     characters up to a zero
    "none"         set when the game runs; becomes null

The rule of a member that is itself an array header of the cloth code (phClothArray) says what the elements are, and that of
an array of addresses what each of them leads to. of(address, class) gives the members of another object.

T is a class, or u8, u16, u32, i32, f32. Members that hold an address as uint32_t need an entry too.
"""

POINTERS = {
    # lvlLevel 0x82241C00, lvlLevelPiece 0x82241B30
    "lvlLevel": {"m_pPieces": "lvlLevelPiece*[m_pieceCount]"},
    "lvlLevelPiece": {"m_pReservedAfterSkeleton": "none"},
    # sgPhysicalObject and what it has: 0x8227DB78 (phDemoObject), 0x82243DA0 (archetype)
    "sgPhysicalObject": {"m_pInstance": "rage::phInst", "m_pArchetype": "rage::phArchetype", "m_pObject": "phDemoObject"},
    "phDemoObject": {"m_pInstance": "rage::phInst", "m_pDrawable": "pongDrawable", "m_pTextureDictionary": "grcTextureDictionary",
                     "m_pMatrixOverride": "none", "m_pCloth": "none", "m_pFrameMatrices": "phMat44[2]"},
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
    # lvlTable 0x82243A68, with the net: 0x823D7E30, 0x823D87B8, 0x8233EDD0, 0x82339BC0, 0x8233A6D8
    "lvlTable": {"m_instances": "u32[2]", "m_pCloths": "environmentClothLayout", "m_pSphereCollider": "rage::phCollider",
                 "m_pSphereInstance": "rage::phInst", "m_pSphereBound": "rage::phBound", "m_pSphereArchetype": "rage::phArchetype"},
    "rage::phCollider": {"m_pInstance": "rage::phInst", "m_pSleep": "none", "m_pMaxPushInstance": "none",
                         "m_pLastMaxPushInstance": "none"},
    "environmentClothLayout": {"m_pVtable": "none", "m_pDrawable": "rage::rmcDrawable", "m_pBehavior": "rage::phClothVerletBehavior",
                               "m_pBound": "rage::phBound", "m_pController": "clothControllerLayout",
                               "m_pInstance": "rage::phClothVerletInst", "m_pArchetype": "rage::phArchetype"},
    "rage::phClothVerletInst": {"m_pReserved": "none"},
    "rage::phClothVerletBehavior": {"m_instances": "none", "m_colliders": "none"},      # 0x823D7FC8 clears both
    "clothControllerLayout": {"m_pVtable": "none", "m_pCloth": "rage::phVerletCloth", "m_pDrawable": "rage::rmcDrawable",
                              "m_pPointOfVertex": "i32[vertices(m_pDrawable, m_lod, m_model, m_geometry)]",
                              "m_pVertexOfPoint": "i32[of(m_pCloth, 'rage::phVerletCloth')['m_startPositionCount']]",
                              "m_pPullOffsets": "phVec4[vertices(m_pDrawable, m_lod, m_model, m_geometry)]",
                              "m_pMaxDistances": "phVec4[vertices(m_pDrawable, m_lod, m_model, m_geometry)]",
                              "m_pPullFactors": "phVec4[vertices(m_pDrawable, m_lod, m_model, m_geometry)]"},
    "rage::phVerletCloth": {"m_pInst": "rage::phInst", "m_pEdgeVertices": "i32[2 * m_edgeVertexCount]",
                            "m_pStartPositions": "phVec4[m_startPositionCount]", "m_pPositions": "phVec4[m_vertexCapacity]",
                            "m_pLastPositions": "phVec4[m_lastPositionCapacity]", "m_pPolygonOfVertex": "rage::phClothPolygonMap",
                            "m_pEdges": "rage::phVerletEdge[m_storedEdgeCount]",
                            "m_pSecondEdges": "rage::phVerletEdge[m_secondEdgeCount]",
                            "m_pEdgeRangeIndices": "i32[m_edgeRangeIndexCount]", "m_pPartMotions": "phMat44[m_partMotionCount]",
                            "m_pMotionOfPart": "i32[m_motionOfPartCount]", "m_collisionParts": "i32[m_count]",
                            "m_verticesOfPart": "rage::phClothArray[m_count]", "m_edgeRanges": "i32[m_count]"},
    "rage::phClothArray": {"m_pElements": "i32[m_count]"},              # in m_verticesOfPart
    "rage::phClothPolygonMap": {"m_pCurrent": "u16[m_currentCount]", "m_pStart": "u32[m_startCount]", "m_unk10": "u32[m_unk14]"},
    # rmcDrawable 0x8225CAC0, pongDrawable 0x82224AD8
    "rage::rmcDrawable": {"m_pBoneBuffers": "none", "m_pBoneMemory": "none", "m_pBoneMatrices": "none", "m_pPreviousBoneMatrices": "none"},
    "pongDrawable": {"m_pBound": "rage::phBound"},
    # 0x82228AF0
    "pongDrawable::Animation": {"m_pBones": "i32[m_boneCount]"},
    # grmModelGeom 0x820F1ED8. With more than one part there is a sphere for all and one for each.
    "rage::grmModel": {"m_pGeometries": "grmGeometry[m_geometryCount]", "m_pShaderIndices": "u16[m_geometryCount]",
                 "m_pSpheres": "grcVector4[m_geometryCount + 1 if m_geometryCount > 1 else 1]"},
    "grmGeometry": {"m_pDeclaration": "none", "m_pExportDeclaration": "none"},
    "grmGeometryBuffers": {"m_pBones": "u16[m_boneCount]"},
    "grcVertexBuffer": {"m_pMemory": "none", "m_pCursor": "none", "m_pLocked": "none"},
    "grcIndexBuffer": {"m_pMemory": "none", "m_pLocked": "none"},
    # grmEdgeModel: no address of its own, inline
    "rage::grmEdgeModel": {"m_pPackets": "rage::grmEdgeModel::Packet[m_packetCount]"},
    "rage::grmEdgeModel::Packet": {"m_pVertices": "rage::grmEdgeModel::Vertex[m_vertexCount]",
                             "m_pTriangles": "rage::grmEdgeModel::Triangle[m_triangleCount]", "m_pEdges": "rage::grmEdgeModel::Edge[m_edgeCount]"},
    # Shaders: 0x820F05F8, 0x820F6210, 0x820F3010
    "grcEffect": {"m_pEffect": "none", "m_pName": "none"},
    "rage::grmShader": {"m_pNext": "none"},
    "grcTextureDictionary": {"m_pHashes": "u32[m_count]", "m_ppTextures": "rage::grcTexture*[m_textureCount]"},
    "D3DResource": {"m_pParent": "none"},
    # Skeletons: 0x82248... AnimSkeleton(map), AnimSkeletonData(map)
    "AnimSkeleton": {"m_rootTransform": "f32[16]", "m_localBones": "AnimLocalBone[m_boneCount]",
                     "m_boneMatrices": "f32[16 * m_boneCount]", "m_poseSlots": "AnimSkeleton::PoseSlot[m_poseCount]"},
    "crSkeletonData": {"m_bones": "crBoneData[m_boneCount]", "m_parentIndices": "i32[m_boneCount]",
                         "m_jointFrames": "f32[16 * m_boneCount]", "m_boneIds": "AnimBoneId[m_boneIdCount]"},
}

# Objects that are shorter in a file than their class: a texture is a D3DResource without what only surfaces have. Textures
# in the files are 0x30 bytes apart, and the library code 0x82357E68 reads up to +0x27.
SIZES = {"D3DResource": 0x28}

# The class that an object really has: a number in it, and the class for each number.
_BOUNDS = {0: "Sphere", 1: "Capsule", 2: "Box", 3: "Geometry", 4: "Octree", 5: "Quadtree", 6: "OTGrid", 7: "Ribbon", 8: "Surface",
           9: "Composite"}
_CHANNELS = {1: "RawFloat", 2: "RawVector3", 3: "RawQuaternion", 4: "StaticFloat", 5: "CurveFloat", 6: "QuantizeFloat", 7: "RawInt",
             8: "RawBool", 9: "StaticQuaternion"}
CLASSES = {
    "rage::phBound": ("m_type", {k: "rage::phBound" + v for k, v in _BOUNDS.items()}),                # 0x8228DBC0
    "rage::phArchetype": ("m_type", {0: "rage::phArchetype", 1: "rage::phArchetypePhys", 2: "rage::phArchetypeDamp"}),
    "rage::grcTexture": ("m_resourceType", {0: "rage::grcTextureXenon", 2: "rage::grcTextureReference"}),               # 0x8215FCB0
    "rage::grmModel": ("0", {0: "rage::grmModelGeom"}),                                                           # 0x820F4CF0
    "rage::grmShader": ("m_flags >> 10", {0: "rage::grmShaderBasic", 2: "rage::grmShaderFx"}),                          # 0x820F7190
    "rage::crAnimChannel": ("m_type", {k: "rage::crAnimChannel" + v for k, v in _CHANNELS.items()}),                  # 0x82245278
}
