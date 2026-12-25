/**
 * ph_bound_box_impacts.cpp — contacts of a rage::phBoundBox with a sphere or
 * another box. Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Box against box is a separating axis test in two steps. The six faces of each
 * box are tried first, against the corner, edge or face of the other box that
 * lies deepest behind them. Every pair of features found that way rules pairs
 * of edges in or out, and only the edge pairs that are left are tried after it.
 * Of all the overlaps the one that was entered last is kept.
 */
#include "ph_bound_box.hpp"
#include "ph_impact_list.hpp"
#include "ph_polygon_overlap.hpp"
#include "ph_segment_tests.hpp"
#include "rage/debug_log.h"

#include <cmath>

extern float g_phNearlyStillDistance;    // @ 0x825C48E0

extern "C" uint32_t g_phCollisionFlags;  // @ 0x825C48E8
extern "C" float g_cm_frameTime;         // @ 0x825CAEC0

/** The corners of each face, in order around it. @ 0x8202CF10 */
static const uint16_t kFaceCorners[6][4] = {
    {4, 0, 3, 7}, {2, 1, 5, 6}, {1, 0, 4, 5}, {7, 3, 2, 6}, {3, 0, 1, 2}, {5, 4, 7, 6},
};

/** The edges around each face. @ 0x8202CE50 */
static const int16_t kFaceEdges[6][4] = {
    {8, 3, 11, 7}, {1, 9, 5, 10}, {0, 8, 4, 9}, {11, 2, 10, 6}, {3, 0, 1, 2}, {4, 7, 6, 5},
};

/** The edges that meet in each corner. @ 0x8202CEB0 */
static const int16_t kCornerEdges[8][3] = {
    {0, 3, 8}, {0, 9, 1}, {2, 1, 10}, {3, 2, 11}, {4, 8, 7}, {4, 5, 9}, {5, 6, 10}, {6, 7, 11},
};

/** The corner for a set of signs: bit 0, 1, 2 for +x, +y, +z. @ 0x8202CF70 */
static const uint32_t kCornerBySigns[8] = {6, 7, 5, 4, 2, 3, 1, 0};

enum EdgePairFlag : uint8_t {
    EDGE_PAIR_B_FACE = 1,   // a corner of A lies behind a face of B
    EDGE_PAIR_A_FACE = 2,   // a corner of B lies behind a face of A
    EDGE_PAIR_COVERED = 4,  // an edge or face contact already covers it
};
static uint8_t s_edgePairs[12][12];  // @ 0x825F5AB8  EdgePairFlag, [edge of A][edge of B]
static float   s_axisDot[3][3];      // @ 0x825F5B48  [axis of A][axis of B]
static float   s_timeLimit;          // @ 0x825F5B6C  one and a half frames
static int     s_axisSign[3][3];     // @ 0x825F5B70  sign of s_axisDot, 0 if nearly at a right angle
static int     s_contactCount;       // @ 0x825F5B94  of the best overlap so far; -1 if the boxes are apart
static float   s_bestTime;           // @ 0x825F5B98  how long ago the best overlap began
static int     s_exactSign[3][3];    // @ 0x825F5B9C  sign of s_axisDot, 0 only for an exact zero
static float   s_bestDepth;          // @ 0x825F5BC0
static phVec4  s_otherAxes[3];       // @ 0x8261AA90  axes of the box whose corners are tested
static phVec4  s_otherCorners[8];    // @ 0x8261AAC0  and its corners, in the frame of the other box

static const phMat44* Matrix(uint32_t address) {
    return phGuestPtr<const phMat44>(address);
}

static float Lane(const phVec4& v, int i) {
    return (&v.x)[i];
}

static phVec4 HalfExtents(const phBound* bound) {
    return bound->m_hasCentroidOffset ? bound->m_boxMax - bound->m_centroidOffset : bound->m_boxMax;
}

// ── Box against sphere ──────────────────────────────────────────────────────

/**
 * Slot 28 @ 0x822A7B10 | size: 0x4F0
 *
 * Contact between this box (object A) and a sphere (object B). First looks for
 * the moment of contact during the step, then for an overlap at its end.
 */
bool phBoundBox::FindImpactsToSphere(phImpactListLayout* impacts) {
    const phMat44* matrixA = Matrix(impacts->m_pMatrix[0]);
    const phMat44* matrixB = Matrix(impacts->m_pMatrix[1]);
    const phBound* other = phGuestPtr<phBound>(impacts->m_pBound[1]);
    const float otherRadius = other->m_radiusAboutCentroid;

    const phVec4 separation = matrixB->row[3] - matrixA->row[3];
    phVec4 travel;
    phImpactList_RelativeTravel(matrixA, &impacts->m_lastMatrix[0], &impacts->m_lastMatrix[1].row[3], &separation,
                                &travel);
    const phVec4 center = other->m_hasCentroidOffset ? separation + other->m_centroidOffset : separation;
    const phVec4 localTravel = phUnrotate(*matrixA, travel);
    const phVec4 localCenter = phUnrotate(*matrixA, center);

    phSegmentHit hit;
    phSegmentHit_Reset(&hit);
    phVec4 positionB = {0.0f, 0.0f, 0.0f, 0.0f};
    bool found = false;
    const float travelLength = phLengthFromSquare(phDot3(localTravel, localTravel));
    if (travelLength > 1e-6f) {
        const phVec4 start = localCenter - localTravel;
        if (TestMovingSphere(&start, &localTravel, otherRadius, travelLength, &hit, true)) {
            const float pastContact = hit.m_depth / travelLength;
            positionB = phAddScaled(hit.m_position, localTravel, pastContact);
            // From the way behind the contact to the depth along the normal.
            hit.m_depth = -(phDot3(hit.m_normal, localTravel) * pastContact);
            found = true;
        }
    }
    if (!found && TestSphere(&localCenter, otherRadius, &hit)) {
        positionB = phSubtractScaled(hit.m_position, hit.m_normal, hit.m_depth);
        found = true;
    }
    if (!found) {
        return false;
    }

    const phVec4 half = HalfExtents(this);
    const phVec4 contact = m_hasCentroidOffset ? hit.m_position - m_centroidOffset : hit.m_position;
    int feature, element;
    phBox_NearestFeature(&half, &contact, &feature, &element);
    uint32_t kind = PH_IMPACT_FACE_ON_A;
    if (feature == PH_POLYGON_VERTEX) {
        kind = PH_IMPACT_FACE_ON_B;
    } else if (feature == PH_POLYGON_EDGE) {
        kind = PH_IMPACT_GENERAL;
    } else if (feature != PH_POLYGON_FACE) {
        element = phBox_NearestFace(&half, &contact);
    }
    const phVec4 position = phTransformPoint(*matrixA, hit.m_position);
    positionB = phTransformPoint(*matrixA, positionB);
    const phVec4 normal = phRotate(*matrixA, -hit.m_normal);
    phImpactList_Add(impacts, &position, &positionB, &normal, hit.m_depth, kind, element, 0, nullptr, 0);
    return true;
}

// ── Relative directions of the axes ─────────────────────────────────────────

/** @ 0x822A8F30 | size: 0x1A8. Places the corners of one box in the frame of the other. */
static void PlaceOtherCorners(const phVec4* half, const phVec4* center, bool ofA) {
    for (int i = 0; i < 3; i++) {
        s_otherAxes[i].x = ofA ? s_axisDot[i][0] : s_axisDot[0][i];
        s_otherAxes[i].y = ofA ? s_axisDot[i][1] : s_axisDot[1][i];
        s_otherAxes[i].z = ofA ? s_axisDot[i][2] : s_axisDot[2][i];
    }
    const phVec4 x = phRoundedScale(s_otherAxes[0], half->x);
    const phVec4 y = phRoundedScale(s_otherAxes[1], half->y);
    const phVec4 z = phRoundedScale(s_otherAxes[2], half->z);
    s_otherCorners[0] = y + x + z;
    s_otherCorners[1] = y - x + z;
    s_otherCorners[2] = -(y + x) + z;
    s_otherCorners[3] = -(y - x) + z;
    for (int i = 0; i < 4; i++) {
        s_otherCorners[i + 4] = -s_otherCorners[i ^ 2];
    }
    for (int i = 0; i < 8; i++) {
        s_otherCorners[i] = s_otherCorners[i] + *center;
    }
}

static bool IsUndecided(int row, int column) {
    return s_axisSign[row][column] == 0 && s_exactSign[row][column] != 0;
}

/** Gives a pair of axes its exact sign. The original writes four words before the table if there is none left. */
static void DecideAxis(int row, int column) {
    if (row >= 0) {
        s_axisSign[row][column] = s_exactSign[row][column];
    }
}

/** @ 0x822A90D8 | size: 0x110. Takes the pair of axes that is farthest from a right angle after all. */
static void DecideLargestAxis() {
    int bestRow = -1;
    int bestColumn = -1;
    float largest = 0.0f;
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            if (IsUndecided(row, column) && fabsf(s_axisDot[row][column]) > largest) {
                largest = fabsf(s_axisDot[row][column]);
                bestRow = row;
                bestColumn = column;
            }
        }
    }
    DecideAxis(bestRow, bestColumn);
}

/** @ 0x822A91E8 | size: 0xC0. Whether each axis of either box is at a right angle to one or two of the other. */
static bool HasOneOrTwoZeros() {
    for (int i = 0; i < 3; i++) {
        int inRow = 0;
        int inColumn = 0;
        for (int j = 0; j < 3; j++) {
            inRow += s_axisSign[i][j] == 0 ? 1 : 0;
            inColumn += s_axisSign[j][i] == 0 ? 1 : 0;
        }
        if ((inRow != 1 && inRow != 2) || (inColumn != 1 && inColumn != 2)) {
            return false;
        }
    }
    return true;
}

/** @ 0x822A92A8 | size: 0xD0. Like DecideLargestAxis, among the pairs that leave HasOneOrTwoZeros true. */
static void DecideLargestValidAxis() {
    int bestRow = -1;
    int bestColumn = -1;
    float largest = 0.0f;
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            if (!IsUndecided(row, column) || !(fabsf(s_axisDot[row][column]) > largest)) {
                continue;
            }
            s_axisSign[row][column] = 1;
            if (HasOneOrTwoZeros()) {
                largest = fabsf(s_axisDot[row][column]);
                bestRow = row;
                bestColumn = column;
            }
            s_axisSign[row][column] = 0;
        }
    }
    DecideAxis(bestRow, bestColumn);
}

/** Fills s_axisSign so that the zeros are those of two boxes that share one axis, or all of them. */
static void ClassifyAxes() {
    int zeros = 0;
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            const float dot = s_axisDot[row][column];
            s_exactSign[row][column] = dot > 0.0f ? 1 : dot < 0.0f ? -1 : 0;
            s_axisSign[row][column] = dot > 0.035f ? 1 : dot < -0.035f ? -1 : 0;  // the first one is at 0x825C8140
            zeros += s_axisSign[row][column] == 0 ? 1 : 0;
        }
    }
    switch (zeros) {
        case 2:
            DecideLargestAxis();
            break;
        case 3:
            DecideLargestAxis();
            DecideLargestAxis();
            break;
        case 4:
            if (!HasOneOrTwoZeros()) {
                DecideLargestAxis();
                DecideLargestAxis();
                DecideLargestAxis();
            }
            break;
        case 5:
            DecideLargestValidAxis();
            break;
    }
}

// ── Comparing overlaps ──────────────────────────────────────────────────────

/** The matrices of the box with the tested corners and of the other one, and those of the last step. */
struct BoxPairMatrices {
    const phMat44* other;
    const phMat44* otherLast;
    const phMat44* face;
    const phMat44* faceLast;
};

/**
 * @ 0x822A9378 | size: 0x118
 *
 * Decides from the speed along the normal how long ago an overlap began and
 * whether to take it. An overlap that began within s_timeLimit only gives way
 * to a more recent one; any other rule also needs it to be shallower.
 */
static bool TakeOverlap(const phVec4* onOther, const phVec4* onFace, const phVec4* normal, float depth,
                        const phMat44* otherMatrix, const phMat44* otherLast, const phMat44* faceMatrix,
                        const phMat44* faceLast, float margin) {
    phVec4 otherTravel, faceTravel;
    phMat44_TravelOfPoint(otherMatrix, otherLast, onOther, &otherTravel);
    phMat44_TravelOfPoint(faceMatrix, faceLast, onFace, &faceTravel);
    const float approach = phDot3(faceTravel - otherTravel, *normal);
    float excess = depth - phSelect(margin, margin, 0.0f);
    float time = 3.40282347e+38f;
    if (approach > 0.0f) {
        if (excess > 0.0f) {
            time = excess / approach;
        } else {
            time = 0.0f;
            excess = 0.0f;
        }
    }
    if (s_contactCount > 0) {
        if (s_bestTime < s_timeLimit && s_bestTime <= time) {
            return false;
        }
        if (s_bestDepth <= excess) {
            return false;
        }
    }
    s_bestTime = time;
    s_bestDepth = excess;
    return true;
}

/** @ 0x822A8CA0 | size: 0x178. The edges at a corner against those of the face that it lies behind. */
static void MarkCornerOnFace(int corner, int face, bool faceIsOfB) {
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            if (faceIsOfB) {
                s_edgePairs[kCornerEdges[corner][i]][kFaceEdges[face][j]] |= EDGE_PAIR_B_FACE;
            } else {
                s_edgePairs[kFaceEdges[face][j]][kCornerEdges[corner][i]] |= EDGE_PAIR_A_FACE;
            }
        }
    }
}

/** @ 0x822A8E18 | size: 0x118 */
static void MarkEdgeOnFace(int edge, int face, bool faceIsOfB) {
    for (int j = 0; j < 4; j++) {
        if (faceIsOfB) {
            s_edgePairs[edge][kFaceEdges[face][j]] |= EDGE_PAIR_COVERED;
        } else {
            s_edgePairs[kFaceEdges[face][j]][edge] |= EDGE_PAIR_COVERED;
        }
    }
}

// ── Faces ───────────────────────────────────────────────────────────────────

/** What the tests of one face share. The face belongs to B if `faceIsOfB`. */
struct FaceTest {
    const phVec4* half;           // of the box with the face
    const phVec4* offset;         // from its origin to its center
    phImpactListLayout* impacts;
    BoxPairMatrices matrices;
    float margin;
    int face;
    bool faceIsOfB;
    phVec4 worldNormal;           // of the face

    phVec4 ToWorld(const phVec4& local) const {
        return phTransformPoint(*matrices.face, local);
    }
    bool Take(const phVec4& onOther, const phVec4& onFace, float depth) const {
        return TakeOverlap(&onOther, &onFace, &worldNormal, depth, matrices.other, matrices.otherLast, matrices.face,
                           matrices.faceLast, margin);
    }
    /** From B to A, whichever box the face belongs to. */
    phVec4 ImpactNormal() const {
        return faceIsOfB ? worldNormal : -worldNormal;
    }
    void MarkCorner(int corner) const {
        MarkCornerOnFace(corner, face, faceIsOfB);
    }
};

/** Kind and elements of one impact. */
struct ImpactElements {
    uint32_t kind;
    int elementA;
    int elementB;
};

static ImpactElements CornerElements(const FaceTest& test, int corner) {
    if (test.faceIsOfB) {
        return {PH_IMPACT_FACE_ON_B, corner, test.face};
    }
    return {PH_IMPACT_FACE_ON_A, test.face, corner};
}

/** An edge of one box crosses an edge of a face: the edge is named by its two faces, the other by face and side. */
static ImpactElements EdgeElements(const FaceTest& test, int edge, int faceSide) {
    const int edgeElement = kBoxEdgeFaces[edge][0] * 4 + kBoxEdgeFaces[edge][1];
    const int faceElement = test.face * 4 + faceSide;
    if (test.faceIsOfB) {
        return {PH_IMPACT_GENERAL, edgeElement, faceElement};
    }
    return {PH_IMPACT_GENERAL, faceElement, edgeElement};
}

static void AddBoxImpact(const FaceTest& test, const phVec4& position, const phVec4& onOther, const phVec4& normal,
                         float depth, const ImpactElements& elements) {
    phImpactList_Add(test.impacts, &position, &onOther, &normal, depth, elements.kind, elements.elementA,
                     elements.elementB, nullptr, 0);
}

/** One corner of the other box behind the face. */
static void TestCornerOnFace(const FaceTest& test, int corner, float depth) {
    const phVec4& local = s_otherCorners[corner];
    const int axis = test.face / 2;
    for (int i = 0; i < 3; i++) {
        if (i != axis && !(fabsf(Lane(local, i)) <= Lane(*test.half, i))) {
            test.MarkCorner(corner);
            return;
        }
    }
    const phVec4 position = test.ToWorld(*test.offset + local);
    const phVec4 onOther = phSubtractScaled(position, test.worldNormal, depth);
    if (test.Take(position, onOther, depth)) {
        const phVec4 normal = test.ImpactNormal();
        test.impacts->m_count = test.impacts->m_firstOfPair;
        AddBoxImpact(test, position, onOther, normal, depth, CornerElements(test, corner));
        s_contactCount = 1;
        test.MarkCorner(corner);
        return;
    }
    // The original takes the normal in world space here, although the corners are local.
    const float reach = fabsf(phDot3(*test.half, test.worldNormal));
    for (int i = 0; i < 8; i++) {
        if (i != corner && reach > phDot3(s_otherCorners[i], test.worldNormal)) {
            test.MarkCorner(i);
        }
    }
    test.MarkCorner(corner);
}

/** Two parallel faces: the corners of their common area. Returns false if the boxes are apart. */
static bool TestFaceOnFace(const FaceTest& test, int corner, const int* signs) {
    test.MarkCorner(corner);
    if (!test.faceIsOfB) {
        return true;  // already done from the side of B
    }

    const int face = test.face;
    const phVec4& normal = kBoxFaceNormals[face];
    phVec4 corners[8];  // of the box with the face
    for (int i = 0; i < 4; i++) {
        corners[i] = {test.half->x * kBoxCornerSigns[i].x, test.half->y * kBoxCornerSigns[i].y,
                      test.half->z * kBoxCornerSigns[i].z, 0.0f};
    }
    for (int i = 0; i < 4; i++) {
        corners[i + 4] = -corners[i ^ 2];
    }
    int otherFace = -1;
    phVec4 otherNormal = {0.0f, 1.0f, 0.0f, 0.0f};
    for (int i = 0; i < 3 && otherFace < 0; i++) {
        if (signs[i] == 1) {
            otherFace = i * 2;
            otherNormal = s_otherAxes[i];
        } else if (signs[i] == -1) {
            otherFace = i * 2 + 1;
            otherNormal = -s_otherAxes[i];
        }
    }

    // The two faces run around in opposite directions, so one is read backwards.
    float otherOutline[4][2];
    float outline[4][2];
    for (int i = 0; i < 4; i++) {
        phBox_ProjectOnFace(&s_otherCorners[kFaceCorners[otherFace][i]].x, face, otherOutline[i]);
        phBox_ProjectOnFace(&corners[kFaceCorners[face][3 - i]].x, face, outline[i]);
        for (int j = 0; j < 4; j++) {
            s_edgePairs[kFaceEdges[otherFace][i]][kFaceEdges[face][j]] |= EDGE_PAIR_COVERED;
        }
    }
    phPolygonOverlapPoint shared[8];
    const int sharedCount = phPolygons_Overlap(4, otherOutline, 4, outline, shared);
    if (sharedCount == 0) {
        return true;
    }

    int count = 0;
    phVec4 positions[8];
    float depths[8];
    ImpactElements elements[8];
    const phVec4& faceCorner = corners[kFaceCorners[face][0]];
    for (int i = 0; i < sharedCount; i++) {
        const phPolygonOverlapPoint& point = shared[i];
        phVec4 position;
        phVec4 direction = normal;
        float depth;
        ImpactElements element = {static_cast<uint32_t>(point.m_type), 0, 0};
        if (point.m_type == PH_OVERLAP_CROSSING) {
            const int next = point.m_indexA + 1 == 4 ? 0 : point.m_indexA + 1;
            const phVec4& from = s_otherCorners[kFaceCorners[otherFace][point.m_indexA]];
            const phVec4& to = s_otherCorners[kFaceCorners[otherFace][next]];
            position = phRoundedScale(to - from, point.m_t[0]) + from;
            depth = phDot3(faceCorner - position, normal);
            element.elementA = otherFace * 4 + point.m_indexA;
            // The sides of the outline that was read backwards.
            element.elementB = face * 4 + (point.m_indexB == 0 ? 2 : point.m_indexB == 2 ? 0 : point.m_indexB);
        } else if (point.m_type == PH_OVERLAP_CORNER_A) {
            element.elementA = kFaceCorners[otherFace][point.m_indexA];
            element.elementB = face;
            position = s_otherCorners[element.elementA];
            depth = phDot3(faceCorner - position, normal);
        } else {
            element.elementA = otherFace;
            element.elementB = kFaceCorners[face][3 - point.m_indexB];
            position = corners[element.elementB];
            direction = otherNormal;
            depth = phDot3(s_otherCorners[kFaceCorners[otherFace][0]] - position, otherNormal);
        }
        if (depth >= 0.0f) {
            positions[count] = phAddScaled(position, direction, depth * 0.5f) + *test.offset;
            depths[count] = depth;
            elements[count] = element;
            count++;
        }
    }
    if (count == 0) {
        return false;
    }

    phVec4 sum = positions[0];
    float depthSum = depths[0];
    for (int i = 1; i < count; i++) {
        sum = sum + positions[i];
        depthSum += depths[i];
    }
    const float inverse = 1.0f / static_cast<float>(count);
    const phVec4 average = test.ToWorld(sum * inverse);
    const float averageDepth = inverse * depthSum;
    if (!test.Take(average, phSubtractScaled(average, test.worldNormal, averageDepth), averageDepth)) {
        return true;
    }
    test.impacts->m_count = test.impacts->m_firstOfPair;
    for (int i = 0; i < count; i++) {
        const phVec4 impactNormal =
            elements[i].kind == PH_IMPACT_FACE_ON_A ? -phRotate(*test.matrices.face, otherNormal) : test.worldNormal;
        const phVec4 position = test.ToWorld(positions[i]);
        AddBoxImpact(test, position, phSubtractScaled(position, impactNormal, depths[i]), impactNormal, depths[i],
                     elements[i]);
    }
    s_contactCount = count;
    return true;
}

/** The edge between the two faces given by the signs, one of which is 0. */
static int EdgeBySigns(const int* signs) {
    const int x = signs[0];
    const int y = signs[1];
    const int z = signs[2];
    if (x == 0) {
        return y == 1 ? (z == 1 ? 0 : 4) : (z == 1 ? 2 : 6);
    }
    if (x == 1) {
        return y == 1 ? 8 : y != 0 ? 11 : z == 1 ? 3 : 7;
    }
    return y == 1 ? 9 : y != 0 ? 10 : z == 1 ? 1 : 5;
}

/** An edge that is parallel to the face: the two ends of the part above it. Returns false if the boxes are apart. */
static bool TestEdgeOnFace(const FaceTest& test, int corner, const int* signs) {
    const int edge = EdgeBySigns(signs);
    MarkEdgeOnFace(edge, test.face, test.faceIsOfB);
    int otherCorner = kBoxEdgeCorners[edge][0];
    if (otherCorner == corner) {
        otherCorner = kBoxEdgeCorners[edge][1];
    }
    const phVec4& normal = kBoxFaceNormals[test.face];
    const phVec4& start = s_otherCorners[corner];
    const phVec4 delta = s_otherCorners[otherCorner] - start;
    float first, last;
    int firstSide, lastSide;
    if (!phRectangle_ClipLine(&start, &delta, &normal, test.half, &first, &last, &firstSide, &lastSide)) {
        test.MarkCorner(corner);
        test.MarkCorner(otherCorner);
        return true;
    }
    if (first < 0.0f) {
        first = 0.0f;
    }
    if (last > 1.0f) {
        last = 1.0f;
    }

    const float height = fabsf(phDot3(*test.half, normal));
    const phVec4 firstLocal = phRoundedScale(delta, first) + start;
    const phVec4 lastLocal = phRoundedScale(delta, last) + start;
    const float firstDepth = height - phDot3(firstLocal, normal);
    const float lastDepth = height - phDot3(lastLocal, normal);
    const bool firstIsBehind = firstDepth >= 0.0f;
    const bool lastIsBehind = lastDepth >= 0.0f;
    if (!firstIsBehind && !lastIsBehind) {
        return false;
    }

    // Half way between the two surfaces.
    const phVec4 firstPosition = test.ToWorld(phRoundedScale(normal, firstDepth * 0.5f) + firstLocal + *test.offset);
    const phVec4 lastPosition =
        firstIsBehind && lastIsBehind
            ? phAddScaled(test.ToWorld(lastLocal + *test.offset), test.worldNormal, lastDepth * 0.5f)
            : test.ToWorld(phRoundedScale(normal, lastDepth * 0.5f) + lastLocal + *test.offset);
    const phVec4 impactNormal = test.ImpactNormal();
    if (firstIsBehind && lastIsBehind) {
        const phVec4 onOtherFirst = phSubtractScaled(firstPosition, test.worldNormal, firstDepth);
        const phVec4 onOtherLast = phSubtractScaled(lastPosition, test.worldNormal, lastDepth);
        const phVec4 average = phScale3(lastPosition + firstPosition, 0.5f);
        const phVec4 onOther = phScale3(onOtherLast + onOtherFirst, 0.5f);
        if (!test.Take(average, onOther, (lastDepth + firstDepth) * 0.5f)) {
            return true;
        }
        ImpactElements elements = EdgeElements(test, edge, firstSide);
        if (first == 0.0f) {
            test.MarkCorner(corner);
            elements = CornerElements(test, corner);
        }
        if (last <= first) {
            test.impacts->m_count = test.impacts->m_firstOfPair;
            AddBoxImpact(test, firstPosition, onOtherFirst, impactNormal, firstDepth, elements);
            s_contactCount = 1;
            return true;
        }
        ImpactElements lastElements = EdgeElements(test, edge, lastSide);
        if (last == 1.0f) {
            test.MarkCorner(otherCorner);
            lastElements = CornerElements(test, otherCorner);
        }
        test.impacts->m_count = test.impacts->m_firstOfPair;
        AddBoxImpact(test, firstPosition, onOtherFirst, impactNormal, firstDepth, elements);
        AddBoxImpact(test, lastPosition, onOtherLast, impactNormal, lastDepth, lastElements);
        s_contactCount = 2;
        return true;
    }

    // Only one end is behind the face.
    const bool endsAtCorner = firstIsBehind ? first == 0.0f : last == 1.0f;
    const int end = firstIsBehind ? corner : otherCorner;
    ImpactElements elements;
    if (endsAtCorner) {
        test.MarkCorner(end);
        elements = CornerElements(test, end);
    } else {
        elements = EdgeElements(test, edge, firstIsBehind ? firstSide : lastSide);
        if (!firstIsBehind && !test.faceIsOfB) {
            elements.elementA = test.face * 4 + 2;  // the original does not use the side here
        }
    }
    const phVec4& position = firstIsBehind ? firstPosition : lastPosition;
    const float depth = firstIsBehind ? firstDepth : lastDepth;
    const phVec4 onOther = phSubtractScaled(position, impactNormal, depth);
    if (test.Take(position, onOther, depth)) {
        test.impacts->m_count = test.impacts->m_firstOfPair;
        AddBoxImpact(test, position, onOther, impactNormal, depth, elements);
        s_contactCount = 1;
    }
    return true;
}

/**
 * @ 0x822A9490 | size: 0x1860
 *
 * Tries the six faces of one box against the other one, whose corners are in
 * s_otherCorners. Sets s_contactCount to -1 if a face separates the boxes.
 */
static void TestBoxFaces(const phVec4* half, const phVec4* offset, phImpactListLayout* impacts, uint8_t facesAreOfB,
                         const phMat44* otherMatrix, const phMat44* otherLast, const phMat44* faceMatrix,
                         const phMat44* faceLast, float margin) {
    FaceTest test;
    test.half = half;
    test.offset = offset;
    test.impacts = impacts;
    test.matrices.other = otherMatrix;
    test.matrices.otherLast = otherLast;
    test.matrices.face = faceMatrix;
    test.matrices.faceLast = faceLast;
    test.margin = margin;
    test.faceIsOfB = facesAreOfB != 0;
    for (int face = 0; face < 6; face++) {
        test.face = face;
        const phVec4& normal = kBoxFaceNormals[face];
        test.worldNormal = phRotate(*faceMatrix, normal);

        // The corner of the other box that lies deepest behind this face.
        const int axis = face / 2;
        const bool negative = (face & 1) != 0;
        int signs[3];  // of the other box's axes on the way in, 0 at a right angle
        int bits = 0;
        for (int i = 0; i < 3; i++) {
            const int exact = facesAreOfB ? s_exactSign[i][axis] : s_exactSign[axis][i];
            const int sign = facesAreOfB ? s_axisSign[i][axis] : s_axisSign[axis][i];
            signs[i] = negative ? sign : -sign;
            if ((exact >= 0) == negative) {
                bits |= 1 << i;
            }
        }
        const int corner = static_cast<int>(kCornerBySigns[bits]);
        const float depth = fabsf(phDot3(*half, normal)) - phDot3(s_otherCorners[corner], normal);
        if (depth < 0.0f) {
            s_contactCount = -1;
            return;
        }

        const int zeros = (signs[0] == 0 ? 1 : 0) + (signs[1] == 0 ? 1 : 0) + (signs[2] == 0 ? 1 : 0);
        bool touches = true;
        if (zeros == 0) {
            TestCornerOnFace(test, corner, depth);
        } else if (zeros == 1) {
            touches = TestEdgeOnFace(test, corner, signs);
        } else {
            touches = TestFaceOnFace(test, corner, signs);
        }
        if (!touches) {
            s_contactCount = -1;
            return;
        }
    }
}

// ── Edges ───────────────────────────────────────────────────────────────────

static bool SameSign(float a, float b) {
    return std::signbit(a) == std::signbit(b);
}

/**
 * Slot 30 @ 0x822A8000 | size: 0xCA0
 *
 * Contacts between this box (object A) and another one (object B).
 */
bool phBoundBox::FindImpactsToBox(phImpactListLayout* impacts) {
    if (kMaxImpacts - impacts->m_count < 8) {
        if (g_phCollisionFlags & 0x200) {
            rage_DebugLog("phBoundBox::FindImpactsToBox() exceeded MAX_NUM_IMPACTS\n");
        }
        return false;
    }
    const phMat44* matrixA = Matrix(impacts->m_pMatrix[0]);
    const phMat44* matrixB = Matrix(impacts->m_pMatrix[1]);
    const phBound* boxB = phGuestPtr<phBound>(impacts->m_pBound[1]);
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            s_axisDot[i][j] = phDot3(matrixA->row[i], matrixB->row[j]);
        }
    }
    memset(s_edgePairs, 0, sizeof s_edgePairs);
    s_timeLimit = g_cm_frameTime * 1.5f;

    phVec4 toA = -(matrixB->row[3] - matrixA->row[3]);
    if (m_hasCentroidOffset) {
        toA = toA + phRotate(*matrixA, m_centroidOffset);
    }
    phVec4 centerA = phUnrotate(*matrixB, toA);  // in the frame of B
    if (boxB->m_hasCentroidOffset) {
        centerA = centerA - boxB->m_centroidOffset;
    }
    const phVec4 halfA = HalfExtents(this);
    const phVec4 halfB = HalfExtents(boxB);
    const phVec4 zero = {0.0f, 0.0f, 0.0f, 0.0f};
    const float margin = g_phNearlyStillDistance;

    PlaceOtherCorners(&halfA, &centerA, true);
    ClassifyAxes();
    s_contactCount = 0;
    const phVec4 offsetB = boxB->m_hasCentroidOffset ? boxB->m_centroidOffset : zero;
    TestBoxFaces(&halfB, &offsetB, impacts, 1, matrixA, &impacts->m_lastMatrix[0], matrixB, &impacts->m_lastMatrix[1],
                 margin);
    if (s_contactCount == -1) {
        impacts->m_count = impacts->m_firstOfPair;
        return false;
    }

    const phVec4 centerB = -phUnrotate(*matrixA, phRotate(*matrixB, centerA));  // in the frame of A
    PlaceOtherCorners(&halfB, &centerB, false);
    const phVec4 offsetA = m_hasCentroidOffset ? m_centroidOffset : zero;
    TestBoxFaces(&halfA, &offsetA, impacts, 0, matrixB, &impacts->m_lastMatrix[1], matrixA, &impacts->m_lastMatrix[0],
                 margin);
    if (s_contactCount == -1) {
        impacts->m_count = impacts->m_firstOfPair;
        return false;
    }

    phVec4 normalsB[6];  // of the faces of B in the frame of A
    for (int i = 0; i < 3; i++) {
        normalsB[i * 2] = s_otherAxes[i];
        normalsB[i * 2 + 1] = -s_otherAxes[i];
    }
    for (int i = 0; i < 12; i++) {
        const phVec4& signs0 = kBoxCornerSigns[kBoxEdgeCorners[i][0]];
        const phVec4& signs1 = kBoxCornerSigns[kBoxEdgeCorners[i][1]];
        const phVec4 startA = {halfA.x * signs0.x, halfA.y * signs0.y, halfA.z * signs0.z, 0.0f};
        const phVec4 endA = {halfA.x * signs1.x, halfA.y * signs1.y, halfA.z * signs1.z, 0.0f};
        const phVec4 deltaA = {(signs1.x - signs0.x) * halfA.x, (signs1.y - signs0.y) * halfA.y,
                               (signs1.z - signs0.z) * halfA.z, 0.0f};
        const phVec4& normalA0 = kBoxFaceNormals[kBoxEdgeFaces[i][0]];
        const phVec4& normalA1 = kBoxFaceNormals[kBoxEdgeFaces[i][1]];
        for (int j = 0; j < 12; j++) {
            if (s_edgePairs[i][j] != (EDGE_PAIR_A_FACE | EDGE_PAIR_B_FACE)) {
                continue;
            }
            // Each edge must pass between the two faces of the other, and the edges must face each other.
            const phVec4& normalB0 = normalsB[kBoxEdgeFaces[j][0]];
            const phVec4& normalB1 = normalsB[kBoxEdgeFaces[j][1]];
            const phVec4& startB = s_otherCorners[kBoxEdgeCorners[j][0]];
            const phVec4& endB = s_otherCorners[kBoxEdgeCorners[j][1]];
            const phVec4 deltaB = endB - startB;
            const phVec4 outwardA = normalA0 + normalA1;
            if (SameSign(phDot3(deltaA, normalB1), phDot3(deltaA, normalB0)) ||
                SameSign(phDot3(deltaB, normalA1), phDot3(deltaB, normalA0)) ||
                phDot3(outwardA, normalB0 + normalB1) >= 0.0f) {
                continue;
            }
            phVec4 normal, onA, onB;
            float depth;
            uint8_t crosses;
            phEdges_Overlap(&startA, &endA, &deltaA, &startB, &endB, &deltaB, &normal, &onA, &onB, &depth, &crosses,
                            nullptr);
            if (!crosses) {
                continue;
            }
            const float alongB0 = phDot3(normal, normalB0);
            const float alongB1 = phDot3(normal, normalB1);
            if (alongB0 > 0.0f && alongB1 > 0.0f) {
                impacts->m_count = impacts->m_firstOfPair;
                return false;  // this axis separates the boxes
            }
            if (alongB0 > 0.0f || alongB1 > 0.0f || phDot3(normal, centerB) <= 0.0f) {
                continue;  // the normal must point from the center of A to that of B
            }
            const phVec4 position =
                phTransformPoint(*matrixA, m_hasCentroidOffset ? onB + m_centroidOffset : onB);
            const phVec4 worldNormal = phRotate(*matrixA, zero - normal);
            const phVec4 positionB = phSubtractScaled(position, worldNormal, depth);
            if (TakeOverlap(&position, &positionB, &worldNormal, depth, matrixA, &impacts->m_lastMatrix[0], matrixB,
                            &impacts->m_lastMatrix[1], margin)) {
                impacts->m_count = impacts->m_firstOfPair;
                phImpactList_Add(impacts, &position, &positionB, &worldNormal, depth, PH_IMPACT_GENERAL, i, j, nullptr,
                                 0);
                s_contactCount = 1;
            }
        }
    }
    return impacts->m_count > impacts->m_firstOfPair;
}
