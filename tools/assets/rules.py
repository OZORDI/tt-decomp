"""rules.py: what the pointers in a resource file lead to, where the type of the member does not say it.

One entry for each class, with the member and what it points to. Each follows the constructor that finishes the object
after loading; its address in the game is given. Members without an entry are pointers to one object of their type.

    "T"            one object            "T[n]"     an array; n may use the members of the object
    "T*[n]"        an array of pointers  "text"     characters up to a zero
    "=[n]"         an array of the member's own type
    "none"         set when the game runs; becomes null
    "none[n]"      an array of pointers that are set when the game runs
    "actions"      code of a Flash movie: a number of 16 bits and bytes, up to the end marker
    "@T[n]"        an array of addresses as uint32_t, also with text for T

The rule of a member that is itself an array header of the cloth code (phClothArray) says what the elements are, and that of
an array of addresses what each of them leads to. of(address, class) gives the members of another object. For lists that end with
a marker there are shape_words(address), shape_lines(address) and text_words(address).

Templates have one entry with the name of the template and "<>".

T is a class, or u8, u16, u32, i32, f32. Members that hold an address as uint32_t need an entry too.
"""

import re

POINTERS = {
    # lvlLevel 0x82241C00, lvlLevelPiece 0x82241B30
    "lvlLevel": {"m_pPieces": "lvlLevelPiece*[m_pieceCount]"},
    "lvlLevelPiece": {"m_pReservedAfterSkeleton": "none"},
    # sgPhysicalObject and what it has: 0x8227DB78 (phDemoObject), 0x82243DA0 (archetype)
    "sgPhysicalObject": {"m_pInstance": "rage::phInst", "m_pArchetype": "rage::phArchetype", "m_pObject": "phDemoObject"},
    "phDemoObject": {"m_pInstance": "rage::phInst", "m_pDrawable": "pongDrawable", "m_pTextureDictionary": "rage::pgDictionary<rage::grcTexture>",
                     "m_pMatrixOverride": "none", "m_pSkeleton": "AnimSkeleton", "m_pFrameMatrices": "phMat44[2]"},
    "rage::phInst": {"m_pArchetype": "rage::phArchetype"},
    "rage::phArchetype": {"m_pName": "text", "m_pBound": "rage::phBound"},
    # Bounds: 0x822AFFD8, 0x82291310, 0x82290E50, 0x8229D5D0, 0x822A2668
    "rage::atMap<>": {"m_buckets": "=[m_bucketCount]"},
    "cvCurve<>": {"m_points": "=[m_pointCount]"},
    "cvCurveNurbs<>": {"m_knotSpans": "=[m_knotCount]", "m_knots": "=[m_knotCount]", "m_factors": "f32[m_knotCount - 7]"},   # 0x82230D38
    "rage::phBoundPolyhedron": {"m_pVertices": "phVec4[m_vertexCount]", "m_pWorldVertices": "phVec4[m_vertexCount]",
                                "m_pPolygons": "phPolygon[m_NumPolygons]",
                                "m_pWorldPolygons": "phPolygon[m_NumPolygons]",
                                "m_pListedPolygons": "none", "m_pListedVertices": "none"},
    "rage::phBoundGeometry": {"m_pMaterials": "u32[m_materialCount]"},
    "rage::phBoundGeomCullable": {"m_pTree": "phPolytree"},
    "rage::phBoundComposite": {"m_pChildMatrices": "phMat44[m_maxChildren]", "m_pLastChildMatrices": "phMat44[m_maxChildren]",
                               "m_pOwnMatrices": "phMat44[m_maxChildren]", "m_pChildren": "phBoundRef[m_maxChildren]"},
    "rage::phBoundOTGrid": {"m_pCells": "rage::phBoundOctree[m_cellCountZ * m_cellCountX]"},
    "phBoundRef": {"m_address": "rage::phBound"},
    "phPolytree": {"m_pRoot": "phPolytreeCell", "m_pBound": "rage::phBound", "m_pIndices": "u16[m_indexCount]"},
    # lvlTable 0x82243A68, with the net: 0x823D7E30, 0x823D87B8, 0x8233EDD0, 0x82339BC0, 0x8233A6D8
    "lvlTable": {"m_instances": "u32[2]", "m_pCloths": "rage::environmentCloth", "m_pSphereCollider": "rage::phCollider",
                 "m_pSphereInstance": "rage::phInst", "m_pSphereBound": "rage::phBound", "m_pSphereArchetype": "rage::phArchetype"},
    "rage::phCollider": {"m_pInstance": "rage::phInst", "m_pSleep": "none", "m_pMaxPushInstance": "none",
                         "m_pLastMaxPushInstance": "none"},
    "rage::environmentCloth": {"m_pVtable": "none", "m_pDrawable": "rage::rmcDrawable", "m_pBehavior": "rage::phClothVerletBehavior",
                               "m_pBound": "rage::phBound", "m_pController": "rage::clothController",
                               "m_pInstance": "rage::phClothVerletInst", "m_pArchetype": "rage::phArchetype"},
    "rage::phClothVerletInst": {"m_pReserved": "none"},
    "rage::phClothVerletBehavior": {"m_instances": "none", "m_colliders": "none"},      # 0x823D7FC8 clears both
    "rage::clothController": {"m_pVtable": "none", "m_pCloth": "rage::phVerletCloth", "m_pDrawable": "rage::rmcDrawable",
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
    "rage::phClothPolygonMap": {"m_pCurrent": "u16[m_currentCount]", "m_pStart": "u32[m_startCount]", "m_pReservedArray": "u32[m_reservedCount]"},
    # rmcDrawable 0x8225CAC0, pongDrawable 0x82224AD8
    "rage::rmcDrawable": {"m_pBoneBuffers": "none", "m_pBoneMemory": "none", "m_pBoneMatrices": "none", "m_pPreviousBoneMatrices": "none"},
    "pongDrawable": {"m_pBound": "rage::phBound", "m_pHairComb": "f32[4 * m_hairVertexCount]"},
    # 0x82228AF0
    "pongDrawable::Animation": {"m_pBones": "i32[m_boneCount]"},
    # The map of these animations, 0x82177478, with the node 0x82224A88. Only a map that takes its nodes from a pool sets m_pPool.
    "atStringMap": {"m_pPool": "none", "m_ppBuckets": "atStringMap::Node*[m_bucketCount]"},
    "atStringMap::Node": {"m_pKey": "text", "m_pValue": "pongDrawable::Animation"},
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
    "rage::pgDictionary<rage::grcTexture>": {"m_pHashes": "u32[m_count]", "m_ppEntries": "rage::grcTexture*[m_entryCount]"},
    "D3DResource": {"m_pParent": "none"},
    # Skeletons: 0x82248... AnimSkeleton(map), AnimSkeletonData(map)
    "AnimSkeleton": {"m_rootTransform": "f32[16]", "m_localBones": "AnimLocalBone[m_boneCount]",
                     "m_boneMatrices": "f32[16 * m_boneCount]", "m_poseSlots": "AnimSkeleton::PoseSlot[m_poseCount]"},
    "crSkeletonData": {"m_bones": "crBoneData[m_boneCount]", "m_parentIndices": "i32[m_boneCount]",
                         "m_jointFrames": "f32[16 * m_boneCount]", "m_boneIds": "AnimBoneId[m_boneIdCount]"},
    "AnimSkeleton::PoseSlot": {"m_matrices": "f32[16 * m_count]"},
    # The player 0x82198BA0 and what only he has
    "pongPlayer": {"m_pAccessories": "fxBoneSpringAnim*[m_accessoryCount]"},
    "aiShotMemory": {"m_ai": "none"},
    "fxReticleTexture": {"m_pColor": "f32[4]"},                                                       # 0x823851A8
    "fxReticleGrid": {"m_pFrameColor": "u32", "m_pSelectedTileColor": "u32", "m_pDefaultTileColor": "u32"},     # 0x82385340
    "fxBoneSpringAnimSpring": {"m_pReservedAfterCollider": "rage::phInst", "m_pReservedBeforeFrames": "rage::phBound",
                               "m_pReservedAtEnd": "text"},
    # Two bones, but 0x82198BA0 leaves them at their addresses in the file; nothing reads what comes of them.
    "pongPlayerShaderParams": {"m_pPositiveSource": "none", "m_pNegativeSource": "none"},
    # The creature 0x820C8138 and its type 0x820C30F8
    "pongCreatureType": {"m_clips": "pongAnimationInfo[m_clipCount]", "m_fragType": "rage::fragType",
                         "m_pSkeletonData": "crSkeletonData"},
    "pongCreature": {"m_skinMatrices": "f32[16 * of(m_skeleton, 'AnimSkeleton')['m_boneCount']]", "m_pReservedMemory": "LookAtWanderer",
                     "m_blendShapeController": "u8[4]", "m_pClothObjects": "none[m_clothObjectCapacity]"},
    "pongCreatureInst": {"m_bounds": "=[m_boundCount]"},                                              # 0x820C9090
    "pongHairData": {"m_pReservedAfterVertices": "grcFvf"},
    # 0x820F9DC0. The simulation has its own view of a phVerletCloth.
    "fxCloth": {"m_simulation": "rage::phVerletCloth", "m_skeleton": "none", "m_topology": "none", "m_reservedVertexValues": "none",
                "m_secondCompressWeights": "none", "m_secondLengthScales": "none", "m_compressWeights": "none",
                "m_boneNames": "none", "m_stopEvent": "none", "m_stoppedEvent": "none", "m_startEvent": "none", "m_doneEvent": "none",
                "m_pointOfVertex": "i32[vertices(m_drawable, m_lod, m_model, m_geometry)]",
                "m_vertexOfPoint": "i32[of(m_simulation, 'rage::phVerletCloth')['m_startPositionCount']]",
                "m_pullOffsets": "phVec4[vertices(m_drawable, m_lod, m_model, m_geometry)]",
                "m_maxDistances": "phVec4[vertices(m_drawable, m_lod, m_model, m_geometry)]",
                "m_pullFactors": "phVec4[vertices(m_drawable, m_lod, m_model, m_geometry)]"},
    # 0x820FFBD8 (the group), 0x820FEB38. Init (0x820FF078) looks for the bones by their names.
    "fxHair": {"m_simulation": "rage::phVerletCloth", "m_topology": "rage::phClothTopology", "m_parentBone": "none",
               "m_parentMatrix": "none", "m_parentLocalBone": "none"},
    "fxHair::Segment": {"m_localBone": "none"},
    # 0x8233E848; the sizes of the elements from 0x8233E920
    "rage::phClothTopology": {"m_triangleEdges": "i32[3 * m_count]", "m_edgeTriangles": "i32[2 * m_count]",
                              "m_vertexEdges": "i32[23 * m_count]", "m_triangleVertices": "i32[3 * m_count]"},
    # The breakable type 0x8211BD60, its children 0x82122EC8. The constructor empties the players of events.
    "rage::fragInst": {"m_pType": "rage::fragType", "m_pTypeStub": "none", "m_pCacheEntry": "none"},
    "rage::fragType": {
        "m_pVtable": "none", "m_pName": "text", "m_pCommonDrawable": "rage::fragDrawable", "m_pWholeChild": "rage::fragTypeChild",
        "m_pGroupNames": "@text[m_groupCount]", "m_pGroups": "@rage::fragTypeGroupLayout[m_groupCount]",
        "m_pChildren": "@rage::fragTypeChild[m_childCount]", "m_pArchetype": "rage::phArchetype",
        "m_pDamagedArchetype": "rage::phArchetype", "m_pBound": "rage::phBound", "m_pPristineInertias": "phVec4[m_childCount]",
        "m_pDamagedInertias": "phVec4[m_childCount]", "m_pChildMatrices": "phMat44[m_childCount]",
        "m_pSelfCollisionA": "u8[m_selfCollisionCapacity]", "m_pSelfCollisionB": "u8[m_selfCollisionCapacity]",
        "m_pCollisionEvents": "rage::evtSet", "m_pSkeletons": "AnimSkeleton"},
    "rage::fragTypeChild": {"m_pVtable": "none", "m_pDrawable": "rage::fragDrawable", "m_pDamagedDrawable": "rage::fragDrawable",
                                  "m_pContinuousEvents": "rage::evtSet", "m_pCollisionEvents": "rage::evtSet",
                                  "m_pBreakEvents": "rage::evtSet"},
    "rage::fragDrawable": {"m_pExtraBoundMatrices": "phMat44[m_extraBoundCount]"},
    "rage::evtSet": {"m_pVtable": "none", "m_pEvents": "@rage::evtInstance[m_count]"},
    "rage::evtInstance": {"m_pVtable": "none", "m_pType": "none"},
    "rage::evtPlayerLayout": {"m_pParameterSource": "none", "m_pTimeline": "none", "m_pSet": "none"},
    "rage::evtPlayerLayout::Active": {"m_pEvent": "none"},
    "rage::phAnyArrayLayout": {"m_pItems": "none"},
    # The blender 0x820CE658 with its clips
    "AnimDofList": {"m_elements": "=[m_count]"},
    "pcrAnimEvent": {"m_frames": "=[m_frameCount]", "m_phases": "=[m_phaseCount]"},                   # 0x820DE8A8
    "pcrAnimObserver": {"m_files": "=[m_fileCount]"},                                                 # 0x820CF848
    "pcrAnimObserved": {"m_events": "=[m_eventCount]"},                                               # 0x820CF598
    "FaceClipList": {"m_clips": "=[m_count]"},
    "LocomotionStateAnim::ClipList": {"m_choices": "=[m_count]"},      # 0x820E7350
    "rage::crIKBoneList": {"m_bones": "=[m_count]"},                    # 0x82137940
    "rage::crIKSolverSimple": {"m_lastMatrices": "=[m_matrixCount]"},
    "EmotePath": {"m_x": "f32[m_pointCount]", "m_z": "f32[m_pointCount]"},                            # 0x820EBB50
    "pcrFaceAnimBlender": {"m_reservedAfterIdleFrame": "crBoneData", "m_reservedAfterPostPointClips": "pongCreature"},                         # 0x820C0CA0
    "FaceBlockTable::Entry": {"m_data": "text", "m_reservedAfterData": "ClipPlayer"},                               # 0x820C2CF0
    "pcrJunkSwingBlender": {"m_reservedAfterWaitTime": "text", "m_swings": "=[m_swingCount]"},       # 0x820DCA40
    "pongBlender": {"m_pReservedBeforeSkeleton": "pongCreature"},
    "rage::crAnimPlayer": {"m_reservedAfterFlags": "crSkeletonData"},
    "rage::crAnimWeightSet": {"m_weights": "f32[m_reservedBeforeWeights]"},
    "AnimBoneSlotWeightFilter": {"m_slotOfBone": "i32[of(m_skeleton, 'crSkeletonData')['m_boneCount']]",      # 0x820CEB78
                                 "m_slotWeights": "f32[3]"},
    # Paddles 0x823D4A88 and portraits 0x82316C70 need no entry: their members lead to one object each
    # Bystanders: fxAmbient 0x823875C0, fxAmbAnimSet 0x8237F878, which empties the queue
    "fxAmbient": {"m_pFrameMatrices": "f32[16 * (of(m_pSkeleton, 'AnimSkeleton')['m_boneCount'] if m_pSkeleton else 1)]"},
    "atQueue<>": {"m_values": "none"},
    # Spectators: fxCrowdManager 0x8238AB28, fxCrowdArchetype 0x823864D0, fxCrowdGfx 0x82385730, fxCrowdPlayer 0x82386918
    "rage::xmlNode": {"m_pParent": "none", "m_pNextSibling": "none", "m_pFirstChild": "none"},
    "fxCrowdManager": {"m_pReservedAfterOrders": "none"},
    "aRandomizer": {"m_pItems": "i32[m_capacity]"},
    "fxCrowdGfx": {"m_pFrameMatrices": "f32[16 * m_boneCount]", "m_pShaders": "none", "m_pGeometries": "none", "m_pVisibleSlots": "none"},
    "fxCrowdPlayer": {"m_pCurrent": "none", "m_pNext": "none"},
    # Flash movies: swfFILE 0x823F9EA0, swfOBJECT::Fixup 0x824037F8, swfFRAME 0x82405E90
    "rage::swfFILE": {"m_ppObjects": "rage::swfOBJECT*[m_objectCount]"},
    "rage::swfEXPORTMAP": {"m_ppBuckets": "rage::swfEXPORTMAP::Entry*[m_bucketCount]"},                # 0x823FA0B0
    "rage::swfSPRITE": {"m_pFrames": "rage::swfFRAME[m_frameCount]", "m_pInstance": "none"},          # 0x82403758
    "rage::swfCMD_DoAction": {"m_pActions": "actions"},
    "rage::swfCMD_DoInitAction": {"m_pActions": "actions"},
    "rage::swfCMD_PlaceObject2": {"m_pMatrix": "i16[2 + 2 * (m_flags & 1) + (m_flags & 2)]"},         # 0x824086E0
    "rage::swfCMD_PlaceObject2ClipEvent": {"m_pHandlers": "rage::swfEVENTHANDLER[m_handlerCount]"},   # 0x82408758
    "rage::swfEVENTHANDLER": {"m_pActions": "actions"},
    "rage::swfFONT": {"m_pGlyphs": "none", "m_pCharacters": "u16[m_glyphCount]", "m_pAdvances": "f32[m_glyphCount]"},     # 0x82405D28
    "rage::swfFONTSHEET": {"m_ppTextures": "rage::grcTexture*[m_textureCount]", "m_pTextureIndices": "u8"},  # 0x82405C28
    "rage::swfTEXT": {"m_pRecords": "i16[text_words(m_pRecords)]"},                                   # 0x82404340
    "rage::swfGRADIENT": {"m_pRatios": "u8[m_count]", "m_pColors": "u32[m_count]"},
    "rage::swfSHAPE": {"m_pFills": "rage::swfFILLSTYLE[m_fillCount]", "m_pCommands": "u32[shape_words(m_pCommands)]",
                       "m_pLines": "rage::swfLINESTYLE[shape_lines(m_pCommands)]"},                    # 0x82407378, 0x82406C58
    "rage::swfBUTTON": {"m_pRecords": "rage::swfBUTTON::Record[m_recordCount]",                       # 0x82407AA0
                        "m_pActions": "rage::swfBUTTON::Action[m_actionCount]"},
    "rage::swfBUTTON::Action": {"m_pActions": "actions"},
}

# Objects that are shorter in a file than their class: a texture is a D3DResource without what only surfaces have. Textures
# in the files are 0x30 bytes apart, and the library code 0x82357E68 reads up to +0x27.
SIZES = {"D3DResource": 0x28}

# Classes that end with a text of any length: the object goes on behind the end of the class.
TAILS = {"rage::swfFONT": "m_name", "fxHair::Segment": "m_boneName"}

# The host's library keeps these in another form, so they are empty there, which is all bits zero. The only ones in the files are
# the names in rage::mfMotionClip, which no code reads.
EMPTY_ON_HOST = ("std::string",)

# How large the converted file may be, compared with the original. The game reads most files into a buffer that was made for the
# largest original; the host makes it a quarter larger (hostResource_GetMemorySize).
LARGEST = 5 / 4
# rage_LoadBuild takes memory with the size in the file, so these may have any size.
ANY_SIZE = ("rage::swfFILE",)
# rage_ReloadBuild compares the size with that of the buffer in the game's settings.
ORIGINAL_SIZE = ("pongPaddle",)


def may_have_size(root, size, original):
    return root in ANY_SIZE or size <= original * (1 if root in ORIGINAL_SIZE else LARGEST)

# The class that an object really has: a number in it, and the class for each number.
_BOUNDS = {0: "Sphere", 1: "Capsule", 2: "Box", 3: "Geometry", 4: "Octree", 5: "Quadtree", 6: "OTGrid", 7: "Ribbon", 8: "Surface",
           9: "Composite", 13: "TaperedCapsule"}
_CHANNELS = {1: "RawFloat", 2: "RawVector3", 3: "RawQuaternion", 4: "StaticFloat", 5: "CurveFloat", 6: "QuantizeFloat", 7: "RawInt",
             8: "RawBool", 9: "StaticQuaternion"}
CLASSES = {
    "rage::phBound": ("m_type", {k: "rage::phBound" + v for k, v in _BOUNDS.items()}),                # 0x8228DBC0
    "rage::phArchetype": ("m_type", {0: "rage::phArchetype", 1: "rage::phArchetypePhys", 2: "rage::phArchetypeDamp"}),
    "rage::grcTexture": ("m_resourceType", {0: "rage::grcTextureXenon", 2: "rage::grcTextureReference"}),               # 0x8215FCB0
    "rage::grmModel": ("0", {0: "rage::grmModelGeom"}),                                                           # 0x820F4CF0
    "rage::grmShader": ("m_flags >> 10", {0: "rage::grmShaderBasic", 2: "rage::grmShaderFx"}),                          # 0x820F7190
    "pcrAnimEvent": ("m_kind", {0: "pcrAnimEventFootContact", 1: "pcrAnimEventFootScuff", 2: "pcrAnimEventFootStep",
                                3: "pcrAnimEventFootStomp", 4: "pcrAnimEventMsg", 5: "pcrAnimEventMsg_s"}),        # 0x820DEB38
    "pcrSwingMissRange": ("m_type", {0: "pcrSwingMissRangeSphere", 1: "pcrSwingMissRangeHeading"}),
    "pongLookAtDriver": ("m_type", {0: "pongSkelLookAtDriver", 1: "pongBlendLookAtDriver"}),          # 0x820C9D98
    "LocomotionState": ("m_kind", {0: "LocomotionStateAnim", 1: "LocomotionStateMf"}),                # 0x820E33A0
    "rage::crIKSolverBase": ("m_kind", {0: "rage::crIKSolverSimpleSpine", 1: "rage::crIKSolverSimpleHead",
                                        2: "rage::crIKSolverGleicherLimb", 3: "rage::crIKSolverIterativeLimb"}),   # 0x82136330
    "rage::mfHierarchy": ("0", {0: "rage::mfHierarchyRAGE"}),
    "rage::crAnimDof": ("m_kind", {0: "rage::crAnimDofVector3", 1: "rage::crAnimDofQuaternion", 2: "rage::crAnimDofFloat"}),
    "rage::crAnimChannel": ("m_type", {k: "rage::crAnimChannel" + v for k, v in _CHANNELS.items()}),                  # 0x82245278
    "rage::swfOBJECT": ("m_type", {0: "rage::swfFILE", 1: "rage::swfSHAPE", 2: "rage::swfSPRITE", 3: "rage::swfBUTTON", 4: "rage::swfBITMAP",
                                   5: "rage::swfFONT", 6: "rage::swfTEXT", 7: "rage::swfEDITTEXT"}),   # 0x824037F8
    "rage::swfCMD": ("m_type", {0: "rage::swfCMD_PlaceObject2", 1: "rage::swfCMD_PlaceObject2ClipEvent", 2: "rage::swfCMD_RemoveObject2",
                                3: "rage::swfCMD_DoAction", 4: "rage::swfCMD_DoInitAction"}),         # 0x82405E90
}


def without_member(classes):
    """The rules whose class or member is not there (any more), for example after a member got another name."""
    members = {}
    for name, c in classes.items():
        found = members.setdefault(name, set())
        found |= {m["name"] for m in c["members"]}
        members.setdefault(name.partition("<")[0] + "<>", set()).update(found)
    wanted = [(owner, member) for owner, rule in POINTERS.items() for member in rule] + list(TAILS.items())
    wanted += [(owner, None) for owner in [*SIZES, *ANY_SIZE, *ORIGINAL_SIZE]]
    for owner, (field, names) in CLASSES.items():
        wanted += [(owner, None if field.isdigit() else field.split()[0]), *((name, None) for name in names.values())]

    def all_of(name):
        """With the members of the bases."""
        found = set()
        for other in [n for n in classes if n == name or n.partition("<")[0] + "<>" == name]:
            for m in classes[other]["members"]:
                found |= all_of(m["type"][1]) if m["name"] in ("(base)", "") else {m["name"], (m["name"], m["type"][-1])}
        return found
    for owner, rule in POINTERS.items():
        own = all_of(owner)
        for member, text in rule.items():
            count = re.sub(r"'[^']*'", "", text.partition("[")[2])
            # The elements of a phClothArray are counted by itself.
            own_words = set() if (member, "rage::phClothArray") in own else set(re.findall(r"\bm_\w+", count))
            others = set(re.findall(r"'(m_\w+)'", text))
            wanted += [(owner, word) for word in own_words if word not in own and word not in members.get(owner, ())]
            wanted += [(owner, word) for word in others if word not in set().union(*members.values())]
    return [
            f"{owner}.{member}" if member else owner for owner, member in wanted
            if owner not in members or member and member not in members[owner]]

# Nodes of a tree that the game does not reach, because it builds the tree again from another list (Resource.missed). The map
# of an event file has only the clips that the character has; the others stay behind with their events. 0x820CF0F0
UNREGISTERED = ("pcrAnimObserved",)
