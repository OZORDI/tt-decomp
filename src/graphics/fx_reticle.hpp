/**
 * fx_reticle.hpp — the marks on the table that show where a player aims
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/match/pong_context.hpp"
#include "game/pong_draw_bucket.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/data/dat_base.hpp"

/** A picture that is read from the tuning file. The game never draws one. */
struct fxReticleTexture {
    char*  m_pTextureName;       // +0x00
    float  m_size;               // +0x04
    float  m_heightOffset;       // +0x08
    float* m_pColor;             // +0x0C  red, green, blue, alpha

    explicit fxReticleTexture(const rage::ResourceMap& map);  // @ 0x823851A8
    ~fxReticleTexture();
    void Load(rage::fiBaseTokenizer* tokenizer);  // @ 0x82385218
};

/** Look of a grid of nine tiles. The colours are 0xAARRGGBB. */
struct fxReticleGrid {
    float     m_width;               // +0x00  of the frame and of the space around a tile
    uint32_t* m_pFrameColor;         // +0x04
    uint32_t* m_pSelectedTileColor;  // +0x08
    uint32_t* m_pDefaultTileColor;   // +0x0C

    explicit fxReticleGrid(const rage::ResourceMap& map);  // @ 0x82385340
    ~fxReticleGrid();
    /** The names in the file start with `name`. @ 0x823853E0 */
    void Load(const char* name, rage::fiBaseTokenizer* tokenizer);
};

/** fxReticle [vtables @ 0x8206AE94, 0x8206AEAC, 0x8206AEBC]. pongPlayer +0x1840. */
class fxReticle : public rage::datBase, public msgMsgSink, public pongRenderable {
public:
    explicit fxReticle(const rage::ResourceMap& map);  // @ 0x823845D8
    ~fxReticle() override;                             // [0] @ 0x82384588, 0x823846B0; through msgMsgSink 0x823856D8

    virtual void LoadTextures();                       // [1] @ 0x82384930
    virtual void LoadTuning();                         // [2] @ 0x82384780
    /** pongPlayer::Draw calls it every frame. It does nothing. */
    virtual void Draw() {}                             // [3] an empty function

    // msgMsgSink, +0x04
    void Process(const pongMessage* message) override;  // [1] @ 0x823849B8
    // pongRenderable, +0x08
    void Render(int bucket) override;                    // [0] @ 0x82384B30

    uint8_t m_isVisible;             // +0x18
    uint8_t m_isWantedByMessages;    // +0x19  set and cleared by messages, not read; named by its use
    uint8_t m_reservedBeforeGrid[6]; // +0x1A  not used
    int32_t m_usesGridA;             // +0x20  soft shots are aimed with the grid A
    int32_t m_slot;                  // +0x24  of the player
    grcTexture* m_pIdealTexture;     // +0x28
    grcTexture* m_pActualTexture;    // +0x2C
    fxReticleTexture m_ideal;        // +0x30
    fxReticleTexture m_actual;       // +0x40
    fxReticleGrid m_target;          // +0x50  the grid where the ball will go
    fxReticleGrid m_base;            // +0x60  the grid before it is moved

private:
    void DrawGrids(int slot);                          // @ 0x82384C00
};
static_assert(sizeof(void*) != 4 || sizeof(fxReticle) == 0x70, "fxReticle size");
