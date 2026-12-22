/**
 * anim_clip_load.cpp - animation clips: files, resources and recorded frames
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_frame.hpp"

#include "rage/animation/anim_math.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/io/fiSerialize.hpp"

#include <cstring>
#include <new>

struct phMat44;
extern void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);  // @ 0x820C3BC8
extern void ph_BuildRotationMatrixY(void* matrix, float angle);             // @ 0x820C3F98

struct fiAssetManager;
extern fiAssetManager g_assetManager;  // @ 0x825D0080
extern "C" void* fiStreamBuf_OpenAll(void* assetManager, const char* name, const char* extension, int unknown,
                                     int unknown2);                    // @ 0x822E3040
extern "C" char* rage_strDuplicate(const char* text);                  // @ 0x820C29E0
extern "C" void nop_8240E6D0(const char* format, ...);                 // @ 0x8240E6D0, empty in the retail build

namespace {

constexpr float kSecondsPerFrame = 0.0333333351f;    // @ 0x82079BB8
constexpr float kFileTolerance   = 0.00249999994f;   // @ 0x8202CFFC

// The first four bytes of a file, as a little-endian number.
constexpr int32_t kMagicCmp  = 0x00706D63;  // "cmp"
constexpr int32_t kMagicAni  = 0x00696E61;  // "ani"
constexpr int32_t kMagicAni1 = 0x31494E41;  // "ANI1"  one frame after the other
constexpr int32_t kMagicAni5 = 0x35494E41;  // "ANI5"
constexpr int32_t kMagicAni8 = 0x38494E41;  // "ANI8"  tracks, as in memory

// Flags of an "ANI1" file.
constexpr uint32_t kFileLoops     = 1u << 0;
constexpr uint32_t kFileHasMover  = 1u << 7;   // six more values per frame
constexpr uint32_t kFileUnk8000   = 1u << 31;  // becomes bit 5 of AnimClip::m_flags

/** out = matrix applied to a point. */
void TransformPoint(float* out, const float* matrix, const float* point) {
    float result[4];
    for (int lane = 0; lane < 4; ++lane) {
        result[lane] = matrix[lane] * point[0] + matrix[4 + lane] * point[1] + matrix[8 + lane] * point[2] +
                       matrix[12 + lane];
    }
    std::memcpy(out, result, sizeof(result));
}

/**
 * Turns the mover from steps between two frames into places. Of the
 * directions only the turn about the y axis goes on from frame to frame.
 * Stops at a frame without a mover. Expanded inline.
 */
void AccumulateMover(const rage::atArray<AnimFrame*>& frames, int frameCount) {
    AnimDof* rotation = AnimFrame_FindDof(frames[0], kAnimDofMoverRotation, 0);
    AnimDof* translation = AnimFrame_FindDof(frames[0], kAnimDofMoverTranslation, 0);
    if (rotation == nullptr || translation == nullptr) {
        return;
    }
    alignas(16) float mover[16];
    Quat_ToMatrix(mover, rotation->GetQuaternion());
    std::memcpy(&mover[12], translation->GetVector(), 4 * sizeof(float));

    for (int i = 1; i < frameCount && rotation != nullptr && translation != nullptr; ++i) {
        rotation = AnimFrame_FindDof(frames[i], kAnimDofMoverRotation, 0);
        translation = AnimFrame_FindDof(frames[i], kAnimDofMoverTranslation, 0);
        if (rotation == nullptr || translation == nullptr) {
            continue;
        }
        TransformPoint(&mover[12], mover, translation->GetVector());

        alignas(16) float turn[16];
        alignas(16) float eulers[4];
        Quat_ToMatrix(turn, rotation->GetQuaternion());
        Matrix_GetEulersXYZ(turn, eulers);
        ph_BuildRotationMatrixY(turn, eulers[1]);
        Matrix_MultiplyColumns(reinterpret_cast<phMat44*>(mover), reinterpret_cast<const phMat44*>(turn));

        alignas(16) float quaternion[4];
        Quat_FromMatrix(quaternion, mover);
        rotation->SetQuaternion(quaternion);
        translation->SetVector(&mover[12]);
    }
}

/** The dof of a frame for the same value as another dof, or that one itself if the frame has none. */
const AnimDof* FindSameDof(const AnimFrame* frame, const AnimDof* dof) {
    const AnimDof* found = AnimFrame_FindDof(frame, dof->m_type, dof->m_id);
    return found != nullptr ? found : dof;
}

/** A track with the values of a dof in all frames; nullptr for an unknown kind. getDof(i) gives the dof in frame i. */
template <class GetDof>
AnimTrack* CreateTrack(const AnimDof* first, int keyCount, int frameCount, float tolerance, GetDof getDof) {
    AnimTrack* track;
    switch (first->GetKind()) {
    case kAnimDofVector: {
        track = new AnimTrack;
        rage::atArray<AnimChannelLanes> values;
        values.Allocate(keyCount);
        std::memcpy(values[0].m_lanes, first->GetVector(), sizeof(AnimChannelLanes));
        for (int i = 1; i < frameCount; ++i) {
            std::memcpy(values[i].m_lanes, getDof(i)->GetVector(), sizeof(AnimChannelLanes));
        }
        track->SetVectors(first->m_type, first->m_id, values, tolerance);
        return track;
    }
    case kAnimDofQuaternion: {
        track = new AnimTrack;
        rage::atArray<AnimChannelLanes> values;
        values.Allocate(keyCount);
        std::memcpy(values[0].m_lanes, first->GetQuaternion(), sizeof(AnimChannelLanes));
        for (int i = 1; i < frameCount; ++i) {
            std::memcpy(values[i].m_lanes, getDof(i)->GetQuaternion(), sizeof(AnimChannelLanes));
        }
        track->SetQuaternions(first->m_type, first->m_id, values, tolerance);
        return track;
    }
    case kAnimDofFloat: {
        track = new AnimTrack;
        rage::atArray<float> values;
        values.Allocate(keyCount);
        values[0] = first->GetFloat();
        for (int i = 1; i < frameCount; ++i) {
            values[i] = getDof(i)->GetFloat();
        }
        track->SetFloats(first->m_type, first->m_id, values, tolerance);
        return track;
    }
    default:
        return nullptr;
    }
}

}  // namespace

/**
 * AnimClip::AnimClip(map) @ 0x822484B8 | size: 0xCC
 *
 * The other members keep the values that were loaded. The original restores
 * the tracks in 0x8224A6D0 (size 0x1B0), the constructor of the pointers in
 * the list. That one takes the map from a thread-local variable, and sets
 * the pointer to 0 when no resource is being loaded.
 */
AnimClip::AnimClip(const rage::ResourceMap& map)
    : m_flags(m_flags),
      m_refCount(m_refCount),
      m_frameCount(m_frameCount),
      m_duration(m_duration),
      m_displacement(m_displacement),
      m_name(m_name),
      m_tracks(map),
      m_unk2C(m_unk2C) {
    for (int i = 0; i < m_tracks.m_count; ++i) {
        if (m_tracks[i] != nullptr) {
            rage::Relocate(m_tracks[i], map);
            new (m_tracks[i]) AnimTrack(map);
        }
    }
    rage::Relocate(m_name, map);
}

/**
 * AnimClip::CopyFrom @ 0x82248588 | size: 0x194
 *
 * For a clip that is empty. m_unk2C is not copied.
 */
void AnimClip::CopyFrom(const AnimClip* other) {
    m_refCount = 1;
    m_flags = other->m_flags;
    m_displacement = other->m_displacement;
    m_duration = other->m_duration;
    m_frameCount = other->m_frameCount;
    m_name = other->m_name != nullptr ? rage_strDuplicate(other->m_name) : nullptr;
    m_tracks.Reserve(other->m_tracks.m_count);
    for (int i = 0; i < other->m_tracks.m_count; ++i) {
        AnimTrack* track = new AnimTrack(*other->m_tracks[i]);
        m_tracks.Append(16) = track;
    }
}

/**
 * crAnimation_Construct @ 0x82248F98 | size: 0x108
 *
 * A clip from a file, or nullptr. The last argument is not used.
 */
void* crAnimation_Construct(const char* name, int openFlag, int /*unknown*/) {
    AnimClip* clip = new AnimClip;
    if (clip->Load(name, openFlag, false)) {
        return clip;
    }
    delete clip;
    nop_8240E6D0("COULDN'T LOAD '%s'", name);
    return nullptr;
}

/** AnimClip::Serialize @ 0x822490A0 | size: 0x1A4 */
void AnimClip::Serialize(AnimArchive& archive) {
    archive.Int(m_flags);
    archive.Short(m_frameCount);
    archive.Float(m_duration);
    archive.Vector(m_displacement.m_lanes);
    uint16_t count = m_tracks.m_count;
    archive.Short(count);
    if (archive.IsLoading()) {
        m_tracks.Reserve(count);
    }
    for (uint16_t i = 0; i < count; ++i) {
        AnimTrack* track;
        if (archive.IsLoading()) {
            track = new AnimTrack;
            m_tracks[m_tracks.m_count++] = track;
        } else {
            track = m_tracks[i];
        }
        track->Serialize(archive);
    }
}

/** AnimClip::ReadFrames @ 0x82249248 | size: 0x4C0 */
bool AnimClip::ReadFrames(fiStreamBuf* stream) {
    uint32_t fileFlags;
    rage::fiStreamBuf_ReadInts(stream, &fileFlags, 1);
    m_flags = 0;
    m_flags = (fileFlags & kFileUnk8000) != 0 ? kUnk0020 : 0;
    m_flags |= (fileFlags & kFileLoops) != 0 ? kLoops : 0;
    m_flags |= (fileFlags & kFileHasMover) != 0 ? kHasMover : 0;

    int32_t frameCount;
    rage::fiStreamBuf_ReadInts(stream, &frameCount, 1);
    m_frameCount = static_cast<uint16_t>(frameCount);
    m_duration = static_cast<float>(static_cast<int>(m_frameCount) - 1) * kSecondsPerFrame;
    int32_t valueCount;
    rage::fiStreamBuf_ReadInts(stream, &valueCount, 1);
    for (int lane = 0; lane < 3; ++lane) {
        rage::fiStreamBuf_ReadInts(stream, &m_displacement.m_lanes[lane], 1);
    }

    rage::atArray<AnimFrame*> frames;
    frames.m_elements = frameCount != 0 ? new AnimFrame*[static_cast<uint32_t>(frameCount)] : nullptr;
    frames.m_count = static_cast<uint16_t>(frameCount);
    frames.m_capacity = static_cast<uint16_t>(frameCount);
    valueCount += (fileFlags & kFileHasMover) != 0 ? 6 : 0;
    for (int i = 0; i < frameCount; ++i) {
        frames[i] = new AnimFrame;
        AnimFrame_Read(frames[i], stream, valueCount, fileFlags);
    }

    if ((m_flags & kHasMover) != 0) {
        AccumulateMover(frames, frameCount);
    }
    const bool isComplete = SetFrames(frames, kFileTolerance);
    for (int i = 0; i < frameCount; ++i) {
        delete frames[i];
    }
    if (m_frameCount == 1) {
        m_flags |= kLoops;
    }
    return isComplete;
}

/**
 * AnimClip::Load @ 0x82249708 | size: 0x30C
 *
 * The original makes the clip for an "ANI1" file, and everything that
 * belongs to it, in the heap for temporary objects.
 */
bool AnimClip::Load(const char* name, int openFlag, bool /*unknown*/) {
    fiStreamBuf* stream = static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, name, "anim", openFlag, 1));
    if (stream == nullptr) {
        return false;
    }

    bool isLoaded = false;
    int32_t magic = 0;
    rage::fiStreamBuf_ReadInts(stream, &magic, 1);
    switch (magic) {
    case kMagicCmp:
        nop_8240E6D0(
            "Anim '%s' is a \"cmp\" file format - this is no longer supported.  Please re-export using up-to-date "
            "version of exporter...",
            name);
        break;
    case kMagicAni:
        nop_8240E6D0(
            "Anim '%s' is a \"ani\" file format - this is no longer supported.  Please re-export using up-to-date "
            "version of exporter...",
            name);
        break;
    case kMagicAni5:
        nop_8240E6D0(
            "Anim '%s' is a \"ANI5\" file format - this is no longer supported.  Please re-export using up-to-date "
            "version of exporter...",
            name);
        break;
    case kMagicAni1: {
        nop_8240E6D0(
            "Anim '%s' is a \"ANI1\" file format - converting to new data structures.\nConversion is slow, not "
            "perfect and works only if target is a simple skeleton.\nTo avoid re-export using up-to-date version of "
            "exporter...",
            name);
        AnimClip* clip = new AnimClip;
        clip->m_name = rage_strDuplicate(name);
        isLoaded = clip->ReadFrames(stream);
        CopyFrom(clip);
        delete clip;
        break;
    }
    case kMagicAni8: {
        m_name = rage_strDuplicate(name);
        uint8_t version = 0;
        fiStreamBuf_Read(stream, &version, 1);
        AnimArchive archive = {1, version, stream};
        Serialize(archive);
        isLoaded = true;
        break;
    }
    default:
        nop_8240E6D0("Anim '%s' has unsupported format identifier (%x)!  Corrupt, or not an animation file?", name,
                     magic);
        break;
    }
    fiStreamBuf_Close(stream);
    return isLoaded;
}

/**
 * AnimClip::SetFrames @ 0x82249A18 | size: 0x4E0
 *
 * The dofs of the first frame say which tracks there are.
 */
bool AnimClip::SetFrames(const rage::atArray<AnimFrame*>& frames, float tolerance) {
    bool isComplete = true;
    const int dofCount = frames[0]->m_dofs.m_count;
    m_tracks.Reserve(m_tracks.m_count + dofCount);
    for (int i = 0; i < dofCount; ++i) {
        const AnimDof* first = frames[0]->m_dofs[i];
        AnimTrack* track = CreateTrack(first, m_frameCount, frames.m_count, tolerance,
                                       [&](int frame) { return FindSameDof(frames[frame], first); });
        if (track == nullptr) {
            isComplete = false;
        } else if (!AddTrack(track)) {
            delete track;
            isComplete = false;
        }
    }
    return isComplete;
}

/**
 * AnimClip::SetEqualFrames @ 0x82249EF8 | size: 0x498
 */
bool AnimClip::SetEqualFrames(const rage::atArray<AnimFrame*>& frames, float tolerance) {
    bool isComplete = true;
    const int dofCount = frames[0]->m_dofs.m_count;
    m_tracks.Reserve(m_tracks.m_count + dofCount);
    for (int i = 0; i < dofCount; ++i) {
        const AnimDof* first = frames[0]->m_dofs[i];
        AnimTrack* track = CreateTrack(first, m_frameCount, frames.m_count, tolerance,
                                       [&](int frame) { return frames[frame]->m_dofs[i]; });
        if (track == nullptr) {
            isComplete = false;
        } else if (!AddTrack(track)) {
            delete track;
            isComplete = false;
        }
    }
    return isComplete;
}

/** AnimClip::AddTrack @ 0x8224A438 | size: 0xD4 */
bool AnimClip::AddTrack(AnimTrack* track) {
    int32_t index;
    if (AnimClip_FindTrack(this, track->m_type, track->m_id, &index) != nullptr) {
        return false;
    }
    m_tracks.Append(1);
    for (int i = m_tracks.m_count - 1; i > index; --i) {
        m_tracks[i] = m_tracks[i - 1];
    }
    m_tracks[index] = track;
    return true;
}
