/**
 * sg_physical.hpp — sgPhysicalObject, a node with a physics object
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/pong_draw_bucket.hpp"
#include "sg_drawable.hpp"

/**
 * sgPhysicalObject — [vtables @ 0x8204F35C, 0x8204F408 (+0x60)], 0x80 bytes
 *
 * A physics instance gives its place. The base of the ball, the table and the
 * parts of a level.
 */
class sgPhysicalObject : public sgRMDrawable, public pongRenderable {
public:
    sgPhysicalObject() = default;                           //      @ 0x8223FA58
    /** For an object in a resource file. @ 0x823D99A0 */
    explicit sgPhysicalObject(const rage::ResourceMap& map);
    ~sgPhysicalObject() override;                           // [0]  @ 0x8223FB20 (body 0x823D90A0)

    const char* GetName() const override;                   // [19] @ 0x823D9090
    bool IsType(uint32_t typeId) const override;            // [20] @ 0x823D9048
    void RegisterFields() override;                         // [21] @ 0x823D94C0
    const char* GetTypeName() const override;               // [22] @ 0x823D9090
    void Initialize() override;                             // [23] @ 0x823D9160
    void Reset() override;                                  // [25] @ 0x823D91C8
    void Restart() override;                                // [26] @ 0x823D91E0
    void Draw() override;                                   // [29] @ 0x823D9208
    phMat44& GetMatrix() override;                          // [31] @ 0x823D9380
    void SetMatrix(const phMat44& matrix) override;         // [32] @ 0x823D93A0
    virtual void DrawShadow(bool useThirdLod, float scale); // [33] @ 0x823D9368
    virtual bool IsVisible() const { return m_isVisible; }  // [34] @ 0x8223FB18
    virtual void SetVisible(bool isVisible);                // [35] @ 0x823D94B0
    virtual void CreateInstance();                          // [36] @ 0x823D9708
    /** Creates the phInst for CreateInstance. */
    virtual void* NewInstance();                            // [37] @ 0x823D9858
    /** Whether the object is in the physics level from the start. */
    virtual uint32_t StaysInLevel() const { return 1; }     // [38] @ 0x8210CBD0, shared code
    virtual void CreateFixedObject();                       // [39] @ 0x823D98C0
    virtual void CreateObject();                            // [40] @ 0x823D9940

    // pongRenderable, the vtable at +0x60
    void Render(int bucket) override;                         // [0]  @ 0x823D9338
    void SaveDrawData() override;                                // [1]  @ 0x823D9498

    /** Puts the object into the physics level, and its archetype into the list of all of them. @ 0x823D95F8 */
    void AddToLevel();
    /** Takes both out again. @ 0x823D9510 */
    void RemoveFromLevel();

    // m_unk08 of the renderable is the level of detail of the visibility test.
    bool     m_isFixed = false;             // +0x70  "Fixed": nothing moves it
    bool     m_isVisible = true;            // +0x71
    bool     m_hasOwnArchetype = false;     // +0x72  the instance comes with its archetype
    uint32_t m_pInstance = 0;               // +0x74  phInst
    uint32_t m_pArchetype = 0;              // +0x78  phArchetype
    uint32_t m_pObject = 0;                 // +0x7C  phDemoObject
};
static_assert(sizeof(void*) != 4 || sizeof(sgPhysicalObject) == 0x80, "sgPhysicalObject");
