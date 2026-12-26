# Linking the program

`ninja` compiles and links the program on macOS (arm64); no name is undefined. The names in the first section belong to
Microsoft and RAD libraries that were linked into the image (address ranges: [LIBRARY_CODE.md](LIBRARY_CODE.md)). They are not
decompiled. The host versions are in src/platform and nowhere else. Many of them **do nothing**: the second section lists them.

The declarations with the exact arguments are in the files named in the tables.

## Results that can differ in the last bit

The build joins a * b + c into one operation that rounds once (`-ffp-contract=fast`), as the original's compiler did. It does
not always choose the same places: where the original rounds a product first, ours can join it after inlining. A float can
therefore differ from the console in its last bit. Places where that is known and matters use `rage::RoundedProduct`
(src/rage/math/rounded_product.hpp). The tester of the decompilation compiles without inlining and does not show it.

The proofs of the tester hold for the PowerPC build of our source. The Mac program can differ from it in the last bits of a
float, because its compiler joins products and sums in other places.

## Names that the host must supply

### Direct3D (D3D9LTCG) and shader effects, declared in src/graphics/d3d_device.hpp

|Function|Address|What the game needs from it|
|-|-|-|
|D3DDevice_Construct, D3DDevice_Shutdown, D3DDevice_Release|82366A30, 82366CA0, 8235EAD8|the device; Release returns the users that are left|
|D3DDevice_ApplyPresentParameters, D3DDevice_ReleaseBuffers|82366530, 823666F0|size and format of the picture|
|D3D_Allocate, D3D_AllocCommandMemory, D3D_MakeRingSpace|82359A98, 8235A088, 8235A980|memory; the last two are for commands and used only by the movie player|
|D3DDevice_CreateTexture, _CreateSurface, _CreateVertexBuffer, _CreateIndexBuffer, _CreateVertexDeclaration|823593C0, 823594E0, 82353010, 82353140, 82357480|objects; the game reads and writes their headers itself|
|D3DResource_AddRef, _Release, _Destroy|82352E78, 82352EE0, 82352708|number of users|
|D3DVertexShader_Release, D3DPixelShader_Release|82356DA8, 82356CF0|the same for shaders|
|D3DTexture_LockLevel, D3DTexture_GetLevelDesc, D3DBuffer_Lock, D3D_UnlockResource|82358E20, 82358928, 823529E0, 82352CC8|address, row length and description of a level: must be right|
|D3DDevice_BlockOnFence, _BlockUntilIdle, _SynchronizeToPresentationInterval|8235AA78, 8235AD98, 8235B5E0|waiting|
|D3DDevice_SetTexture, _SetIndices, _SetStreamSource, _SetVertexDeclaration, _SetVertexShader, _SetPixelShader|82359940, 82356210, 82356118, 82357400, 82357240, 82356F50|state for drawing|
|D3DDevice_SetVertexShaderConstantF, _SetPixelShaderConstantF|82356928, 82356A70|state for drawing|
|D3DDevice_SetRenderTarget, _SetDepthStencilSurface, _SetViewport, _SetScissorRect, _SetClipPlane, _SetGammaRamp, _SetShaderGPRAllocation|82356290, 823565F8, 82355ED0, 82355E08, 82356858, 823567C8, 82357580|state for drawing|
|D3D_SetSurfaceClip|823537B0|movie player only|
|D3DDevice_DrawIndexedVertices, _BeginVertices|82357B30, 82357630|drawing; BeginVertices returns memory that the game fills|
|D3DDevice_Clear, called D3D_ClearF by the movie player|8235CFD8|clearing the picture or a part of it|
|D3DDevice_BeginTiling, _EndTiling, _SetPredication (declared in grc_tiling.cpp), _Resolve|8235C038, 8235C460, 8235BF00, 8235DD08|drawing in tiles, and copying the result into a texture|
|D3DDevice_BeginExport, _EndExport|82353268, 823533C8|skinning: a vertex shader writes into a buffer that is drawn afterwards|
|D3DDevice_Present, _Swap|8235BDC0, 8235B750|end of the frame|
|FXLCreateEffect, FXLCreateEffectPool, FXLEffect_Clone, _Release, _FlushConstants, _GetScalar, FXLEffectPool_Release|82445778, 824455D0, 82445D00, 82445BF8, 82446370, 82446330, 824456A8|the effect files hold compiled Xenos shaders|
|XGGetTextureDesc, XGOffsetResourceAddress, XGSetVertexBufferHeader|8243FD80, 8243F700, 8243F2D0|plain calculations on headers: could be written from the machine code|
|XGTileTextureLevel, XGTileVolumeTextureLevel|8243F118, 82447868|the same: tiled order of texels|
|g_ppVdGlobalDevice, g_ppVdGlobalXamDevice, KeGetCurrentProcessType|82000730, 82000734, 82585E9C|imported from the kernel by the texture code|

src/physics/ph_articulated_collider_state.cpp holds 177 of the Set and Get functions for render and sampler states, taken over
from the image under a wrong file name. Nothing in the program calls most of them.

### Sound

|Function|Address|Declared in|
|-|-|-|
|xaudCreateEngine|82460800|src/rage/audio/xaudio_api.cpp|
|xaudCreateSourceVoiceObject, xaudCreateSubmixVoiceObject, xaudSourceVoice_Start|8246D138, 8246D720, 8246D238|src/rage/audio/xaudio_api.cpp|
|xaudEffect0_Create, xaudReverb_Create|8245FED0, 82464BF0|src/rage/audio/xaudio_api.cpp, xact2_system.cpp|
|x3dInitialize, x3dCalculate|824807A8, 82481920|src/rage/audio/xact2_sound.hpp|
|msgMsgSink_9110_w: makes the events of a wave|82459110|src/game/network/msg_xact.hpp|

XACT itself (src/game/network/msg_xact*.cpp) is decompiled and tested except for the last function in the table; the event
classes that it creates (8245A698 to 8245FCD8) are missing. It would be used with any implementation of XAudio below it.

### Movies

|Function|Address|Declared in|
|-|-|-|
|BinkOpen, BinkClose, BinkDoFrame, BinkNextFrame|8259CCE8, 8259E930, 8259E1D0, 8259E770|src/ui/bink_player.cpp|
|BinkGetFrameBuffersInfo, BinkRegisterFrameBuffers|8259CBF0, 8259CCD8|src/ui/bink_player.cpp|
|BinkOpenXAudio, BinkSetSoundSystem, BinkSetSoundTrack, BinkSetMixBins, BinkSetVolume|8259F7A0, 8259C458, 8259C998, 8259DF80, 8259DEF0|src/ui/bink_player.cpp|
|XMVPlayer_CreateFromFile (_pongXMVMovie_28B8_h), XMVPlayer_GetVideoDescriptor (_ph_1E38)|824828B8, 82481E38|src/ui/movie_players.cpp|
|XMVPlayer_Delete (_pongXMVMovie_1D50_h), XMVPlayer_SetRectangle (_rage_1D60)|82481D50, 824A1D60|src/ui/movie_players.cpp|
|XamOverrideUserMusic (_xam_6710_g), XamRestoreUserMusic (_xam_67E8_g)|82566710, 825667E8|src/ui/movie_players.cpp|
|CalObject8A48_ResetBase, CCalObject8A48::Shutdown, CalState_Free, CalState_Shutdown|8248BA30 and the ones in the file|src/game/misc/cal_library_misc.cpp|

The cal_*.cpp files are a part of XMEDIA that was decompiled before it was known to be library code. A host that supplies the
XMVPlayer functions does not need them. Other files use only two functions of cal_movie_device.cpp, for the owner of the
Direct3D device (8235EB30, 8235EB70; render_thread.cpp).

### System

|Function|Address|Declared in|
|-|-|-|
|Refresh_7100_w: locks a texture and gives its memory to XAM (import 0x1D7)|82567100|src/ui/console_banner.cpp|
|xam_ADB0_g: sends voice packets to an XAudio voice|8256ADB0|src/xam/voice_chat.c, itself library code; of it only xam_D760_sp is used (xaudio_api.cpp)|

The kernel, XAM and socket imports have bodies in src/xam and link. How much each of them does is written there.

## Host versions that do nothing or return a fixed value

That a function links and returns does not mean that the feature works. With "log" the function writes one line
"[host] not implemented" when it is first called; the others are silent because nothing is lost at that point.

|Functions in src/platform|What they do|Log|
|-|-|-|
|D3DDevice_Clear, _Resolve, _DrawIndexedVertices, _BeginTiling, _BeginExport|nothing: **nothing is ever drawn**|yes|
|D3DDevice_BeginVertices|returns memory that the game fills; it is not drawn|yes|
|D3DDevice_Swap|counts the frame, shows no picture|yes|
|D3DDevice_ApplyPresentParameters|keeps the parameters, opens no window|for buffers made by the library|
|D3DDevice_SetGammaRamp|nothing|yes|
|D3DDevice_EndTiling, _EndExport, _ReleaseBuffers, _SetShaderGPRAllocation, _BlockUntilIdle, _BlockOnFence, D3D_UnlockResource|nothing; there is no graphics chip to wait for|no|
|FXLCreateEffect|refuses compiled effects of the console (E_NOTIMPL). Accepts text placeholders with names of parameters and techniques, without shaders|yes|
|FXLEffect_GetScalar|gives 0|yes|
|XGTileTextureLevel|does whole levels; with a rectangle or a point nothing|for a part|
|xaudInitialize, xaudCreateSourceVoice, xaudCreateSubmixVoice, xaudSubmitPacket|voices with a state, but **nothing can be heard**|yes|
|xaudEnableEffect, xaudSetEffectParam, xaudSetOutputVolumes|return success, no effect|no|
|xaudEffect0_*, xaudEffect2_*, xaudReverb_*, xaudRegisterEffects|refuse (E_NOTIMPL)|yes|
|xactInitialize|refuses, so the game switches its sound off|yes|
|xactCreateSoundBank, xactCreateInMemoryWaveBank, xactCreateStreamingWaveBank|refuse|yes|
|xactShutDown, xactDoWork, xactPauseCategory, xactSetCategoryVolume, xactGetCategory|return success; the last one "no such category"|no|
|x3dInitialize, x3dCalculate|only the distance is right, all volumes are 0|yes|
|BinkOpen, XMVPlayer_CreateFromFile|refuse; the other functions of both do nothing|yes|
|XamOverrideUserMusic, XamRestoreUserMusic|return 0|no|
|Refresh_7100_w|refuses with error 0x32|yes|
|KeGetCurrentProcessType|always 1, a title|no|

The functions of src/xam (kernel, XAM, sockets) are not in this list; what they do is written there.
Two of them are easily taken for more than they are: XHVCreateEngine (xhv.cpp) gives an engine that finds no headset and plays
no voice (log: yes), and NetDll_bind (network.c) takes a free port, with a message, if another program holds the port of the
game (UDP 1000). The game does not test whether its start of the network failed, and crashes later if it did.

The host heap (host_heap.c, host_new.cpp, host_thread.c) replaces the heaps of the original. Objects, textures and buffers of
Direct3D (d3d_resource.cpp, xgraphics.cpp) have real memory, headers and user counts. State for drawing is stored.

tools/host/make_placeholder_files.py writes files that stand in for missing files of the game: empty lists, and names that the
code asks for. They hold no data of the game.

## What the linker does not show

- **Function addresses of the image.** Two are left as numbers: ReadFile and GetOverlappedResult, the default callbacks of XACT
  (msg_xact_engine_api.cpp). All other callbacks of the game point to functions of the program.
- **Addresses in 32 bits.** Many structures have the layout of the console, with pointers in `uint32_t` fields, because files are
  loaded in this form. phGuestAddress(), AddressOf() and similar helpers cut a host address to 32 bits, and phGuestPtr(),
  GuestPointer() and others make a pointer of it again. So the memory of the game, its global objects and its functions must lie
  in one known area of 4 GB, and the second kind of helper has to add the start of that area.
- **Vtable addresses of the image.** Many places still write such an address (0x8202.... to 0x820B....) into an object, mostly in
  src/physics, src/scene and the player and ball files. A virtual call through it (phGuestVCall, VCALL) needs the original image
  in memory and the code behind it. These classes have to become C++ classes with virtual functions, as most others are.
- **Byte order.** The image and the data files are big-endian. Files that are read number by number are converted; for
  resources that are placed in memory as a whole this is still to be done.
- **Initial values.** Globals have the values of the image where a function was seen to depend on them. The initialisers of the
  original (825B0014) run in link order; the C++ rules only promise the order inside one file.
