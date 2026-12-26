/**
 * gd_cr_data.hpp - the model, animations and attachments of a character
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Read from an XML file per character. Offsets are PPC32 offsets.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "game/player/pong_player.hpp"
#include "xml_data_node.hpp"
#include "xml_tree.hpp"

struct AnimSkeleton;
namespace rage {
class rmcDrawable;
}
using rage::rmcDrawable;
struct phMat44;

/** A prop that is fixed to a bone (vtable @ 0x8203D6B4, 0x50 bytes). */
struct gdCrAttachmentData : rage::xmlNodeStruct {
    char*    m_propName = nullptr;   // +0x10  XML PropName
    char*    m_boneName = nullptr;   // +0x14  XML BoneName
    uint8_t  m_paddingAfterBoneName[8];  // +0x18
    vec3     m_eulers;               // +0x20  XML Eulers
    vec3     m_offset;               // +0x30  XML Offset
    uint16_t m_boneId = 0;           // +0x40
    uint8_t  m_localDotBone = 0;    // +0x42  XML LocalDotBone
    uint8_t  m_paddingAfterLocalDotBone[13];  // +0x43

    static rage::xmlNodeStruct* Create();                 // @ 0x821D0648

    gdCrAttachmentData();
    ~gdCrAttachmentData() override;               // [0]  @ 0x821D0168
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x821D06F8
    void AddValues() override;               // [21] @ 0x821D0740
    const char* GetTypeName() const override;     // [22] @ 0x821D0638

    void PostLoadCreature(const AnimSkeleton* skeleton);                               // @ 0x821D0810
    void GetBoneMatrix(phMat44* outMatrix, const AnimSkeleton* skeleton) const;         // @ 0x821D0A30
    /** Place of the prop in the space of the skeleton. @ 0x821D0880 */
    void GetPropMatrix(phMat44* outMatrix, const AnimSkeleton* skeleton) const;
};

/** A character (vtable @ 0x8203D71C, 0x170 bytes). */
struct gdCrData : rage::xmlNodeStruct {
    static constexpr int kLodCount = 2;
    static constexpr int kMaxVariations = 5;
    static constexpr int kRequiredVariations = 2;

    enum Attachment {
        ATTACHMENT_PADDLE,
        ATTACHMENT_BALL,
        ATTACHMENT_HEAD,
        ATTACHMENT_NECK,
        ATTACHMENT_ANKLE_L,
        ATTACHMENT_ANKLE_R,
        ATTACHMENT_TOE_L,
        ATTACHMENT_TOE_R,
        ATTACHMENT_COUNT,
    };

    /** Names that are freed with the object, the last one first. */
    struct ModelNames {
        char* m_names[kLodCount][kMaxVariations];

        ~ModelNames();                            // expanded inline
        char* (&operator[](int lod))[kMaxVariations] { return m_names[lod]; }
        char* const (&operator[](int lod) const)[kMaxVariations] { return m_names[lod]; }
    };
    struct BlendShapes {
        char* m_names[kMaxVariations];

        ~BlendShapes();                           // @ 0x821D17E8
        char*& operator[](int variation) { return m_names[variation]; }
        char* const& operator[](int variation) const { return m_names[variation]; }
    };

    ModelNames m_modelNames;              // +0x10  XML ModelNameLod%dVar%d
    int32_t  m_variationCount;            // +0x38
    int32_t  m_facialAnimType;            // +0x3C  XML FacialAnimType
    vec3     m_modelColors[kMaxVariations];  // +0x40  XML ModelVar%dColor, -1 when missing
    BlendShapes m_blendShapes;            // +0x90  XML BlendShape%d
    XmlTree  m_blendTargets[kMaxVariations];  // +0xA4  read from the files m_blendShapes
    char*    m_paddleAssetName;           // +0xF4  XML PaddleAssetName
    float    m_skelScale;                 // +0xF8  XML SkelScale
    float    m_rootPosY;                  // +0xFC  XML RootPosY
    float    m_characterHeight;           // +0x100  XML CharacterHeight
    uint8_t  m_bFacingDownNegZ;           // +0x104  XML FacingDownNegZ
    uint8_t  m_hasFaceRig[kLodCount][kMaxVariations];  // +0x105  XML HasFaceRigLod%dVar%d
    char*    m_feIdleAnim;                // +0x110  XML FEIdleAnim
    char*    m_feReadyAnim;               // +0x114  XML FEReadyAnim
    char*    m_cvIdleAnim;                // +0x118  XML CVIdleAnim
    char*    m_standingHeadLookAtPoses;   // +0x11C  XML StandingHeadLookAtPoseArrayName
    char*    m_standingFaceLookAtPoses;   // +0x120  XML StandingFaceLookAtPoseArrayName
    char*    m_readyHeadLookAtPoses;      // +0x124  XML ReadyHeadLookAtPoseArrayName
    char*    m_readyFaceLookAtPoses;      // +0x128  XML ReadyFaceLookAtPoseArrayName
    float    m_referenceStoopPitch;       // +0x12C  XML ReferenceStoopPitch
    float    m_ceilingVStooping;          // +0x130  XML CeilingVStooping
    float    m_floorVStooping;            // +0x134  XML FloorVStooping
    float    m_warpVStooping;             // +0x138  XML WarpVStooping
    float    m_neckTranslateYAdj;         // +0x13C  XML NeckTranslateYAdj
    float    m_neckTranslateZAdj;         // +0x140  XML NeckTranslateZAdj
    gdCrAttachmentData* m_attachments[ATTACHMENT_COUNT];  // +0x144
    uint8_t  m_paddingAfterAttachments[0x0C];  // +0x164

    gdCrData();                                   // @ 0x821D01D0
    ~gdCrData() override;                         // [0]  @ 0x821D03C0, body 0x821D0410
    void PostLoadChildren() override;             // [3]  @ 0x821D1398
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x821D0B58
    void AddValues() override;               // [21] @ 0x821D1038
    const char* GetTypeName() const override;     // [22] @ 0x821D0AE0

    void LoadBlendTargets();                      // @ 0x821D0BA0
    /** Finds the shapes of the blend targets and all bones by their names. @ 0x821D0F48 */
    void ConnectToModel(const rmcDrawable* drawable, const AnimSkeleton* skeleton, int variation);
    /** Looks up the bones of the attachments. @ 0x821D0E78 */
    void PostLoadAttachments(const AnimSkeleton* skeleton);
};

/** Builds the XML names of the numbered fields. @ 0x821D16E8 */
void gdCrData_InitFieldNames();
