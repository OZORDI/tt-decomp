/**
 * ph_polygon_overlap.cpp — common area of two convex quads in a plane.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Walks around both outlines at once, always moving along the one that has to
 * catch up, and writes a point for each crossing and for each corner that lies
 * inside the other quad. The state is kept in globals between the helpers.
 * "Side" is the signed distance of a corner from the line through a side of
 * the other quad, times the length of that side: negative is inside.
 */
#include "ph_polygon_overlap.hpp"

enum WalkState : int {
    WALK_APART = 0,     // nothing found, or the two outlines lie outside each other
    WALK_INSIDE = 1,    // the two current sides end inside each other
    WALK_OUTSIDE = 2,   // the outline walked along is outside: the other one is the border
    WALK_TOUCHING = 3,  // the outline walked along ended on the other one
    WALK_DONE = 4,
};

const int kCornerCount = 4;  // the original is compiled for quads only
const int kMaxSteps = 16;

static int   s_state;                      // @ 0x826062B8  WalkState
static int   s_countB;                     // @ 0x826062BC  corners
static float s_walkedEndSide;              // @ 0x826062C0  end of the walked side
static int   s_stepsLeftA;                 // @ 0x826062C4
static float s_otherStartSide;             // @ 0x826062C8  start of the side of the other quad
static float s_offsetB[kCornerCount];      // @ 0x826062CC  of the line through each side
static float s_offsetA[kCornerCount];      // @ 0x826062DC
static int   s_count;                      // @ 0x826062EC
static int   s_indexA;                     // @ 0x826062F0
static int   s_indexB;                     // @ 0x826062F4
static uint32_t s_pOutlineB;               // @ 0x826062F8
static int   s_countA;                     // @ 0x826062FC
static float s_otherEndSide;               // @ 0x82606300
static uint32_t s_pOutlineA;               // @ 0x82606304
static int   s_stepsLeftB;                 // @ 0x82606308
static float s_walkedStartSide;            // @ 0x8260630C
static int   s_stepsLeft;                  // @ 0x82606310  of the walk apart or inside
static uint32_t s_pOut;                    // @ 0x82606314
static uint8_t s_walksA;                   // @ 0x826066C9  the walked outline is A
static float s_edgesA[kCornerCount][2];    // @ 0x8271A260
static float s_edgesB[kCornerCount][2];    // @ 0x8271A280

typedef const float (*Outline)[2];

static Outline OutlineA() {
    return phGuestPtr<const float[2]>(s_pOutlineA);
}
static Outline OutlineB() {
    return phGuestPtr<const float[2]>(s_pOutlineB);
}
static phPolygonOverlapPoint* Points() {
    return phGuestPtr<phPolygonOverlapPoint>(s_pOut);
}

/** Cross product of a side and a corner. The original rounds only the second product. */
static float Cross(const float* edge, const float* corner) {
    return __builtin_fmaf(edge[0], corner[1], -(edge[1] * corner[0]));
}

static float Side(const float* corner, const float* edge, float offset) {
    return Cross(edge, corner) - offset;
}

/** @ 0x824124F0 | size: 0x140 */
static void PrepareOutline(int count, const float (*outline)[2], float (*edges)[2], float* offsets) {
    (void)count;
    for (int i = 0; i < kCornerCount; i++) {
        const float* corner = outline[i];
        const float* next = outline[(i + 1) % kCornerCount];
        edges[i][0] = next[0] - corner[0];
        edges[i][1] = next[1] - corner[1];
        offsets[i] = Cross(edges[i], corner);
    }
}

/** @ 0x82412630 | size: 0x98. Goes on to the next side of the walked outline. */
static void Advance() {
    if (s_walksA) {
        s_indexA = s_indexA + 1 >= kCornerCount ? 0 : s_indexA + 1;
        s_stepsLeftA--;
    } else {
        s_indexB = s_indexB + 1 >= kCornerCount ? 0 : s_indexB + 1;
        s_stepsLeftB--;
    }
    if (s_count > 0 && (s_stepsLeftA < 0 || s_stepsLeftB < 0)) {
        s_state = WALK_DONE;
    }
}

/** @ 0x824126C8 | size: 0xD0. End of the current side of A or B against the current side of the other. */
static float EndSide(uint8_t ofA) {
    if (!ofA) {
        const int next = s_indexB + 1 >= kCornerCount ? 0 : s_indexB + 1;
        return Side(OutlineB()[next], s_edgesA[s_indexA], s_offsetA[s_indexA]);
    }
    const int next = s_indexA + 1 >= kCornerCount ? 0 : s_indexA + 1;
    return Side(OutlineA()[next], s_edgesB[s_indexB], s_offsetB[s_indexB]);
}

/** @ 0x82412798 | size: 0xB8. Updates s_otherStartSide. */
static void MeasureOtherStart() {
    if (!s_walksA) {
        s_otherStartSide = Side(OutlineA()[s_indexA], s_edgesB[s_indexB], s_offsetB[s_indexB]);
    } else {
        s_otherStartSide = Side(OutlineB()[s_indexB], s_edgesA[s_indexA], s_offsetA[s_indexA]);
    }
}

/** From the first point on, one more round is enough. */
static void RestartStepsAtFirstPoint() {
    if (s_count == 0) {
        s_stepsLeftA = kCornerCount;
        s_stepsLeftB = kCornerCount;
    }
}

/** @ 0x82412850 | size: 0xF0. Ends the walk if this is the first point again. */
static void AddCrossing() {
    phPolygonOverlapPoint* points = Points();
    if (s_count > 0 && points[0].m_type == PH_OVERLAP_CROSSING && points[0].m_indexA == s_indexA &&
        points[0].m_indexB == s_indexB) {
        s_state = WALK_DONE;
        return;
    }
    RestartStepsAtFirstPoint();
    const float onOther = s_otherStartSide / (s_otherStartSide - s_otherEndSide);
    const float onWalked = s_walkedStartSide / (s_walkedStartSide - s_walkedEndSide);
    phPolygonOverlapPoint* point = &points[s_count];
    point->m_t[0] = s_walksA ? onWalked : onOther;
    point->m_t[1] = s_walksA ? onOther : onWalked;
    point->m_indexA = s_indexA;
    point->m_indexB = s_indexB;
    point->m_type = PH_OVERLAP_CROSSING;
    s_count++;
}

/** @ 0x82412940 | size: 0xC8. Adds the current corner of A or B. */
static void AddCorner(uint8_t ofB) {
    RestartStepsAtFirstPoint();
    phPolygonOverlapPoint* points = Points();
    if (!ofB) {
        if (s_count > 0 && points[0].m_type == PH_OVERLAP_CORNER_A && points[0].m_indexA == s_indexA) {
            s_state = WALK_DONE;
            return;
        }
        points[s_count].m_indexA = s_indexA;
        points[s_count].m_type = PH_OVERLAP_CORNER_A;
    } else {
        if (s_count > 0 && points[0].m_type == PH_OVERLAP_CORNER_B && points[0].m_indexB == s_indexB) {
            s_state = WALK_DONE;
            return;
        }
        points[s_count].m_indexB = s_indexB;
        points[s_count].m_type = PH_OVERLAP_CORNER_B;
    }
    s_count++;
}

/** @ 0x82412A08 | size: 0x88. One quad lies inside the other. */
static void AddAllCorners(uint8_t ofB) {
    if (!ofB) {
        s_indexA = 0;
        for (int i = 0; i < kCornerCount;) {
            AddCorner(0);
            s_indexA = ++i;
        }
    } else {
        s_indexB = 0;
        for (int i = 0; i < kCornerCount;) {
            AddCorner(1);
            s_indexB = ++i;
        }
    }
}

/** The other outline becomes the walked one. */
static void SwitchOutline() {
    s_walkedEndSide = s_otherEndSide;
    s_walkedStartSide = s_otherStartSide;
    s_walksA = !s_walksA;
}

/** First state, from the first side of each outline. B is walked unless A has to catch up. */
static void StartWalk() {
    const float endA = s_otherEndSide;
    const float endB = s_walkedEndSide;
    const float startA = s_otherStartSide;
    const float startB = s_walkedStartSide;
    if (endB >= 0.0f) {
        if (endA < 0.0f) {
            if (startA > 0.0f && startB < 0.0f) {
                if (endB == 0.0f) {
                    s_state = WALK_TOUCHING;
                } else {
                    s_state = WALK_OUTSIDE;
                    AddCrossing();
                }
            } else {
                s_state = WALK_APART;
            }
        } else {
            s_state = WALK_APART;
            if (!(endB < startB) && endA < startA) {
                SwitchOutline();
            }
        }
    } else if (endA >= 0.0f) {
        s_state = WALK_APART;
        if (startA < 0.0f && startB > 0.0f) {
            if (endA == 0.0f) {
                s_state = WALK_TOUCHING;
            } else {
                s_state = WALK_OUTSIDE;
                AddCrossing();
            }
        }
        SwitchOutline();
    } else {
        s_state = WALK_INSIDE;
        if (startA < endA) {
            SwitchOutline();
        }
    }
}

/** Reports in the first point why there is no common area. The count stays 0. */
static void SetApart(int reason) {
    phPolygonOverlapPoint* point = Points();
    point->m_type = reason;
    point->m_indexA = s_indexA;
    point->m_indexB = s_indexB;
    s_state = WALK_DONE;
}

static void WalkApart() {
    bool approaches = s_walkedEndSide < s_walkedStartSide;
    for (--s_stepsLeft; s_stepsLeft > 0; --s_stepsLeft) {
        Advance();
        s_walkedStartSide = s_walkedEndSide;
        s_walkedEndSide = EndSide(s_walksA);
        if (s_walkedEndSide < 0.0f) {
            MeasureOtherStart();
            s_otherEndSide = EndSide(!s_walksA);
            if (!(s_otherStartSide >= 0.0f)) {
                if (s_otherEndSide == 0.0f) {
                    s_state = WALK_TOUCHING;
                } else if (s_otherEndSide < 0.0f) {
                    s_state = WALK_INSIDE;
                } else {
                    s_state = WALK_OUTSIDE;
                    if (s_walkedStartSide > 0.0f) {
                        AddCrossing();
                    } else {
                        AddCorner(!s_walksA);
                    }
                }
                SwitchOutline();
                return;
            }
            SwitchOutline();
            approaches = false;
        } else if (approaches) {
            if (s_walkedEndSide >= s_walkedStartSide) {
                // It came closer and moves away again without getting in.
                SetApart(s_walkedEndSide == s_walkedStartSide ? -1 : s_walksA ? -2 : -3);
                return;
            }
        } else {
            approaches = s_walkedEndSide < s_walkedStartSide;
        }
    }
    AddAllCorners(s_walksA);
    s_state = WALK_DONE;
}

static void WalkInside() {
    for (--s_stepsLeft; s_stepsLeft > 0; --s_stepsLeft) {
        Advance();
        s_walkedStartSide = s_walkedEndSide;
        s_otherEndSide = EndSide(!s_walksA);
        if (s_otherEndSide >= 0.0f) {
            MeasureOtherStart();
            s_state = WALK_APART;
            SwitchOutline();
            return;
        }
        s_walkedEndSide = EndSide(s_walksA);
        if (s_walkedEndSide < 0.0f) {
            continue;
        }
        MeasureOtherStart();
        if (s_otherStartSide > 0.0f) {
            if (s_walkedEndSide == 0.0f) {
                s_state = WALK_TOUCHING;
            } else {
                s_state = WALK_OUTSIDE;
                AddCrossing();
            }
            return;
        }
        if (s_otherStartSide != 0.0f) {
            s_state = WALK_APART;
            return;
        }
        if (s_walkedEndSide > 0.0f) {
            s_state = WALK_OUTSIDE;
            AddCorner(s_walksA);
            return;
        }
    }
    AddAllCorners(!s_walksA);
    s_state = WALK_DONE;
}

static void WalkOutside() {
    for (;;) {
        Advance();
        if (s_state == WALK_DONE) {
            return;
        }
        s_walkedStartSide = s_walkedEndSide;
        s_walkedEndSide = EndSide(s_walksA);
        if (s_walkedEndSide < 0.0f) {
            break;
        }
    }
    s_otherEndSide = EndSide(!s_walksA);
    if (!(s_otherEndSide > 0.0f)) {
        s_state = WALK_TOUCHING;
    } else if (s_walkedStartSide > 0.0f) {
        MeasureOtherStart();
        AddCrossing();
    } else {
        AddCorner(!s_walksA);
    }
    SwitchOutline();
}

static void WalkTouching() {
    for (;;) {
        Advance();
        if (s_state == WALK_DONE) {
            return;
        }
        s_walkedStartSide = s_walkedEndSide;
        s_otherEndSide = EndSide(!s_walksA);
        AddCorner(!s_walksA);
        if (s_state == WALK_DONE) {
            return;
        }
        if (s_otherEndSide >= 0.0f) {
            s_state = WALK_OUTSIDE;
            SwitchOutline();
            return;
        }
        s_walkedEndSide = EndSide(s_walksA);
        if (s_walkedEndSide > 0.0f) {
            s_state = WALK_OUTSIDE;
            if (s_walkedStartSide < 0.0f) {
                MeasureOtherStart();
                AddCrossing();
            }
            return;
        }
    }
}

/**
 * @ 0x82411E38 | size: 0x6B8
 *
 * Writes up to 8 points and returns how many. With no common area the result
 * is 0 and the type of the first point is -1, -2 or -3. Both counts are 4.
 */
int phPolygons_Overlap(int countA, const float (*outlineA)[2], int countB, const float (*outlineB)[2],
                       phPolygonOverlapPoint* out) {
    (void)countA;
    (void)countB;
    s_pOutlineA = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outlineA));
    s_pOutlineB = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outlineB));
    s_pOut = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(out));
    s_countA = kCornerCount;
    s_countB = kCornerCount;
    s_stepsLeftA = kCornerCount;
    s_stepsLeftB = kCornerCount;
    PrepareOutline(kCornerCount, outlineA, s_edgesA, s_offsetA);
    PrepareOutline(kCornerCount, outlineB, s_edgesB, s_offsetB);
    s_count = 0;
    s_indexA = 0;
    s_indexB = 0;
    s_walksA = 0;
    s_stepsLeft = kMaxSteps;

    s_otherStartSide = Side(outlineA[0], s_edgesB[0], s_offsetB[0]);
    s_otherEndSide = Side(outlineA[1], s_edgesB[0], s_offsetB[0]);
    s_walkedStartSide = Side(outlineB[0], s_edgesA[0], s_offsetA[0]);
    s_walkedEndSide = Side(outlineB[1], s_edgesA[0], s_offsetA[0]);
    StartWalk();
    while (s_state != WALK_DONE) {
        switch (s_state) {
            case WALK_APART:
                WalkApart();
                break;
            case WALK_INSIDE:
                WalkInside();
                break;
            case WALK_OUTSIDE:
                WalkOutside();
                break;
            default:
                WalkTouching();
                break;
        }
    }
    return s_count;
}

/** @ 0x8223AA50 | size: 0xB0. Drops the axis across a box face; the rest keeps its sense seen from outside. */
void phBox_ProjectOnFace(const float* point, uint32_t face, float* out) {
    static const uint8_t kAxes[6][2] = {{1, 2}, {2, 1}, {2, 0}, {0, 2}, {0, 1}, {1, 0}};
    if (face < 6) {
        out[0] = point[kAxes[face][0]];
        out[1] = point[kAxes[face][1]];
    }
}
