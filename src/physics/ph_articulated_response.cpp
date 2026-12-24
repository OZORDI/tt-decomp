/**
 * ph_articulated_response.cpp — rage::phArticulatedBody: how the links react to
 * impulses.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * m_chainInertia of a link is the inertia that is felt when it is pushed, with
 * everything that hangs on it. A response is the change of motion that an impulse causes; joints
 * pass it on with slot 27 towards the root and with slot 28 towards the ends.
 */

#include "ph_physics.hpp"

namespace rage {

extern const phVec4 g_phUnitAxes[3] = {  // @ 0x825CB790
    {1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 1.0f, 0.0f},
};

// ── Inertia ─────────────────────────────────────────────────────────────────

/**
 * phArticulatedBody::UpdateChainInertia (5D58) @ 0x82255D58 | size: 0x1B8
 *
 * Starts from each link's own inertia, adds what every joint passes on from the
 * child to its parent, from the last joint to the first, then from the parent to the
 * child, and inverts the sums.
 */
void phArticulatedBody::UpdateChainInertia() {
    for (int i = 0, count = m_linkCount; i < count; i++) {
        phArticulatedLink* link = Link(i);
        link->UpdateInertia();
        link->m_chainInertia.Copy(link->m_inertia);
    }

    const int jointCount = JointCount();
    for (int i = jointCount - 1; i >= 0; i--) {
        phJoint* joint = Joint(i);
        phArticulatedLink* parent = Link(m_parentLink[i]);
        joint->m_childInertia.Copy(Link(i + 1)->m_chainInertia);
        joint->UpdateChildFactor();
        joint->GetInertiaForParent(&joint->m_parentInertia);
        parent->m_chainInertia.Add(joint->m_parentInertia);
    }

    for (int i = 0; i < jointCount; i++) {
        phJoint* joint = Joint(i);
        phArticulatedLink* child = Link(i + 1);
        joint->m_parentInertia.SubtractFrom(Link(m_parentLink[i])->m_chainInertia);
        joint->UpdateParentFactor();
        alignas(16) phSpatialMatrix fromParent;
        joint->GetInertiaForChild(&fromParent);
        child->m_chainInertia.Add(fromParent);
    }

    for (int i = 0, count = m_linkCount; i < count; i++) {
        phArticulatedLink* link = Link(i);
        link->m_chainInertia.GetInverse(&link->m_invChainInertia);
    }
}

// ── Responses to a single impulse ───────────────────────────────────────────

/** Passes the response of `link` up to the root. Marks the links whose response is known. */
static void PassResponseToRoot(phArticulatedBody* body, int link) {
    while (link > 0) {
        const int parent = body->m_parentLink[link - 1];
        body->Joint(link - 1)->PassMotionToParent(body->Link(link)->Response(), body->Link(parent)->Response());
        body->m_responseFlags[link] = 1;
        link = parent;
    }
}

/** Passes the responses down to all links that are not marked. */
static void PassResponseToOthers(phArticulatedBody* body) {
    for (int i = 1; i < body->m_linkCount; i++) {
        if (body->m_responseFlags[i] == 0) {
            const phArticulatedLink* parent = body->Link(body->m_parentLink[i - 1]);
            body->Joint(i - 1)->PassMotionToChild(parent->Response(), body->Link(i)->Response());
        }
    }
}

static void ClearResponseFlags(phArticulatedBody* body) {
    for (int i = 1; i < body->m_linkCount; i++) {
        body->m_responseFlags[i] = 0;
    }
}

/**
 * phArticulatedBody::UpdateAxisResponse (71C8) @ 0x822571C8 | size: 0x19C
 *
 * Response of all links to an impulse at `offset` on one link.
 */
void phArticulatedBody::UpdateAxisResponse(int link, const phVec4* impulse, const phVec4* offset) {
    alignas(16) const phLinkForce force = {*impulse, phCross3(*offset, *impulse)};
    Link(link)->m_invChainInertia.Transform(force, Link(link)->Response());
    ClearResponseFlags(this);
    PassResponseToRoot(this, link);
    PassResponseToOthers(this);
}

/** phArticulatedBody::UpdateAngAxisResponse (7368) @ 0x82257368 | size: 0x184 — for an angular impulse */
void phArticulatedBody::UpdateAngAxisResponse(int link, const phVec4* impulse) {
    alignas(16) const phLinkForce force = {phSplat(0.0f), *impulse};
    Link(link)->m_invChainInertia.Transform(force, Link(link)->Response());
    ClearResponseFlags(this);
    PassResponseToRoot(this, link);
    PassResponseToOthers(this);
}

/**
 * phArticulatedBody::UpdateJointResponse (74F0) @ 0x822574F0 | size: 0x300
 *
 * Response of all links to an angular impulse on the child of one joint and
 * the opposite one on its parent.
 */
void phArticulatedBody::UpdateJointResponse(int joint, const phVec4* impulse) {
    phJoint* target = Joint(joint);
    const phArticulatedLink* child = target->Child();
    phArticulatedLink* parent = target->Parent();
    phSpatialVector* childResponse = target->Child()->Response();
    childResponse->m_angular = phToLocal(child->m_invChainInertia.m_upper, *impulse);
    childResponse->m_linear = phToLocal(child->m_invChainInertia.m_cross, *impulse);
    phSpatialVector* parentResponse = parent->Response();
    parentResponse->m_angular = phToLocal(parent->m_invChainInertia.m_upper, *impulse);
    parentResponse->m_linear = phToLocal(parent->m_invChainInertia.m_cross, *impulse);
    *parentResponse = phZeroMotion() - *parentResponse;

    alignas(16) phSpatialVector fromChild;
    target->PassMotionToParent(childResponse, &fromChild);
    target->AddMotionToChild(parentResponse, childResponse);
    *parentResponse = *parentResponse + fromChild;

    ClearResponseFlags(this);
    m_responseFlags[joint + 1] = 1;
    // The original keeps using the joint's own parent pointer for the first step.
    int link = m_parentLink[joint];
    phSpatialVector* response = parentResponse;
    while (link > 0) {
        const int next = m_parentLink[link - 1];
        phSpatialVector* nextResponse = Link(next)->Response();
        Joint(link - 1)->PassMotionToParent(response, nextResponse);
        m_responseFlags[link] = 1;
        link = next;
        response = nextResponse;
    }
    PassResponseToOthers(this);
}

/**
 * phArticulatedBody::UpdateResponse (77F0) @ 0x822577F0 | size: 0x128
 *
 * Fills m_axisResponse of every link for a unit impulse along x, y and z at an
 * offset on one link.
 */
void phArticulatedBody::UpdateResponse(int link, const phVec4* offset) {
    for (int axis = 0; axis < 3; axis++) {
        for (int i = 0; i < m_linkCount; i++) {
            Link(i)->m_responseAxis = axis;
        }
        UpdateAxisResponse(link, &g_phUnitAxes[axis], offset);
    }
    for (int i = 0; i < m_linkCount; i++) {
        Link(i)->m_responseAxis = 0;
    }
}

/** phArticulatedBody::UpdateAngResponse (7918) @ 0x82257918 | size: 0x118 — for angular impulses */
void phArticulatedBody::UpdateAngResponse(int link) {
    for (int axis = 0; axis < 3; axis++) {
        for (int i = 0; i < m_linkCount; i++) {
            Link(i)->m_responseAxis = axis;
        }
        UpdateAngAxisResponse(link, &g_phUnitAxes[axis]);
    }
    for (int i = 0; i < m_linkCount; i++) {
        Link(i)->m_responseAxis = 0;
    }
}

/**
 * phArticulatedBody::GetResponseMatrix (phJoint_7A30_fw) @ 0x82257A30 | size: 0x19C
 *
 * Velocity change of the point at `offset` of one link for a unit impulse along
 * each axis, from the m_axisResponse that UpdateResponse stored. Row 3 of `out`
 * is not written, and the w components have no meaning.
 */
void phArticulatedBody::GetResponseMatrix(int link, const phVec4* offset, phMat44* out) const {
    const phSpatialVector* response = Link(link)->m_axisResponse;

    // Cross product with the offset: angular velocity to velocity of the point.
    out->row[0] = {0.0f, offset->z, -offset->y, -out->row[0].w};
    out->row[1] = {-offset->z, 0.0f, offset->x, -out->row[1].w};
    out->row[2] = {offset->y, -offset->x, 0.0f, -out->row[2].w};

    const phVec4& angX = response[0].m_angular;
    const phVec4& angY = response[1].m_angular;
    const phVec4& angZ = response[2].m_angular;
    alignas(16) const phMat44 angular = {{{angX.x, angY.x, angZ.x, 0.0f},
                              {angX.y, angY.y, angZ.y, 0.0f},
                              {angX.z, angY.z, angZ.z, 0.0f},
                              {0.0f, 0.0f, 0.0f, 0.0f}}};
    Matrix_MultiplyColumns(out, &angular);

    const phVec4& linX = response[0].m_linear;
    const phVec4& linY = response[1].m_linear;
    const phVec4& linZ = response[2].m_linear;
    out->row[0] = out->row[0] + phVec4{linX.x, linY.x, linZ.x, 0.0f};
    out->row[1] = out->row[1] + phVec4{linX.y, linY.y, linZ.y, 0.0f};
    out->row[2] = out->row[2] + phVec4{linX.z, linY.z, linZ.z, 0.0f};
}

/**
 * phArticulatedBody::GetJointResponses (7BD0) @ 0x82257BD0 | size: 0x13C
 *
 * Change of the joint's speed about `axis` for each of the three stored responses.
 */
void phArticulatedBody::GetJointResponses(int joint, const phVec4* axis, phVec4* out) const {
    const phSpatialVector* child = Joint(joint)->Child()->m_axisResponse;
    const phSpatialVector* parent = Joint(joint)->Parent()->m_axisResponse;
    const float x = phDot3(*axis, child[0].m_angular - parent[0].m_angular);
    *out = {x, phDot3(*axis, child[1].m_angular - parent[1].m_angular),
            phDot3(*axis, child[2].m_angular - parent[2].m_angular), x};
}

// ── Test impulses ───────────────────────────────────────────────────────────
//
// Several impulses, one after the other, whose effect is wanted only on some
// links. m_axisResponse[0] of a link is then its change of motion so far, m_axisResponse[1]
// the part that its parent does not know about, and m_motionToChild of a joint the change of
// the parent that the child has taken over.

/** phArticulatedBody::ClearTestImpulses (7D10) @ 0x82257D10 | size: 0xFC */
void phArticulatedBody::ClearTestImpulses() {
    for (int i = 0; i < m_linkCount; i++) {
        m_responseFlags[i] = 0;
        Link(i)->m_axisResponse[0] = phZeroMotion();
        Link(i)->m_axisResponse[1] = phZeroMotion();
    }
    for (int i = 0; i < JointCount(); i++) {
        Joint(i)->m_motionToParent = phZeroMotion();
        Joint(i)->m_motionToChild = phZeroMotion();
    }
    m_impulseRoot = -1;
    m_impulseLink = -1;
}

/** phArticulatedBody::AddTestLimitImpulse (7E10) @ 0x82257E10 | size: 0xFC — on both links of a joint */
void phArticulatedBody::AddTestLimitImpulse(int joint, int dof, float impulse) {
    const int parent = m_parentLink[joint];
    alignas(16) phLinkForce force;
    Joint(joint)->GetLimitForce(dof, &force);
    force = force * -impulse;
    AddTestImpulse(parent, &force);
    force = phZeroForce() - force;
    AddTestImpulse(joint + 1, &force);
}

/** phArticulatedBody::AddTestImpulse (7F10) @ 0x82257F10 | size: 0xD4 */
void phArticulatedBody::AddTestImpulse(int link, const phLinkForce* impulse) {
    alignas(16) phSpatialVector change;
    Link(link)->m_invChainInertia.Transform(*impulse, &change);
    if (m_impulseLink == -1) {
        m_impulseRoot = link;
    } else {
        PassTestImpulses(link);
    }
    m_impulseLink = link;

    phArticulatedLink* target = Link(link);
    target->m_axisResponse[0] = target->m_axisResponse[0] + change;
    target->m_axisResponse[1] = target->m_axisResponse[1] + change;
    m_responseFlags[link] |= PH_RESPONSE_PENDING | PH_RESPONSE_VALID;
}

/**
 * phArticulatedBody::GetTestLimitSpeed (7FE8) @ 0x82257FE8 | size: 0x104
 *
 * Change of the speed towards a joint limit caused by the test impulses.
 */
float phArticulatedBody::GetTestLimitSpeed(int joint, int dof) {
    const int parent = m_parentLink[joint];
    PassTestImpulses(parent);
    if ((m_responseFlags[parent] & PH_RESPONSE_VALID) != 0) {
        PassTestImpulseDown(joint + 1, parent);
    }

    phJoint* target = Joint(joint);
    const phSpatialVector& childChange = target->Child()->m_axisResponse[0];
    const phSpatialVector& parentChange = target->Parent()->m_axisResponse[0];
    alignas(16) phLinkForce force;
    target->GetLimitForce(dof, &force);
    return phSpatialDot(childChange, force) - phSpatialDot(parentChange, force);
}

/** phArticulatedBody::PassTestImpulses (80F0) @ 0x822580F0 | size: 0xEC — from the last test impulse to `link` */
void phArticulatedBody::PassTestImpulses(int link) {
    if (m_impulseLink == -1) {
        return;
    }

    // Children have higher numbers than their parents: step up from the higher one.
    m_pathLength = 0;
    while (m_impulseLink != link) {
        if (m_impulseLink > link) {
            PassTestImpulseUp(m_impulseLink, m_parentLink[m_impulseLink - 1]);
        } else {
            m_path[m_pathLength++] = link;
            link = m_parentLink[link - 1];
        }
    }
    while (m_pathLength > 0) {
        const int child = m_path[--m_pathLength];
        PassTestImpulseDown(child, link);
        link = child;
    }
}

/** phArticulatedBody::PassTestImpulseUp (81E0) @ 0x822581E0 | size: 0x15C */
void phArticulatedBody::PassTestImpulseUp(int link, int parent) {
    if ((m_responseFlags[link] & PH_RESPONSE_PENDING) == 0) {
        return;
    }
    phJoint* joint = Joint(link - 1);
    phSpatialVector* pending = &Link(link)->m_axisResponse[1];
    phArticulatedLink* target = Link(parent);
    alignas(16) phSpatialVector change;
    joint->PassMotionToParent(pending, &change);
    joint->m_motionToChild = joint->m_motionToChild + change;
    target->m_axisResponse[0] = target->m_axisResponse[0] + change;
    target->m_axisResponse[1] = target->m_axisResponse[1] + change;
    *pending = phZeroMotion();

    if (m_impulseRoot == link) {
        m_impulseRoot = parent;
    }
    m_impulseLink = parent;
    m_responseFlags[link] &= ~PH_RESPONSE_PENDING;
    m_responseFlags[parent] |= PH_RESPONSE_PENDING | PH_RESPONSE_VALID;
}

/** phArticulatedBody::PassTestImpulseDown (8340) @ 0x82258340 | size: 0x110 */
void phArticulatedBody::PassTestImpulseDown(int link, int parent) {
    if ((m_responseFlags[parent] & PH_RESPONSE_VALID) == 0) {
        return;
    }
    phJoint* joint = Joint(link - 1);
    phArticulatedLink* target = Link(link);
    const phSpatialVector& total = Link(parent)->m_axisResponse[0];
    alignas(16) const phSpatialVector change = total - joint->m_motionToChild;
    joint->PassMotionToChild(&change, &joint->m_motionToChild);
    target->m_axisResponse[0] = target->m_axisResponse[0] + joint->m_motionToChild;
    joint->m_motionToChild = total;
    m_responseFlags[link] |= PH_RESPONSE_VALID;
}

// ── Responses of points ─────────────────────────────────────────────────────

/**
 * phArticulatedBody::GetPointResponse (8538) @ 0x82258538 | size: 0x250
 *
 * Velocity change of the point at `offset` of one link for a unit impulse there
 * along each axis. The w components and row 3 have no meaning.
 */
void phArticulatedBody::GetPointResponse(int link, const phVec4* offset, phMat44* out) const {
    const phSpatialMatrix& inverse = Link(link)->m_invChainInertia;
    const phVec4& p = *offset;
    alignas(16) const phMat44 arm = {
        {{0.0f, -p.z, p.y, 0.0f}, {p.z, 0.0f, -p.x, 0.0f}, {-p.y, p.x, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}};

    // transpose(arm) * upper * arm
    alignas(16) phMat44 fromMoment = inverse.m_upper;
    Matrix_MultiplyColumns(&fromMoment, &arm);
    out->row[3] = inverse.m_upper.row[3];
    phTransposeRotation(out, arm);
    Matrix_MultiplyColumns(out, &fromMoment);

    // cross * arm and its transpose
    alignas(16) phMat44 mixed;
    phMatrix33_Multiply(&mixed.row[0].x, &inverse.m_cross.row[0].x, &arm.row[0].x);
    for (int i = 0; i < 3; i++) {
        out->row[i] = out->row[i] + mixed.row[i];
    }
    mixed.row[3] = phSplat(0.0f);
    phTranspose3(&mixed);
    for (int i = 0; i < 3; i++) {
        out->row[i] = out->row[i] + mixed.row[i] + inverse.m_lower.row[i];
    }
}

/**
 * phArticulatedBody::GetCrossResponse (8788) @ 0x82258788 | size: 0xE8
 *
 * Velocity change of a point of `otherLink` for a unit impulse along each axis at
 * a point of `link`. Offsets are relative to the collider.
 */
void phArticulatedBody::GetCrossResponse(int link, const phVec4* offset, int otherLink, const phVec4* otherOffset,
                                         phMat44* out) {
    alignas(16) phVec4 change[3];
    for (int axis = 0; axis < 3; axis++) {
        GetCrossAxisResponse(link, offset, &g_phUnitAxes[axis], otherLink, otherOffset, &change[axis]);
    }
    // w is not written
    const phVec4& x = change[0];
    const phVec4& y = change[1];
    const phVec4& z = change[2];
    out->row[0] = {x.x, y.x, z.x, out->row[0].w};
    out->row[1] = {x.y, y.y, z.y, out->row[1].w};
    out->row[2] = {x.z, y.z, z.z, out->row[2].w};
    out->row[3] = {0.0f, 0.0f, 0.0f, out->row[3].w};
}

/** phArticulatedBody::GetCrossAxisResponse (8870) @ 0x82258870 | size: 0x1BC — one column of the above */
void phArticulatedBody::GetCrossAxisResponse(int link, const phVec4* offset, const phVec4* impulse, int otherLink,
                                             const phVec4* otherOffset, phVec4* outChange) {
    alignas(16) const phLinkForce force = {*impulse, phCross3(*offset, *impulse)};
    alignas(16) phSpatialVector change;
    Link(link)->m_invChainInertia.Transform(force, &change);

    m_pathLength = 0;
    while (link != otherLink) {
        if (link < otherLink) {
            m_path[m_pathLength++] = otherLink;
            otherLink = m_parentLink[otherLink - 1];
        } else {
            alignas(16) phSpatialVector passed;
            Joint(link - 1)->PassMotionToParent(&change, &passed);
            change = passed;
            link = m_parentLink[link - 1];
        }
    }
    while (m_pathLength > 0) {
        const int child = m_path[--m_pathLength];
        alignas(16) phSpatialVector passed;
        Joint(child - 1)->PassMotionToChild(&change, &passed);
        change = passed;
    }
    *outChange = phCross3(change.m_angular, *otherOffset) + change.m_linear;
}

} // namespace rage
