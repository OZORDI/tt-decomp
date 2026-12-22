/**
 * aud_control.hpp — controls, through which the game plays and changes sounds
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "aud_voice.hpp"
#include "rage/data/par_file_io.hpp"

namespace rage {

struct audHeap;

/**
 * audControlGroup  [vtable @ 0x8203572C]
 *
 * Controls that share a volume and are paused together. The groups form a list. Every group reads and writes the
 * parameters of all groups, in tune/audio/ControlGroup.mix.
 */
class audControlGroup : public parFileIO {
public:
    audControlGroup(bool muteOnPause, const char* pName);                       // @ 0x82162558
    ~audControlGroup() override;                                                // [0] @ 0x82162638
    audControlGroup(const audControlGroup&) = delete;
    audControlGroup& operator=(const audControlGroup&) = delete;

    void RegisterFields(void* pParser) override;                                // [3] @ 0x82162AD0
    void PostLoad() override;                                                   // [4] @ 0x821628C8
    const char* GetDirectory() const override { return "tune\\audio"; }         // [6] @ 0x82162548
    const char* GetFileType() const override { return "mix"; }                  // [7] @ 0x82162538
    virtual float GetMasterVolume() const;                                      // [8] @ 0x82162888
    virtual float GetDirectVolume() const { return m_directVolume; }            // [9] @ 0x82162528
    virtual float GetReverbVolume() const { return m_reverbVolume; }            // [10] @ 0x82160768
    virtual float GetEffectVolume() const { return m_effectVolume; }            // [11] @ 0x82162530
    virtual void RegisterParameters(void* pParserRecord);                       // [12] @ 0x821629B8

    /** What has changed; the controls translate this to audControlChange flags. */
    enum Change : uint32_t {
        kMasterVolume = 0x01,
        kPitch        = 0x02,
        kDirectVolume = 0x04,
        kReverbVolume = 0x08,
        kEffectVolume = 0x10,
        kPause        = 0x20,
    };

    void MarkChanged(uint32_t changes);                                         // @ 0x82162758
    void SetPaused(bool isPaused);                                              // @ 0x82162B48
    void Release();                                                             // inlined in the original

    uint32_t         m_unk08 = 0;              // +0x08
    float            m_currentVolume = 1.0f;   // +0x0C  GetMasterVolume at the last change
    float            m_sentVolume = -1.0f;     // +0x10  last volume that was sent to the driver
    float            m_masterVolume = 1.0f;    // +0x14
    float            m_pitch = 1.0f;           // +0x18  factor for the pitch of every control
    float            m_directVolume = 1.0f;    // +0x1C
    float            m_reverbVolume = 0.0f;    // +0x20
    float            m_effectVolume = 0.0f;    // +0x24
    uint32_t         m_changes = 0;            // +0x28  Change flags, cleared every update
    bool             m_muteOnPause;            // +0x2C
    bool             m_pauseOnSilence = false;    // +0x2D
    bool             m_useGlobalEffects = true;   // +0x2E
    bool             m_pauseVoices = false;    // +0x2F
    bool             m_isPaused = false;       // +0x30
    int32_t          m_numUsers = 1;           // +0x34
    char*            m_pName;                  // +0x38
    audControlGroup* m_pNext;                  // +0x3C
};

/** What has to be sent to the voice of a control. */
enum audControlChange : uint32_t {
    kAudChangeVolume       = 0x001,
    kAudChangePan          = 0x002,
    kAudChangePitch        = 0x004,
    kAudChangeReverbVolume = 0x008,
    kAudChangeEffectVolume = 0x010,
    kAudChangePause        = 0x020,
    kAudChangeEffect       = 0x040,
    kAudChangePosition     = 0x080,
    kAudChangeDistances    = 0x100,
    kAudChangeRolloff      = 0x200,
};

enum audControlState : int32_t {
    kAudControlStopped  = 0,
    kAudControlStarting = 1,
    kAudControlPlaying  = 2,
    kAudControlPaused   = 3,
};

/** audControl  [vtable @ 0x8203565C] — a sound without a position. */
class audControl {
public:
    audControl();                                                        // @ 0x82161488
    virtual ~audControl();                                               // [0] @ 0x82161518
    audControl(const audControl&) = delete;
    audControl& operator=(const audControl&) = delete;

    virtual void Update();                                               // [1] @ 0x82161700
    virtual void Prime();                                                // [2] @ 0x821618B8
    virtual void Play();                                                 // [3] @ 0x82161960
    virtual void Stop();                                                 // [4] @ 0x82161CA8
    virtual void Pause();                                                // [5] @ 0x82161D40
    virtual void Resume();                                               // [6] @ 0x82161DB8
    virtual void ApplyChanges(uint32_t changes);                         // [7] @ 0x82161E28
    virtual bool SetEntry(audBankEntry* pEntry);                         // [8] @ 0x82162178
    virtual bool SetSound(const char* pName);                            // [9] @ 0x821620D0
    virtual audBankEntry* GetEntry() const { return m_pEntry; }          // [10] @ 0x82160760
    virtual float GetVolume() const { return m_volume; }                 // [11] @ 0x82160768
    virtual float GetPitch() const { return m_pitch; }                   // [12] @ 0x82160770
    virtual float GetPan() const { return m_pan; }                       // [13] @ 0x82160778
    virtual float GetReverbVolume() const;                               // [14] @ 0x821622B8
    virtual float GetEffectVolume() const;                               // [15] @ 0x82162318
    virtual float GetDirectVolume() const;                               // [16] @ 0x82162420
    virtual float GetTotalVolume() const;                                // [17] @ 0x82162378
    virtual bool Is3d() const { return false; }                          // [18]
    virtual bool IsActive() const { return m_state != kAudControlStopped; }  // [19] @ 0x82160780

    void Link();
    void Unlink();  // @ 0x821624C8

    // Inlined in the original.
    void SetReverbVolume(float volume) {
        m_reverbVolume = volume;
        m_changes |= kAudChangeReverbVolume;
    }
    void SetEffect(int32_t effect) {
        m_effect = effect;
        m_isEffectEnabled = true;
        m_changes |= kAudChangeEffect;
    }

    audVoice*        m_pVoice = nullptr;                // +0x04
    audBankEntry*    m_pEntry = nullptr;                // +0x08
    audControlGroup* m_pGroup;                          // +0x0C
    audControlState  m_state = kAudControlStopped;      // +0x10
    uint32_t         m_changes = 0;                     // +0x14  audControlChange flags
    bool             m_isLinked : 1;                    // +0x18
    bool             m_isEffectEnabled : 1;             // +0x18
    char*            m_pFileName = nullptr;             // +0x1C  "Direct:..." for a stream that is not in a bank
    float            m_volume = 1.0f;                   // +0x20
    float            m_sentVolume = 1.0f;               // +0x24
    float            m_pan = 0.0f;                      // +0x28
    float            m_pitch = 1.0f;                    // +0x2C  frequency ratio
    float            m_reverbVolume = 0.0f;             // +0x30  added to the volume of the group
    float            m_effectVolume = 0.0f;             // +0x34  added to the volume of the group
    uint32_t         m_unk38 = 0;                       // +0x38  passed to the driver when the sound starts
    int32_t          m_effect = -1;                     // +0x3C
    audControl*      m_pPrevious = nullptr;             // +0x40
    audControl*      m_pNext = nullptr;                 // +0x44

private:
    void PlayFile(float volume, float pan, float pitch);
    void PlayEntry(float volume, float reverbVolume, float effectVolume, float pitch);
};

struct alignas(16) audVector {
    float x, y, z;
    float w;  // not used
};

/** Axes and position, one per row. */
struct audMatrix {
    audVector m_aAxes[3];
    audVector m_position;
};

/** Listener for sounds with a position. There are four at 0x82618290, 0xB0 bytes each. */
struct audListener {
    static constexpr int32_t kMaxListeners = 4;

    bool      m_unk00;                    // +0x00  disables the Doppler effect
    audVector m_position;                 // +0x10
    audVector m_previousPosition;         // +0x20
    audMatrix m_matrix;                   // +0x30
    audMatrix m_unk70;                    // +0x70  only written by Reset

    void Reset();                                                          // @ 0x821613C8
    static void Add(const audMatrix& matrix, const audVector* pPosition);  // @ 0x82160EE8
};

/** audControl3d  [vtable @ 0x82035594] — a sound with a position. */
class audControl3d : public audControl {
public:
    audControl3d();                                                      // @ 0x821607A0
    // The destructor is at 0x82160848.

    void Update() override;                                              // @ 0x821608A8
    void Play() override;                                                // @ 0x821609E0
    void Stop() override;                                                // @ 0x82160AD8
    void ApplyChanges(uint32_t changes) override;                        // @ 0x82160B28
    float GetVolume() const override { return m_attenuation * m_volume; }  // @ 0x82160EB0
    float GetPitch() const override;                                     // @ 0x82160EC0
    bool Is3d() const override { return true; }
    bool IsActive() const override;                                      // @ 0x821609A8

    void SetPosition(const audVector& position);                         // @ 0x82160C98
    void SetDistances(float minimum, float maximum);                     // inlined in the original
    void SetRolloff(float rolloff) {                                     // inlined in the original
        m_rolloff = rolloff;
        m_changes |= kAudChangeRolloff;
    }
    void UpdateSpatial();                                                // @ 0x82160D08
    void ComputeSpatial(const audListener& listener, const audVector& position, float& attenuation, float& pan);
                                                                         // @ 0x821610B8

    audVector m_position = {};              // +0x50
    audVector m_previousPosition = {};      // +0x60
    float     m_minimumDistance = 10.0f;    // +0x70  full volume up to here
    float     m_maximumDistance = 100.0f;   // +0x74  silent from here
    float     m_cullDistanceSquared = 10000.0f;  // +0x78
    float     m_attenuation = 0.0f;         // +0x7C
    float     m_rolloff = 2.0f;             // +0x80  exponent of the attenuation
    float     m_dopplerScale = 1.0f;        // +0x84
    float     m_dopplerPitch = 1.0f;        // +0x88
    int32_t   m_listener = 0;               // +0x8C  nearest listener
    bool      m_isDone = true;              // +0x90  stopped, or could not be heard when it was started
};

/** audControlMgr  [vtable @ 0x82035570] */
class audControlMgr {
public:
    explicit audControlMgr(bool isEnabled);                              // @ 0x82160048
    virtual ~audControlMgr();                                            // [0] @ 0x821600A8

    virtual void Init(int32_t packetSize, const char* pSettingsName, audHeap* pSampleHeap,
                      audHeap* pDriverHeap);                      // [1] @ 0x82160280
    virtual void Update();                                               // [2] @ 0x82160518
    virtual void PauseAll();                                             // [3] @ 0x82160578  pauses every group (was EnableAll)
    virtual void ResumeAll();                                            // [4] @ 0x821605C8  resumes every group (was DisableAll)
    virtual void StopExcept(const audControlGroup* pGroup);              // [5] @ 0x82160618

    static void UpdateControls();                                        // @ 0x82161610

    bool m_isEnabled;  // +0x04
};

// Copies of the flags of g_audDriverSettings, which audControlMgr::Init takes.
extern bool g_audHandles3d;           // @ 0x825EB9EF
extern bool g_audHandlesAttenuation;  // @ 0x825EB9EE
extern bool g_audHandlesDoppler;      // @ 0x825EBCA0
extern bool g_audHandlesGroups;       // @ 0x82606418

extern float            g_audUnk825EBCA4;          // @ 0x825EBCA4  see pongAudioManager::Init
extern audControl*      g_audControls;             // @ 0x825EBCA8  linked controls
extern audControlGroup* g_audDefaultGroup;         // @ 0x825EBCAC
extern audControlGroup* g_audControlGroups;        // @ 0x82606414
extern audListener      g_audListeners[audListener::kMaxListeners];  // @ 0x82618290
extern int32_t          g_audNumListeners;         // @ 0x825EBC5C
extern bool             g_audHasListenerMoved;     // @ 0x8260640E
extern bool             g_audForceSpatialUpdate;   // @ 0x8260640F

/** Levels below this count as silence. */
static constexpr float kAudSilence = 0.005f;  // @ 0x8202D17C

inline void audControl3d::SetDistances(float minimum, float maximum) {
    const float limited = maximum >= minimum ? maximum : minimum;
    m_minimumDistance = minimum;
    m_maximumDistance = limited;
    m_cullDistanceSquared = limited * limited;
    m_changes |= kAudChangeDistances;
}

/** Adds the control to the front of the list. Inlined in the original. */
inline void audControl::Link() {
    if (m_isLinked) {
        return;
    }
    if (g_audControls) {
        g_audControls->m_pPrevious = this;
    }
    m_pNext = g_audControls;
    m_pPrevious = nullptr;
    g_audControls = this;
    m_isLinked = true;
}

}  // namespace rage
