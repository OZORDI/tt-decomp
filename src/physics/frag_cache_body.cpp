/**
 * frag_cache_body.cpp — the articulated body of an entry of rage::fragCache, or
 * what else holds an object that can only turn.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_cache_internal.hpp"

#include "game/ball/pong_ball_internal.hpp"  // pongPhysCollider: velocity limits
#include "game/creature/frag_type.hpp"
#include "ph_articulated_body.hpp"
#include "ph_articulated_collider.hpp"
#include "ph_collider_math.hpp"
#include "ph_constrained_collider.hpp"
#include "ph_contact_groups.hpp"
#include "ph_heap.hpp"
#include "ph_joint.hpp"
#include "ph_segment_tests.hpp"
#include "ph_world.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/sys_param.hpp"

#include <float.h>

extern void* rage_Alloc(uint32_t size);  // @ 0x820DEC88
extern void* g_phSimulatorPtr;           // @ 0x825F5BD0
extern uint8_t lbl_825D2C78[];           // @ 0x825D2C78  type descriptor of rage::phBound
extern uint8_t lbl_825D2C94[];           // @ 0x825D2C94  rage::phBoundComposite

void* rlEvent_Init(void* object, int offset, void* fromType, void* toType,
                   int isReference);                                // @ 0x82430978  __RTDynamicCast
int   phBoundComposite_ChildOfPart(const void* composite, int component);              // @ 0x8228F5C8
void  Matrix_FromUnitAxisAngle(phMat44* matrix, const float* axis, float angle);  // @ 0x820C40A8
void  Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);              // @ 0x820C3BC8
struct AnimBone;
void  AnimBone_GetJointRotation(const AnimBone* bone, float* matrix);             // @ 0x8214E718
float ph_Atan2fSafe(float y, float x);                                            // @ 0x820D0550
float phInst_SumWeights(uint8_t* type);                                           // @ 0x82118438  mass of all children

static sysParam PARAM_nofragarticulation("nofragarticulation");  // @ 0x825CA2A0

namespace rage {

namespace {

const float kPi = 3.14159274f;
const float kTwoPi = 6.28318548f;
const int   kMaxBones = 2048;
const int   kNoLink = -1;
const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const phVec4 kUnitX = {1.0f, 0.0f, 0.0f, 0.0f};
const phVec4 kUnitY = {0.0f, 1.0f, 0.0f, 0.0f};
const phVec4 kUnitZ = {0.0f, 0.0f, 1.0f, 0.0f};

const int kInstUnkSlot45 = 45;  // unknown; there is only a body if it returns -1

struct TurnAxes {
    bool x, y, z;

    int Count() const { return x + y + z; }
};

bool GetTurnAxes(const fragBoneLayout* bone, TurnAxes* axes) {
    return util_84E0(bone, &axes->x, &axes->y, &axes->z);
}

phVec4 Add(const phVec4& a, const phVec4& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w};
}

phVec4 Subtract(const phVec4& a, const phVec4& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w};
}

/** Angular inertia of a point mass at `offset`. */
phVec4 PointInertia(const phVec4& offset, float mass) {
    const float x = offset.x * offset.x, y = offset.y * offset.y, z = offset.z * offset.z;
    return {(z + y) * mass, (z + x) * mass, (y + x) * mass, 0.0f};
}

/** Builds the body of one entry. */
class BodyBuilder {
public:
    BodyBuilder(fragCacheEntry* entry, const fragTypeLayout* type, const fragState* from);

    void AddChild(int index);
    void Finish();

private:
    bool        IsGroupMissing(int group) const;
    const fragTypeGroupLayout* Group(int index) const;
    int         FindParentBone(const fragTypeChildLayout* child, int bone, int* outGroup) const;
    const fragTypeChildLayout* RootChild() const { return GetChild(m_type, m_rootChild); }
    /** Whether the axes of joints count from those of the parent bone. */
    bool        UsesJointRotations() const;
    /** *out rows = the axes of a joint, in those of the object. */
    void        GetJointAxes(const fragTypeChildLayout* child, int bone, phMat44* out) const;

    void        CreateRoot(const fragTypeChildLayout* child, int index);
    phArticulatedLink* CreateLink(const fragTypeChildLayout* child, int index, int sourceLink) const;
    phVec4      JointPosition(const fragBoneLayout* bone, int sourceLink) const;
    phJoint*    CreateJoint1Dof(const fragTypeChildLayout* child, int bone, const TurnAxes& axes, const phVec4& position,
                                phArticulatedLink* parent, phArticulatedLink* link) const;
    phJoint*    CreateJoint3Dof(const fragTypeChildLayout* child, int bone, const TurnAxes& axes, const phVec4& position,
                                phArticulatedLink* parent, phArticulatedLink* link) const;

    phVec4 ChildInertia(const fragTypeChildLayout* child, int index) const {
        return Add(PointInertia(child->m_matrix.row[3], child->m_pristineMass),
                   phGuestPtr<const phVec4>(m_type->m_pPristineInertias)[index]);
    }
    phArticulatedBody* Body() const { return phGuestPtr<phArticulatedBody>(m_entry->m_state.m_pBody); }
    phArticulatedCollider* Collider() const {
        return phGuestPtr<phArticulatedCollider>(m_entry->m_state.m_pCollider);
    }
    const fragBoneLayout* Bone(int index) const { return phGuestPtr<const fragBoneLayout>(m_pBones) + index; }

    fragCacheEntry*       m_entry;
    const fragTypeLayout* m_type;
    const fragState*      m_from;
    uint32_t              m_pBones;      // fragBoneLayout[]
    alignas(16) phMat44   m_objectAxes;  // of the instance, without its position
    phVec4                m_position;    // of the instance
    phVec4                m_cgShift;     // of the root
    float                 m_rootMass;
    phVec4                m_rootInertia;
    int                   m_rootChild = 0;
    int32_t               m_linkOfBone[kMaxBones];
};

BodyBuilder::BodyBuilder(fragCacheEntry* entry, const fragTypeLayout* type, const fragState* from)
    : m_entry(entry), m_type(type), m_from(from), m_pBones(0) {
    m_linkOfBone[0] = 0;
    for (int i = 1; i < kMaxBones; i++) {
        m_linkOfBone[i] = kNoLink;
    }
    if (type->m_pCommonDrawable != 0) {
        const uint32_t bones = phGuestPtr<const fragDrawableLayout>(type->m_pCommonDrawable)->m_pSkeletonData;
        m_pBones = FieldAt<uint32_t>(phGuestPtr(bones), 0);
    }
    m_objectAxes = entry->Inst()->m_matrix;
    m_position = m_objectAxes.row[3];
    m_objectAxes.row[3] = kZero;
    m_cgShift = Subtract(type->m_rootCGOffset, type->m_unk030);
    m_rootMass = GetChild(type, 0)->m_pristineMass;
    m_rootInertia = phGuestPtr<const phVec4>(type->m_pPristineInertias)[0];
    if (entry->m_state.IsMissing(0)) {
        m_rootMass = 0.0f;
        m_rootInertia = kZero;
    }
}

bool BodyBuilder::IsGroupMissing(int group) const {
    return phGuestPtr<const BitSetLayout>(m_entry->m_state.m_pMissingGroups)->Test(group);
}

const fragTypeGroupLayout* BodyBuilder::Group(int index) const {
    return phGuestPtr<const fragTypeGroupLayout>(phGuestPtr<const uint32_t>(m_type->m_pGroups)[index]);
}

/**
 * The bone of the nearest group around the child's that has another bone with a
 * link; the root if there is none. *outGroup is the last group looked at.
 */
int BodyBuilder::FindParentBone(const fragTypeChildLayout* child, int bone, int* outGroup) const {
    int group = child->m_groupIndex;
    int parent = Group(group)->m_parentGroup;
    while (parent != fragTypeGroupLayout::kNone) {
        group = parent;
        const int parentBone = static_cast<int16_t>(GetChild(m_type, Group(group)->m_firstChild)->m_boneIndex);
        if (parentBone != bone && m_linkOfBone[parentBone] != kNoLink) {
            *outGroup = group;
            return parentBone;
        }
        parent = Group(group)->m_parentGroup;
        if (group == 0 || parent == fragTypeGroupLayout::kNone || IsGroupMissing(parent)) {
            break;
        }
    }
    *outGroup = group;
    return 0;
}

bool BodyBuilder::UsesJointRotations() const {
    return ManagerUnkFlag() && reinterpret_cast<const fragType*>(m_type)->HasFlagBit2();
}

void BodyBuilder::AddChild(int index) {
    if (m_entry->m_state.IsMissing(index)) {
        return;
    }
    const fragTypeChildLayout* child = GetChild(m_type, index);
    const int bone = static_cast<int16_t>(child->m_boneIndex);
    if (bone <= 0) {
        return;
    }
    int group;
    const int parentBone = FindParentBone(child, bone, &group);
    if (group != fragTypeGroupLayout::kNone && IsGroupMissing(group)) {
        return;
    }

    TurnAxes axes;
    const bool turns = GetTurnAxes(Bone(bone), &axes);
    if (!turns && m_linkOfBone[parentBone] <= 0) {
        // One with the root.
        if (group == 0) {
            m_rootMass += child->m_pristineMass;
            m_rootInertia = Add(m_rootInertia, ChildInertia(child, index));
        }
        return;
    }
    if (m_entry->m_state.m_pBody == 0) {
        m_rootChild = Group(group)->m_firstChild;
        CreateRoot(child, index);
    }

    phArticulatedBody* body = Body();
    if (turns && m_linkOfBone[bone] == kNoLink) {
        const int sourceLink = m_from != nullptr
                                   ? phGuestPtr<const phArticulatedCollider>(m_from->m_pCollider)->LinkOfComponent(index)
                                   : 0;
        phArticulatedLink* link = CreateLink(child, index, sourceLink);
        const phVec4 position = JointPosition(Bone(bone), sourceLink);
        const int parentLink = m_linkOfBone[parentBone];
        phJoint* joint = axes.Count() == 1
                             ? CreateJoint1Dof(child, bone, axes, position, body->Link(parentLink), link)
                             : CreateJoint3Dof(child, bone, axes, position, body->Link(parentLink), link);
        joint->m_stiffness = Group(child->m_groupIndex)->m_jointStiffness;

        const int newLink = body->m_linkCount;
        body->m_pLinks[newLink] = AddressOf(link);
        body->m_pJoints[newLink - 1] = AddressOf(joint);
        body->m_parentLink[newLink - 1] = parentLink;
        m_linkOfBone[bone] = newLink;
        body->m_linkCount++;
    } else {
        if (m_linkOfBone[bone] == kNoLink) {
            m_linkOfBone[bone] = m_linkOfBone[parentBone];
        }
        phArticulatedLink* link = body->Link(m_linkOfBone[bone]);
        link->m_mass += child->m_pristineMass;
        link->m_angInertia = Add(link->m_angInertia, ChildInertia(child, index));
    }

    phArticulatedCollider* collider = Collider();
    void* bound = PointerAt(PointerAt(phGuestPtr(collider->m_pInstance), 4), 0xC);
    void* composite = rlEvent_Init(bound, 0, lbl_825D2C78, lbl_825D2C94, 0);
    collider->m_componentLink[phBoundComposite_ChildOfPart(composite, index)] = m_linkOfBone[bone];
}

/** Makes the body with its root link, and the collider. The child counts for the root as well as for its own link. */
void BodyBuilder::CreateRoot(const fragTypeChildLayout* child, int index) {
    fragState& state = m_entry->m_state;
    alignas(16) phMat44 axes;
    if (UsesJointRotations()) {
        axes = RootChild()->m_matrix;
    } else {
        phTransposeRotation(&axes, phGuestPtr<const phMat44>(state.m_pMatrices)[m_rootChild]);
    }
    axes.row[3] = kZero;
    Matrix_PostMultiply(&axes, &m_objectAxes);
    phTransposeRotation(&axes, axes);

    m_rootMass += child->m_pristineMass;
    const float minInertia = m_type->m_minAngInertia;
    m_rootInertia.x = phSelect(minInertia - m_rootInertia.x, minInertia, m_rootInertia.x);
    m_rootInertia.y = phSelect(minInertia - m_rootInertia.y, minInertia, m_rootInertia.y);
    m_rootInertia.z = phSelect(minInertia - m_rootInertia.z, minInertia, m_rootInertia.z);
    m_rootInertia = Add(m_rootInertia, ChildInertia(child, index));

    phArticulatedLink* root = static_cast<phArticulatedLink*>(rage_Alloc(sizeof(phArticulatedLink)));
    if (root != nullptr) {
        root->Init();
    }
    root->m_mass = m_rootMass;
    root->m_angInertia = m_rootInertia;
    root->m_startMatrix = axes;
    root->ResetPose();

    phArticulatedBody* body = static_cast<phArticulatedBody*>(rage_Alloc(sizeof(phArticulatedBody)));
    if (body != nullptr) {
        body->m_linkCount = 0;
    }
    state.m_pBody = AddressOf(body);
    body->m_pLinks[0] = AddressOf(root);
    body->m_linkCount = 1;
    body->m_gravityFactor = phGuestVCall<12, float>(phGuestPtr(m_entry->Inst()->m_pArchetype));

    phArticulatedCollider* collider = static_cast<phArticulatedCollider*>(rage_Alloc(sizeof(phArticulatedCollider)));
    if (collider != nullptr) {
        collider->Construct();
    }
    state.m_pCollider = AddressOf(collider);
    collider->m_pBody = state.m_pBody;
    collider->m_pInstance = m_entry->m_pInst;
    if (collider->m_pInstance != 0) {
        reinterpret_cast<pongPhysCollider*>(collider)->Reset();
    }
    const float mass = phInst_SumWeights(reinterpret_cast<uint8_t*>(const_cast<fragTypeLayout*>(m_type)));
    collider->SetMass(mass, phGuestPtr<const phVec4>(phGuestVCall<9, uint32_t>(&m_entry->m_archetype)));

    if (m_from != nullptr) {
        // The origin goes to the root child, which can have moved.
        phMat44* matrices = phGuestPtr<phMat44>(state.m_pMatrices);
        phMat44* lastMatrices = phGuestPtr<phMat44>(state.m_pLastMatrices);
        const phMat44& rootMatrix = matrices[m_rootChild];
        const phVec4 origin = rootMatrix.row[3];
        const uint32_t* bounds =
            phGuestPtr<const uint32_t>(phGuestPtr<const phBoundCompositeLayout>(m_entry->m_pBound)->m_pChildren);
        const phVec4 centroid =
            phToWorld(rootMatrix, phGuestPtr<const phBoundLayout>(bounds[m_rootChild])->m_centroidOffset);
        collider->m_matrix.row[3] = Add(Add(collider->m_matrix.row[3], origin), centroid);
        collider->CopyMatrixToInstance();
        for (int i = 0; i < m_type->m_childCount; i++) {
            matrices[i].row[3] = Subtract(matrices[i].row[3], origin);
            lastMatrices[i].row[3] = Subtract(lastMatrices[i].row[3], origin);
        }
    }
}

/** Scales light parts up. The child's place is that of the source's link, or that in the type. */
phArticulatedLink* BodyBuilder::CreateLink(const fragTypeChildLayout* child, int index, int sourceLink) const {
    phArticulatedLink* link = static_cast<phArticulatedLink*>(rage_Alloc(sizeof(phArticulatedLink)));
    if (link != nullptr) {
        link->Init();
    }

    phVec4 inertia = phGuestPtr<const phVec4>(m_type->m_pPristineInertias)[index];
    float mass = child->m_pristineMass;
    const float smallerXY = phSelect(inertia.x - inertia.y, inertia.y, inertia.x);
    const float smallest = phSelect(smallerXY - inertia.z, inertia.z, smallerXY);
    if (smallest < m_type->m_minAngInertia) {
        float scale = m_type->m_minAngInertia / smallest;
        const float largerXY = phSelect(inertia.x - inertia.y, inertia.x, inertia.y);
        const float largest = phSelect(largerXY - inertia.z, largerXY, inertia.z);
        if (largest * scale > m_type->m_maxAngInertia) {
            // This makes the scale larger if the inertia is above the limit already.
            scale = largest / m_type->m_maxAngInertia * scale;
        }
        if (scale > 1.0f) {
            mass = scale * mass;
            inertia = {inertia.x * scale, inertia.y * scale, inertia.z * scale, inertia.w * scale};
        }
    }
    link->m_mass = mass;
    link->m_angInertia = inertia;

    alignas(16) phMat44 matrix;
    if (m_from != nullptr) {
        matrix = phGuestPtr<const phArticulatedBody>(m_from->m_pBody)->Link(sourceLink)->m_matrix;
        matrix.row[3] = Subtract(Add(matrix.row[3], m_position), m_entry->Inst()->m_matrix.row[3]);
    } else {
        matrix = child->m_matrix;
        matrix.row[3] = Subtract(matrix.row[3], RootChild()->m_matrix.row[3]);
    }
    matrix.row[3] = Subtract(matrix.row[3], m_cgShift);
    Matrix_PostMultiply(&matrix, const_cast<phMat44*>(&m_objectAxes));
    phTransposeRotation(&link->m_startMatrix, matrix);
    link->m_startMatrix.row[3] = matrix.row[3];
    link->ResetPose();
    return link;
}

phVec4 BodyBuilder::JointPosition(const fragBoneLayout* bone, int sourceLink) const {
    alignas(16) phVec4 position;
    if (m_from != nullptr) {
        const phArticulatedBody* source = phGuestPtr<const phArticulatedBody>(m_from->m_pBody);
        const uint32_t frames = phGuestVCall<15, uint32_t>(source->Joint(sourceLink - 1));
        position = phGuestPtr<const phJointFrames>(frames)->m_parentAnchor;
        const phMat44& parent = source->Link(source->m_parentLink[sourceLink - 1])->m_matrix;
        alignas(16) phMat44 matrix;
        phTransposeRotation(&matrix, parent);
        matrix.row[3] = parent.row[3];
        phMat44_TransformPoint(&matrix, &position);
        position = Subtract(Add(position, m_position), m_entry->Inst()->m_matrix.row[3]);
    } else {
        position = Subtract(bone->m_restPosition, RootChild()->m_matrix.row[3]);
    }
    return phToWorld(m_objectAxes, Subtract(position, m_cgShift));
}

void BodyBuilder::GetJointAxes(const fragTypeChildLayout* child, int bone, phMat44* out) const {
    if (UsesJointRotations()) {
        const fragSkeletonLayout* skeleton = phGuestPtr<const fragSkeletonLayout>(m_entry->m_state.m_pSkeleton);
        const int parent = phGuestPtr<const int32_t>(FieldAt<uint32_t>(phGuestPtr(skeleton->m_pData), 4))[bone];
        AnimBone_GetJointRotation(reinterpret_cast<const AnimBone*>(Bone(parent)), &out->row[0].x);
    } else {
        phTransposeRotation(out, child->m_unkMatrix);
    }
}

phJoint* BodyBuilder::CreateJoint1Dof(const fragTypeChildLayout* child, int boneIndex, const TurnAxes& axes,
                                      const phVec4& position, phArticulatedLink* parent,
                                      phArticulatedLink* link) const {
    const fragBoneLayout* bone = Bone(boneIndex);
    alignas(16) phVec4 axis;
    float low, high;
    if (axes.x) {
        axis = kUnitX;
        low = bone->m_lowEulers.x;
        high = bone->m_highEulers.x;
    } else if (axes.y) {
        axis = kUnitY;
        low = bone->m_lowEulers.y;
        high = bone->m_highEulers.y;
    } else {
        axis = kUnitZ;
        low = bone->m_lowEulers.z;
        high = bone->m_highEulers.z;
    }
    if (low > kPi || high > kPi) {
        low -= kTwoPi;
        high -= kTwoPi;
    }
    alignas(16) phMat44 jointAxes;
    GetJointAxes(child, boneIndex, &jointAxes);
    axis = phToWorld(m_objectAxes, phToWorld(jointAxes, axis));

    phJoint1Dof* joint = static_cast<phJoint1Dof*>(rage_Alloc(sizeof(phJoint1Dof)));
    if (joint != nullptr) {
        phJoint1Dof_Constructor(joint);
    }
    alignas(16) phVec4 point = position;
    phGuestVCall<13>(joint, AddressOf(&point), AddressOf(&axis), AddressOf(parent), AddressOf(link));  // SetFrames
    phGuestVCall<14>(joint, low, high);                                                                // SetLimits

    const fragTypeGroupLayout* group = Group(child->m_groupIndex);
    if (group->m_rotationSpeed != 0.0f && group->m_rotationStrength != 0.0f) {
        joint->m_targetSpeed = group->m_rotationSpeed;
        joint->m_speedGain = group->m_rotationStrength;
        joint->m_drive = PH_JOINT_DRIVE_SPEED;
    }
    return joint;
}

phJoint* BodyBuilder::CreateJoint3Dof(const fragTypeChildLayout* child, int boneIndex, const TurnAxes& axes,
                                      const phVec4& position, phArticulatedLink* parent,
                                      phArticulatedLink* link) const {
    const float kSmallAngle = 0.01f;
    const float kWidestSwing = 2.82743335f;
    const fragBoneLayout* bone = Bone(boneIndex);
    const phVec4& low = bone->m_lowEulers;
    const phVec4& high = bone->m_highEulers;

    float twistLimit = 0.0f;
    if (axes.Count() == 3) {
        twistLimit = (high.z - low.z) * 0.5f;
        if (twistLimit >= kPi) {
            twistLimit = FLT_MAX;
        }
    }
    phJoint3Dof* joint = static_cast<phJoint3Dof*>(rage_Alloc(sizeof(phJoint3Dof)));
    if (joint != nullptr) {
        phJoint3Dof_Constructor(joint);
    }

    // The third axis is the one that the part twists about, or cannot turn about.
    phVec4 third, first;
    float firstLow, firstHigh, secondLow, secondHigh;
    if (axes.Count() == 3 || !axes.z) {
        // The limits are those of the other axis: x for the turn about y, and the reverse.
        third = kUnitZ;
        first = kUnitY;
        firstLow = low.x;
        firstHigh = high.x;
        secondLow = low.y;
        secondHigh = high.y;
    } else if (!axes.x) {
        third = kUnitX;
        first = kUnitZ;
        firstLow = low.z;
        firstHigh = high.z;
        secondLow = low.y;
        secondHigh = high.y;
    } else {
        third = kUnitY;
        first = kUnitZ;
        firstLow = low.z;
        firstHigh = high.z;
        secondLow = low.x;
        secondHigh = high.x;
    }
    alignas(16) phMat44 jointAxes;
    GetJointAxes(child, boneIndex, &jointAxes);
    third = phToWorld(jointAxes, third);
    first = phToWorld(jointAxes, first);

    // To the middle of the limits.
    alignas(16) phVec4 firstAxis = first;
    alignas(16) phVec4 secondAxis = phCross3(first, third);
    alignas(16) phMat44 toMiddle, aboutSecond;
    Matrix_FromUnitAxisAngle(&toMiddle, &firstAxis.x, (firstHigh + firstLow) * 0.5f);
    Matrix_FromUnitAxisAngle(&aboutSecond, &secondAxis.x, (secondHigh + secondLow) * 0.5f);
    Matrix_MultiplyColumns(&toMiddle, &aboutSecond);
    third = phToWorld(toMiddle, third);
    first = phToWorld(toMiddle, first);

    float firstLimit = (firstHigh - firstLow) * 0.5f;
    float secondLimit = (secondHigh - secondLow) * 0.5f;
    if (twistLimit < kSmallAngle || firstLimit >= kPi || secondLimit >= kPi) {
        twistLimit = kSmallAngle;
        firstLimit = firstLimit >= kPi ? kWidestSwing : firstLimit;
        secondLimit = secondLimit >= kPi ? kWidestSwing : secondLimit;
    }
    alignas(16) phVec4 worldThird = phToWorld(m_objectAxes, third);
    alignas(16) phVec4 worldFirst = phToWorld(m_objectAxes, first);
    alignas(16) phVec4 point = position;
    joint->SetFramesAndLimits(&point, &worldThird, parent, link, &worldFirst, firstLimit, secondLimit * 0.25f,
                              twistLimit);

    const fragTypeGroupLayout* group = Group(child->m_groupIndex);
    if (group->m_rotationSpeed != 0.0f && group->m_rotationStrength != 0.0f) {
        const float gain = group->m_rotationStrength;
        joint->m_speedGain = {gain, gain, gain, gain};
        joint->m_targetSpeeds.z = group->m_rotationSpeed;
        joint->m_drive = PH_JOINT_DRIVE_SPEED;
    }
    return joint;
}

void BodyBuilder::Finish() {
    if (m_entry->m_state.m_pBody == 0) {
        return;
    }
    void* memory = phGuestPtr(phHeap_Allocate(sizeof(phSleep)));
    phSleep* sleep = memory != nullptr ? phSleep::Construct(memory, Collider()) : nullptr;
    Collider()->Init(phGuestPtr(m_entry->m_pInst), sleep);
    Body()->UpdateChainInertia();
}

}  // namespace

/**
 * fragCacheEntry::CreateArticulatedBody @ 0x821289B8 (was xe_89B8) | size: 0x16F4
 *
 * One link for each bone that can turn. Children on other bones belong to the
 * link of the group around them.
 */
void fragCacheEntry::CreateArticulatedBody(const fragState* from) {
    if (m_state.m_pRope != 0 || PARAM_nofragarticulation.IsSet()) {
        return;
    }
    const fragTypeLayout* type = GetType(Inst());
    if (phGuestVCall<kInstUnkSlot45, int32_t>(phGuestPtr(m_pInst)) != -1) {
        return;
    }
    BodyBuilder builder(this, type, from);
    for (int i = 1; i < type->m_childCount; i++) {
        builder.AddChild(i);
    }
    builder.Finish();
}

/**
 * fragType_GetRootTurn @ 0x821185C0 (was phBoundCapsule_85C0_w) | size: 0x218
 *
 * False if the first bone cannot turn. The axis is the one it turns about, or
 * the one it cannot turn about if there are two others. The limits are in the
 * world, 0 if they are equal.
 */
bool fragType_GetRootTurn(const void* type, const phMat44* matrix, int32_t* outAxisCount, phVec4* outAxis,
                          phVec4* outLow, phVec4* outHigh) {
    const uint32_t drawable = static_cast<const fragTypeLayout*>(type)->m_pCommonDrawable;
    const uint32_t skeleton = drawable != 0 ? phGuestPtr<const fragDrawableLayout>(drawable)->m_pSkeletonData : 0;
    if (skeleton == 0) {
        return false;
    }
    const fragBoneLayout* bone = phGuestPtr<const fragBoneLayout>(FieldAt<uint32_t>(phGuestPtr(skeleton), 0));
    TurnAxes axes;
    if (!GetTurnAxes(bone, &axes)) {
        return false;
    }
    const int count = axes.Count();
    *outAxisCount = count;
    if (count == 1 || count == 2) {
        const bool wanted = count == 1;
        const int axis = axes.x == wanted ? 0 : axes.y == wanted ? 1 : 2;
        outAxis->x = axis == 0 ? 1.0f : 0.0f;
        outAxis->y = axis == 1 ? 1.0f : 0.0f;
        outAxis->z = axis == 2 ? 1.0f : 0.0f;
    }

    const float z = ph_Atan2fSafe(matrix->row[0].y, matrix->row[0].x);
    const float y = -ph_Atan2fSafe(matrix->row[0].z, matrix->row[0].x);
    const float x = ph_Atan2fSafe(matrix->row[1].z, matrix->row[1].y);
    const phVec4 eulers = {x, y, z, 0.0f};
    *outLow = Add(bone->m_lowEulers, eulers);
    *outHigh = Add(bone->m_highEulers, eulers);
    for (int i = 0; i < 3; i++) {
        float& low = (&outLow->x)[i];
        float& high = (&outHigh->x)[i];
        if (low == high) {
            high = 0.0f;
            low = 0.0f;
        }
    }
    return true;
}

/**
 * fragCacheEntry::ConstrainRoot @ 0x8212A0B0 (was phPolytree_A0B0) | size: 0x300
 *
 * An object whose first bone turns stays where it is. In one piece it gets a
 * collider that only turns; a body or a rope gets a constraint at its position.
 */
void fragCacheEntry::ConstrainRoot() {
    int32_t axisCount;
    alignas(16) phVec4 axis, low, high;
    if (!fragType_GetRootTurn(GetType(Inst()), &Inst()->m_matrix, &axisCount, &axis, &low, &high) ||
        phGuestPtr<const BitSetLayout>(m_state.m_pMissingGroups)->Test(0)) {
        return;
    }
    if (m_state.m_pCollider != 0 || m_state.m_pRope != 0) {
        const phVec4* position = &Inst()->m_matrix.row[3];
        phContactGroups* contacts = static_cast<phSimulator*>(g_phSimulatorPtr)->Contacts();
        m_state.m_pConstraints[0] =
            AddressOf(contacts->AddPointConstraint(position, position, phGuestPtr(m_pInst), 0, 0.0f));
        return;
    }

    void* memory = rage_Alloc(sizeof(phConstrainedCollider));
    phConstrainedCollider* collider =
        memory != nullptr ? static_cast<phConstrainedCollider*>(memory)->Construct() : nullptr;
    m_state.m_pCollider = AddressOf(collider);

    // It turns about its origin, not about its centre of gravity.
    phBoundLayout* bound = phGuestPtr<phBoundLayout>(m_archetype.m_pBound);
    const phVec4 cgOffset = bound->m_cgOffset;
    bound->m_hasCGOffset = 1;
    bound->m_cgOffset = kZero;

    memory = rage_Alloc(sizeof(phSleep));
    collider->Init(phGuestPtr(m_pInst), memory != nullptr ? phSleep::Construct(memory, collider) : nullptr);
    collider->m_pushAxis = kUnitY;
    collider->m_pushFreedom = phConstrainedCollider::FREEDOM_NONE;
    collider->m_gravityPoint = cgOffset;
    const float mass = collider->m_mass;
    alignas(16) phVec4 inertia = Add(PointInertia(cgOffset, mass), collider->m_angInertia);
    collider->SetMass(mass, &inertia);
    if (axisCount == 1 || axisCount == 2) {
        collider->m_turnFreedom =
            axisCount == 1 ? phConstrainedCollider::FREEDOM_ALONG_AXIS : phConstrainedCollider::FREEDOM_ACROSS_AXIS;
        collider->m_turnAxis = phToWorld(collider->m_matrix, axis);
    }
    collider->m_turnLimit = phConstrainedCollider::TURN_PER_AXIS;
    collider->m_minAngle = low;
    collider->m_maxAngle = high;
}

}  // namespace rage
