/**
 * ph_bound_box_tests.cpp — segments and spheres against a rage::phBoundBox.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The tests work in a frame around the centre of the box, where the box is
 * given by its half extents. Faces come in the order +x, -x, +y, -y, +z, -z,
 * so face / 2 is the axis.
 */
#include "ph_bound_box.hpp"
#include "ph_impact_list.hpp"
#include "ph_segment_tests.hpp"
#include "ph_sphere_sweep.hpp"

#include <cmath>

/** Outward normal of each face. @ 0x825CBAE0 */
const phVec4 kBoxFaceNormals[6] = {
    {1.0f, 0.0f, 0.0f, 0.0f},  {-1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, -1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f},  {0.0f, 0.0f, -1.0f, 0.0f},
};

/** Outward direction of each edge. @ 0x825CBB40 */
static const phVec4 kEdgeNormals[12] = {
    {0.0f, 0.707106781f, 0.707106781f, 0.0f},   {-0.707106781f, 0.0f, 0.707106781f, 0.0f},
    {0.0f, -0.707106781f, 0.707106781f, 0.0f},  {0.707106781f, 0.0f, 0.707106781f, 0.0f},
    {0.0f, 0.707106781f, -0.707106781f, 0.0f},  {-0.707106781f, 0.0f, -0.707106781f, 0.0f},
    {0.0f, -0.707106781f, -0.707106781f, 0.0f}, {0.707106781f, 0.0f, -0.707106781f, 0.0f},
    {0.707106781f, 0.707106781f, 0.0f, 0.0f},   {-0.707106781f, 0.707106781f, 0.0f, 0.0f},
    {-0.707106781f, -0.707106781f, 0.0f, 0.0f}, {0.707106781f, -0.707106781f, 0.0f, 0.0f},
};

/** Signs of each corner. @ 0x825CBC00 */
const phVec4 kBoxCornerSigns[8] = {
    {1.0f, 1.0f, 1.0f, 0.0f},  {-1.0f, 1.0f, 1.0f, 0.0f},  {-1.0f, -1.0f, 1.0f, 0.0f},  {1.0f, -1.0f, 1.0f, 0.0f},
    {1.0f, 1.0f, -1.0f, 0.0f}, {-1.0f, 1.0f, -1.0f, 0.0f}, {-1.0f, -1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, -1.0f, 0.0f},
};

/** The two faces that meet in each edge. @ 0x8202CE80 */
const int16_t kBoxEdgeFaces[12][2] = {{2, 4}, {1, 4}, {3, 4}, {0, 4}, {2, 5}, {1, 5},
                                      {3, 5}, {0, 5}, {0, 2}, {1, 2}, {1, 3}, {0, 3}};

/** The two corners of each edge. @ 0x8202CEE0 */
const int16_t kBoxEdgeCorners[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
                                        {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};

/** First corner of each face: column 0 of the face table at 8202CF10. */
static const uint16_t kFaceFirstCorner[6] = {4, 2, 1, 7, 3, 5};

static float* Lanes(phVec4* v) {
    return &v->x;
}
static const float* Lanes(const phVec4& v) {
    return &v.x;
}

/** A corner of the box around its centre. */
static phVec4 Corner(const phVec4& half, int corner) {
    return {kBoxCornerSigns[corner].x * half.x, kBoxCornerSigns[corner].y * half.y, kBoxCornerSigns[corner].z * half.z,
            0.0f};
}

static bool IsInsideBox(const phVec4& half, const phVec4& p) {
    return !(p.x > half.x) && !(p.x < -half.x) && !(p.y > half.y) && !(p.y < -half.y) && !(p.z > half.z) &&
           !(p.z < -half.z);
}

/** Moves a point into the frame of the box. m_centroidOffset only counts if its flag is set. */
static phVec4 ToBoxFrame(const phBoundBoxLayout* box, const phVec4& point) {
    return box->m_hasCentroidOffset ? point - box->m_centroidOffset : point;
}
static phVec4 FromBoxFrame(const phBoundBoxLayout* box, const phVec4& point) {
    return box->m_hasCentroidOffset ? point + box->m_centroidOffset : point;
}

static void SetHit(const phBoundBoxLayout* box, phSegmentHit* hit, float t, float depth, int element, int feature,
                   uint8_t outside, const phVec4& position, const phVec4& normal) {
    phSegmentHit_SetCommon(hit, t, depth, static_cast<uint16_t>(element), box->m_materialId, outside);
    hit->m_feature = static_cast<uint16_t>(feature);
    hit->m_position = position;
    hit->m_normal = normal;
}

// ── Which part of the box is nearest ────────────────────────────────────────

/**
 * @ 0x822A6A40 | size: 0x330
 *
 * The part of the box nearest to a point outside: a phPolygonFeature and the
 * index of the vertex, edge or face. Both are -1 for a point inside.
 */
void phBox_NearestFeature(const phVec4* half, const phVec4* point, int* outFeature, int* outIndex) {
    struct Cell {
        int8_t feature;
        int8_t index;
    };
    static const Cell kCells[27] = {
        {0, 6}, {1, 6},  {0, 7}, {1, 5}, {2, 5},   {1, 7}, {0, 5}, {1, 4}, {0, 4},  // below -z
        {1, 10}, {2, 3}, {1, 11}, {2, 1}, {-1, -1}, {2, 0}, {1, 9}, {2, 2}, {1, 8},
        {0, 2}, {1, 2},  {0, 3}, {1, 1}, {2, 4},   {1, 3}, {0, 1}, {1, 0}, {0, 0},  // above +z
    };
    int cell = 0;
    int stride = 1;
    for (int axis = 0; axis < 3; axis++) {
        const float p = Lanes(*point)[axis];
        const float h = Lanes(*half)[axis];
        if (p > -h) {
            cell += p >= h ? 2 * stride : stride;
        }
        stride *= 3;
    }
    *outFeature = kCells[cell].feature;
    *outIndex = kCells[cell].index;
}

/** @ 0x822A6D70 | size: 0xB0. The face nearest to a point inside. */
int phBox_NearestFace(const phVec4* half, const phVec4* point) {
    int face = -1;
    float nearest = 3.40282347e+38f;
    for (int i = 0; i < 6; i++) {
        const float h = Lanes(*half)[i / 2];
        const float p = Lanes(*point)[i / 2];
        const float distance = i & 1 ? h + p : h - p;
        if (distance < nearest) {
            nearest = distance;
            face = i;
        }
    }
    return face;
}

/** The axis with the shortest way out, and that distance. */
static int NearestAxis(const phVec4& half, const phVec4& point, float* outDistance) {
    const float x = half.x - fabsf(point.x);
    const float y = half.y - fabsf(point.y);
    const float z = half.z - fabsf(point.z);
    const int axis = x <= y ? (x <= z ? 0 : 2) : (y <= z ? 1 : 2);
    *outDistance = axis == 0 ? x : axis == 1 ? y : z;
    return axis;
}

// ── Points and segments ─────────────────────────────────────────────────────

/** Slot 18 @ 0x822AACF0 | size: 0x1C0. `hit` may be null and gets the nearest point of the surface. */
uint8_t phBoundBox_ContainsPoint(const void* self, const phVec4* point, phSegmentHit* hit) {
    const phBoundBoxLayout* box = phLayout<phBoundBoxLayout>(self);
    const phVec4 half = ToBoxFrame(box, box->m_boxMax);
    const phVec4 local = ToBoxFrame(box, *point);
    if (fabsf(local.x) > half.x || fabsf(local.y) > half.y || fabsf(local.z) > half.z) {
        return 0;
    }
    if (hit != nullptr) {
        float depth;
        const int axis = NearestAxis(half, local, &depth);
        const int face = axis * 2 + (Lanes(local)[axis] < 0.0f ? 1 : 0);
        const phVec4& normal = kBoxFaceNormals[face];
        SetHit(box, hit, 0.0f, depth, face, PH_POLYGON_FACE, 0, normal * depth + *point, normal);
    }
    return 1;
}

/** Slot 19 @ 0x822AAEB0 | size: 0x168. The segment must end below the face that it enters. */
uint8_t phBoundBox_TestSegment(const void* self, const phSegment* segment, phSegmentHit* hit, float maxT) {
    const phBoundBoxLayout* box = phLayout<phBoundBoxLayout>(self);
    const phVec4 delta = segment->end - segment->start;
    float first, last;
    phVec4 firstNormal, lastNormal;
    int firstFace, lastFace;
    if (phBox_TestSegment(&segment->start, &delta, &box->m_boxMin, &box->m_boxMax, &first, &firstNormal, &firstFace,
                          &last, &lastNormal, &lastFace) == 0) {
        return 0;
    }
    if (!(first < maxT)) {
        return 0;
    }
    const phVec4& normal = kBoxFaceNormals[firstFace];
    const float depth = -phDot3(segment->end - box->m_corners[kFaceFirstCorner[firstFace]], normal);
    if (!(depth > 0.0f)) {
        return 0;
    }
    if (hit != nullptr) {
        SetHit(box, hit, first, depth, firstFace, PH_POLYGON_FACE, 1, delta * first + segment->start, normal);
    }
    return 1;
}

/**
 * Slot 20 @ 0x822AB018 | size: 0x2C8
 *
 * Both crossings: `first` for one before `maxT`, `last` for one after `minT`.
 * Either may be null. A single crossing can fill both but counts once.
 */
int phBoundBox_TestSegmentBothWays(const void* self, const phSegment* segment, phSegmentHit* first, phSegmentHit* last,
                                   float maxT, float minT) {
    const phBoundBoxLayout* box = phLayout<phBoundBoxLayout>(self);
    const phVec4 delta = segment->end - segment->start;
    float t[2];
    phVec4 normal[2];
    int face[2];
    const int crossings = phBox_TestSegment(&segment->start, &delta, &box->m_boxMin, &box->m_boxMax, &t[0], &normal[0],
                                            &face[0], &t[1], &normal[1], &face[1]);
    if (crossings <= 0) {
        return 0;
    }
    const phVec4& corner = box->m_corners[kFaceFirstCorner[face[0]]];
    const uint8_t startsOutside = phDot3(segment->start - corner, normal[0]) > 0.0f;

    int hits = 0;
    if (t[0] < maxT) {
        hits = 1;
        if (first != nullptr) {
            SetHit(box, first, t[0], 0.0f, face[0], PH_POLYGON_FACE, startsOutside, delta * t[0] + segment->start,
                   normal[0]);
        }
    }
    const int second = crossings == 2 ? 1 : 0;
    if ((crossings == 2 || crossings == 1) && t[second] > minT) {
        hits += second;
        if (last != nullptr) {
            SetHit(box, last, t[second], 0.0f, face[second], PH_POLYGON_FACE, startsOutside,
                   delta * t[second] + segment->start, normal[second]);
        }
    }
    return hits;
}

// ── Spheres ─────────────────────────────────────────────────────────────────

/** Slot 21 @ 0x822AB2E0 | size: 0x788. Tests a sphere given in local space. */
uint8_t phBoundBox_TestSphere(const void* self, const phVec4* centre, float radius, phSegmentHit* hit) {
    const phBoundBoxLayout* box = phLayout<phBoundBoxLayout>(self);
    const phVec4 half = ToBoxFrame(box, box->m_boxMax);
    const phVec4 local = ToBoxFrame(box, *centre);
    for (int axis = 0; axis < 3; axis++) {
        const float reach = Lanes(half)[axis] + radius;
        if (Lanes(local)[axis] > reach || Lanes(local)[axis] < -reach) {
            return 0;
        }
    }

    int feature, index;
    phBox_NearestFeature(&half, &local, &feature, &index);
    phVec4 position = half;
    phVec4 normal = {0.0f, 0.0f, 0.0f, 0.0f};
    switch (feature) {
        case PH_POLYGON_VERTEX: {
            position = Corner(half, index);
            const phVec4 away = local - position;
            const float distanceSq = phDot3(away, away);
            if (distanceSq > radius * radius) {
                return 0;
            }
            if (hit == nullptr) {
                return 1;
            }
            float distance = 0.0f;
            if (distanceSq > 1e-12f) {
                distance = sqrtf(distanceSq);
                normal = phScale3(away, 1.0f / distance);
            } else {
                normal = phNormalize3(kBoxCornerSigns[index]);
            }
            SetHit(box, hit, 0.0f, radius - distance, index, feature, 1, FromBoxFrame(box, position), normal);
            return 1;
        }

        case PH_POLYGON_EDGE: {
            // Two axes across the edge, where the nearest point lies on the faces, and one along it.
            const int faceA = kBoxEdgeFaces[index][0];
            const int faceB = kBoxEdgeFaces[index][1];
            const int axisA = faceA / 2;
            const int axisB = faceB / 2;
            const int along = 3 - axisB - axisA;
            const float edgeA = Lanes(half)[axisA] * Lanes(kBoxFaceNormals[faceA])[axisA];
            const float edgeB = Lanes(half)[axisB] * Lanes(kBoxFaceNormals[faceB])[axisB];
            const float awayA = Lanes(local)[axisA] - edgeA;
            const float awayB = Lanes(local)[axisB] - edgeB;
            const float distanceSq = awayB * awayB + awayA * awayA;
            if (distanceSq > radius * radius) {
                return 0;
            }
            if (hit == nullptr) {
                return 1;
            }
            float distance = 0.0f;
            if (distanceSq > 1e-12f) {
                distance = sqrtf(distanceSq);
                Lanes(&normal)[axisA] = awayA * (1.0f / distance);
                Lanes(&normal)[axisB] = awayB * (1.0f / distance);
            } else {
                normal = kEdgeNormals[index];
            }
            Lanes(&position)[axisA] = edgeA;
            Lanes(&position)[axisB] = edgeB;
            Lanes(&position)[along] = Lanes(local)[along];
            SetHit(box, hit, 0.0f, radius - distance, index, feature, 1, FromBoxFrame(box, position), normal);
            return 1;
        }

        case PH_POLYGON_FACE: {
            if (hit == nullptr) {
                return 1;
            }
            const int axis = index / 2;
            position = local;
            position.w = half.w;
            Lanes(&position)[axis] = Lanes(kBoxFaceNormals[index])[axis] * Lanes(half)[axis];
            const float depth = radius - fabsf(Lanes(local)[axis]) + Lanes(half)[axis];
            SetHit(box, hit, 0.0f, phSelect(-depth, 0.0f, depth), index, PH_POLYGON_FACE, 1,
                   FromBoxFrame(box, position), kBoxFaceNormals[index]);
            return 1;
        }

        default: {  // the centre is inside
            if (hit == nullptr) {
                return 1;
            }
            float distance;
            const int axis = NearestAxis(half, local, &distance);
            const float sign = Lanes(local)[axis] > 0.0f ? 1.0f : -1.0f;
            Lanes(&normal)[axis] = sign;
            position = local;
            position.w = half.w;
            Lanes(&position)[axis] = Lanes(half)[axis] * sign;
            const int face = axis * 2 + (Lanes(position)[axis] > 0.0f ? 0 : 1);
            SetHit(box, hit, 0.0f, distance + radius, face, PH_POLYGON_FACE, 0, FromBoxFrame(box, position), normal);
            return 1;
        }
    }
}

/**
 * @ 0x822A6E20 | size: 0x630
 *
 * Cuts the path of a sphere at the point (fraction `t`) where it crosses the
 * plane of `face`, keeps the half that comes nearest to the box and names the
 * part of the box that it goes by. With `firstContact` the first half also
 * wins if the sphere touches the box at the crossing.
 */
void phBox_CutSpherePath(float t, int face, const phVec4* half, float radius, phVec4* from, phVec4* to, phVec4* delta,
                         int* outFeature, int* outIndex, uint8_t firstContact) {
    const int axis = face / 2;
    const int b = (axis + 1) % 3;
    const int c = (b + 1) % 3;
    const phVec4 crossing = *delta * t + *from;
    const float pastB = fabsf(Lanes(crossing)[b]) - Lanes(*half)[b];
    const float pastC = fabsf(Lanes(crossing)[c]) - Lanes(*half)[c];
    const float* start = Lanes(*from);
    const float* end = Lanes(*to);
    bool startIsNearer;
    bool touches;
    if (fabsf(Lanes(crossing)[b]) >= Lanes(*half)[b]) {
        if (fabsf(Lanes(crossing)[c]) < Lanes(*half)[c]) {
            startIsNearer = fabsf(start[b]) < fabsf(end[b]);
            touches = fabsf(Lanes(crossing)[b]) < Lanes(*half)[b] + radius;
        } else {
            startIsNearer = start[c] * start[c] + start[b] * start[b] < end[c] * end[c] + end[b] * end[b];
            touches = pastC * pastC + pastB * pastB < radius * radius;
        }
    } else if (fabsf(Lanes(crossing)[c]) >= Lanes(*half)[c]) {
        startIsNearer = fabsf(start[c]) < fabsf(end[c]);
        touches = fabsf(Lanes(crossing)[c]) < Lanes(*half)[c] + radius;
    } else {
        startIsNearer = fabsf(start[axis]) < fabsf(end[axis]);
        touches = true;
    }
    if (startIsNearer || (firstContact && touches)) {
        *to = crossing;
    } else {
        *from = crossing;
    }
    *delta = *to - *from;

    phVec4 middle = phScale3(*to + *from, 0.5f);
    phBox_NearestFeature(half, &middle, outFeature, outIndex);
    if (*outFeature != -1 || firstContact) {
        return;
    }

    // The middle is inside the box: choose by the faces nearest to the two ends.
    const int startFace = phBox_NearestFace(half, from);
    const int endFace = phBox_NearestFace(half, to);
    *outFeature = PH_POLYGON_FACE;
    if (startFace == endFace) {
        *outIndex = startFace;
        return;
    }
    if (startFace / 2 == endFace / 2) {
        // Opposite faces: the nearest of the other four.
        float nearest = 3.40282347e+38f;
        int best = 0;
        for (int i = 0; i < 6; i++) {
            const float h = Lanes(*half)[i / 2];
            const float p = Lanes(*from)[i / 2];
            const float q = Lanes(*to)[i / 2];
            const float larger = p > q ? p : q;
            const float smaller = p > q ? q : p;
            const float distance = i & 1 ? larger + h : h - smaller;
            if (i != startFace && i != endFace && distance < nearest) {
                nearest = distance;
                best = i;
            }
        }
        *outIndex = best;
        return;
    }

    const phVec4 length = *from - *to;
    const float startB = Lanes(*half)[b] - fabsf(start[b]);
    const float startC = Lanes(*half)[c] - fabsf(start[c]);
    const float endB = Lanes(*half)[b] - fabsf(end[b]);
    const float endC = Lanes(*half)[c] - fabsf(end[c]);
    if (sqrtf(phDot3(length, length)) >
        fabsf(startC * startC + startB * startB - (endC * endC + endB * endB))) {
        *outFeature = PH_POLYGON_EDGE;
        for (int edge = 0; edge < 12; edge++) {
            const int16_t* faces = kBoxEdgeFaces[edge];
            if ((faces[0] == startFace && faces[1] == endFace) || (faces[0] == endFace && faces[1] == startFace)) {
                *outIndex = edge;
                return;
            }
        }
        *outIndex = -1;
        return;
    }
    const float startNearer = phSelect(fabsf(start[startFace / 2]) - fabsf(end[startFace / 2]),
                                       fabsf(end[startFace / 2]), fabsf(start[startFace / 2]));
    const float endNearer = phSelect(fabsf(start[endFace / 2]) - fabsf(end[endFace / 2]), fabsf(end[endFace / 2]),
                                     fabsf(start[endFace / 2]));
    *outIndex = Lanes(*half)[startFace / 2] - startNearer < Lanes(*half)[endFace / 2] - endNearer ? startFace : endFace;
}

/** The part of a sphere's path that is tested against one feature of the box. */
struct SpherePath {
    phVec4 from;
    phVec4 to;
    phVec4 delta;
    float fromT;  // place of `from` and `to` on the whole path
    float toT;
    int feature;  // phPolygonFeature, or -1 if the middle is inside the box
    int index;
};

/** How far a point on the plane of a face lies outside that face, or if inside, its negative distance to the edge. */
static float DistanceOutsideFace(const phVec4& half, const phVec4& point, int axis) {
    const int b = (axis + 1) % 3;
    const int c = (b + 1) % 3;
    const float pastB = fabsf(Lanes(point)[b]) - Lanes(half)[b];
    const float pastC = fabsf(Lanes(point)[c]) - Lanes(half)[c];
    if (fabsf(Lanes(point)[b]) > Lanes(half)[b]) {
        return fabsf(Lanes(point)[c]) > Lanes(half)[c] ? sqrtf(pastB * pastB + pastC * pastC) : pastB;
    }
    if (fabsf(Lanes(point)[c]) > Lanes(half)[c]) {
        return pastC;
    }
    return fabsf(pastC) < fabsf(pastB) ? pastC : pastB;
}

/** Finds where the path crosses the planes of the faces and cuts it around the crossing nearest to the box. */
static SpherePath ChooseSpherePath(const phVec4& half, const phVec4& start, const phVec4& travel, float radius,
                                   bool firstContact) {
    int count = 0;
    float times[6];
    int faces[6];
    for (int axis = 0; axis < 3; axis++) {
        if (Lanes(travel)[axis] == 0.0f) {
            continue;
        }
        const float inverse = 1.0f / Lanes(travel)[axis];
        for (int side = 0; side < 2; side++) {
            const float plane = side == 0 ? Lanes(half)[axis] : -Lanes(half)[axis];
            const float t = (plane - Lanes(start)[axis]) * inverse;
            if (t >= 0.0f && t <= 1.0f) {
                times[count] = t;
                faces[count] = axis * 2 + side;
                count++;
            }
        }
    }

    SpherePath path;
    path.from = start;
    path.to = start + travel;
    path.delta = travel;
    path.fromT = 0.0f;
    path.toT = 1.0f;
    path.feature = 0;
    path.index = 0;
    if (count == 0) {
        const phVec4 middle = travel * 0.5f + start;
        phBox_NearestFeature(&half, &middle, &path.feature, &path.index);
        return path;
    }
    if (count == 1) {
        phBox_CutSpherePath(times[0], faces[0], &half, radius, &path.from, &path.to, &path.delta, &path.feature,
                            &path.index, firstContact);
        return path;
    }

    float distances[6];
    float earliest = 2.0f;  // of the crossings where the sphere touches the box
    for (int i = 0; i < count; i++) {
        distances[i] = DistanceOutsideFace(half, travel * times[i] + start, faces[i] / 2);
        if (firstContact && distances[i] < radius && times[i] < earliest) {
            earliest = times[i];
        }
    }
    int best = -1;
    for (int i = 0; i < count; i++) {
        bool isBetter;
        if (!firstContact) {
            isBetter = best == -1 || distances[i] < distances[best];
        } else if (best == -1) {
            // The original compares later crossings with element -1 of both arrays here.
            isBetter = times[i] <= earliest;
        } else if (distances[i] < distances[best] && distances[i] > radius && times[i] < earliest &&
                   (distances[best] > radius || times[i] < times[best])) {
            isBetter = true;
        } else {
            isBetter = times[i] < times[best] && distances[best] < radius;
        }
        if (isBetter) {
            best = i;
        }
    }

    // Only the stretch between the crossings before and after that one matters.
    for (int i = 0; i < count; i++) {
        if (i == best) {
            continue;
        }
        if (times[i] < times[best] && times[i] > path.fromT) {
            path.fromT = times[i];
        } else if (times[i] > times[best] && times[i] < path.toT) {
            path.toT = times[i];
        }
    }
    path.from = travel * path.fromT + start;
    path.to = travel * path.toT + start;
    path.delta = path.to - path.from;
    phBox_CutSpherePath((times[best] - path.fromT) / (path.toT - path.fromT), faces[best], &half, radius, &path.from,
                        &path.to, &path.delta, &path.feature, &path.index, firstContact);
    return path;
}

/** The whole path runs inside the box: push the sphere out through the nearest face. */
static void SetInsideHit(const phBoundBoxLayout* box, const phVec4& half, const phVec4& start, const phVec4& travel,
                         float radius, const SpherePath& path, phSegmentHit* hit) {
    int face = -1;
    float nearest = 3.40282347e+38f;
    for (int i = 0; i < 6; i++) {
        const float h = Lanes(half)[i / 2];
        const float p = Lanes(start)[i / 2];
        const float move = Lanes(travel)[i / 2];
        float distance;
        if (i & 1) {
            distance = move > 0.0f ? h + p + move : h + p;
        } else {
            distance = move < 0.0f ? h - p - move : h - p;
        }
        if (distance < nearest) {
            nearest = distance;
            face = i;
        }
    }
    phVec4 normal = {0.0f, 0.0f, 0.0f, 0.0f};
    Lanes(&normal)[face / 2] = face & 1 ? -1.0f : 1.0f;
    // Unlike the other cases this leaves the position in the frame of the box and gives -1 as the feature.
    SetHit(box, hit, 0.0f, nearest + radius, path.index, path.feature, 0, travel * 0.5f + start, normal);
}

static bool SweepAgainstFace(const phBoundBoxLayout* box, const phVec4& half, const phVec4& start, const phVec4& travel,
                             float radius, float travelLength, const SpherePath& path, phSegmentHit* hit,
                             bool firstContact) {
    const int axis = path.index / 2;
    const float fromHeight = fabsf(Lanes(path.from)[axis]);
    if (firstContact && fromHeight < Lanes(half)[axis] + radius) {
        return false;
    }
    // The lowest point of the sphere where the path comes nearest to the face.
    const phVec4& normal = kBoxFaceNormals[path.index];
    const phVec4 centre = fromHeight >= fabsf(Lanes(path.to)[axis]) ? start + travel : start;
    const phVec4 lowest = centre - normal * radius;
    const float height = Lanes(lowest)[axis];
    const bool sameSide = std::signbit(height) == std::signbit(Lanes(normal)[axis]);
    const float depth = sameSide ? Lanes(half)[axis] - fabsf(height) : Lanes(half)[axis] + fabsf(height);
    if (depth < 0.0f) {
        return false;
    }

    if (firstContact) {
        const float speed = fabsf(Lanes(travel)[axis]);
        const float back = speed > 1e-6f ? depth / speed : 0.0f;
        const phVec4 contact = lowest - travel * back;
        if (fromHeight < fabsf(Lanes(contact)[axis]) || phDot3(contact - start, travel) < 0.0f) {
            return false;
        }
        if (hit != nullptr) {
            SetHit(box, hit, 1.0f - back, back * travelLength, path.index, PH_POLYGON_FACE, 1,
                   FromBoxFrame(box, contact), normal);
        }
        return true;
    }
    if (hit != nullptr) {
        const phVec4 moved = lowest - path.from;
        const float t = travelLength > 1e-6f ? sqrtf(phDot3(moved, moved)) / travelLength : 0.5f;
        SetHit(box, hit, t, depth, path.index, PH_POLYGON_FACE, 1, FromBoxFrame(box, normal * depth + lowest), normal);
    }
    return true;
}

static bool SweepAgainstEdge(const phBoundBoxLayout* box, const phVec4& half, const phVec4& start, const phVec4& travel,
                             float radius, float travelLength, const SpherePath& path, phSegmentHit* hit,
                             bool firstContact) {
    const phVec4 edgeStart = Corner(half, kBoxEdgeCorners[path.index][0]);
    const phVec4 edgeDelta = Corner(half, kBoxEdgeCorners[path.index][1]) - edgeStart;
    if (firstContact) {
        float depth = -1.0f;
        phVec4 position, normal;
        if (!phEdge_TestMovingSphere(&path.from, &path.delta, &path.to, &edgeStart, &edgeDelta, radius,
                                     sqrtf(phDot3(path.delta, path.delta)),
                                     &kBoxFaceNormals[kBoxEdgeFaces[path.index][0]],
                                     &kBoxFaceNormals[kBoxEdgeFaces[path.index][1]], &depth, &position, &normal)) {
            return false;
        }
        if (hit != nullptr) {
            float t = 0.5f;
            if (travelLength > 1e-6f) {
                const phVec4 before = path.to - start;
                depth = travelLength - sqrtf(phDot3(before, before)) + depth;
                t = (travelLength - depth) / travelLength;
            }
            SetHit(box, hit, t, depth, path.index, PH_POLYGON_EDGE, 1, FromBoxFrame(box, position), normal);
        }
        return true;
    }

    float onPath, onEdge;
    phSegments_Nearest(&path.from, &path.delta, &edgeStart, &edgeDelta, &onPath, &onEdge);
    const phVec4 centre = path.delta * onPath + path.from;
    phVec4 away = centre - (edgeDelta * onEdge + edgeStart);
    const float distanceSq = phDot3(away, away);
    const bool inside = IsInsideBox(half, centre);
    if (distanceSq > 1e-12f) {
        if (inside) {
            away = -away;
        } else if (distanceSq > radius * radius) {
            return false;
        }
        if (hit != nullptr) {
            const float distance = sqrtf(distanceSq);
            const phVec4 normal = phScale3(away, 1.0f / distance);
            SetHit(box, hit, 0.0f, inside ? distance + radius : radius - distance, path.index, PH_POLYGON_EDGE, 1,
                   FromBoxFrame(box, centre - normal * distance), normal);
        }
        return true;
    }
    if (hit != nullptr) {
        // The path crosses the edge: push at a right angle to both, away from the centre of the box.
        phVec4 normal = phNormalize3(phCross3(travel, edgeDelta));
        if (phDot3(normal, centre) < 0.0f) {
            normal = -normal;
        }
        const phVec4 position = inside ? normal * radius + centre : centre - normal * radius;
        SetHit(box, hit, 0.0f, radius, path.index, PH_POLYGON_EDGE, 1, FromBoxFrame(box, position), normal);
    }
    return true;
}

static bool SweepAgainstCorner(const phBoundBoxLayout* box, const phVec4& half, const phVec4& start,
                               const phVec4& travel, float radius, float travelLength, const SpherePath& path,
                               phSegmentHit* hit, bool firstContact) {
    const phVec4 corner = Corner(half, path.index);
    if (firstContact) {
        if (phDot3(travel, kBoxCornerSigns[path.index]) > 0.0f) {
            return false;
        }
        const phVec4 direction = phNormalize3(path.delta);
        const phVec4 end = start + travel;
        float depth = 0.0f;
        phVec4 position, normal;
        if (!phVertex_TestMovingSphere(&path.from, &direction, &end, radius * radius, &corner, &depth, &position,
                                       &normal)) {
            return false;
        }
        if (hit != nullptr) {
            float t = 0.5f;
            if (travelLength > 1e-6f) {
                t = (travelLength - depth) / travelLength;
                if (t < 0.0f) {
                    return false;
                }
            }
            SetHit(box, hit, t, depth, path.index, PH_POLYGON_VERTEX, 1, FromBoxFrame(box, position), normal);
        }
        return true;
    }

    float t = -phDot3(path.delta, path.from - corner);
    const float lengthSq = phDot3(path.delta, path.delta);
    t = t <= 0.0f ? 0.0f : lengthSq <= t ? 1.0f : t / lengthSq;
    const phVec4 centre = path.delta * t + path.from;
    const phVec4 away = centre - corner;
    const float distanceSq = phDot3(away, away);
    if (distanceSq > radius * radius) {
        return false;
    }
    if (hit != nullptr) {
        phVec4 normal;
        float depth = radius;
        if (distanceSq > 1e-12f) {
            const float distance = sqrtf(distanceSq);
            normal = phScale3(away, 1.0f / distance);
            depth = IsInsideBox(half, centre) ? distance + radius : radius - distance;
        } else {
            normal = kBoxCornerSigns[path.index] * 0.577350259f;
        }
        SetHit(box, hit, (path.toT - path.fromT) * t + path.fromT, depth, path.index, PH_POLYGON_VERTEX, 1,
               FromBoxFrame(box, centre - normal * (radius - depth)), normal);
    }
    return true;
}

/**
 * Slot 22 @ 0x822ABA68 | size: 0x1620
 *
 * A sphere of `radius` that moves by `travel` (of length `travelLength`) from
 * `start`, in local space. With `firstContact` the hit is where the surfaces
 * first meet, and a sphere that starts inside is ignored; otherwise it is the
 * deepest overlap along the path.
 */
uint8_t phBoundBox_TestMovingSphere(void* self, const phVec4* start, const phVec4* travel, float radius,
                                    float travelLength, phSegmentHit* hit, uint8_t firstContact) {
    const phBoundBoxLayout* box = phLayout<phBoundBoxLayout>(self);
    const phVec4 half = ToBoxFrame(box, box->m_boxMax);
    const phVec4 localStart = ToBoxFrame(box, *start);
    const SpherePath path = ChooseSpherePath(half, localStart, *travel, radius, firstContact != 0);
    switch (path.feature) {
        case PH_POLYGON_VERTEX:
            return SweepAgainstCorner(box, half, localStart, *travel, radius, travelLength, path, hit, firstContact != 0);
        case PH_POLYGON_EDGE:
            return SweepAgainstEdge(box, half, localStart, *travel, radius, travelLength, path, hit, firstContact != 0);
        case PH_POLYGON_FACE:
            return SweepAgainstFace(box, half, localStart, *travel, radius, travelLength, path, hit, firstContact != 0);
        default:
            if (firstContact) {
                return 0;
            }
            // Unlike the other cases this does not check for a null hit.
            SetInsideHit(box, half, localStart, *travel, radius, path, hit);
            return 1;
    }
}
