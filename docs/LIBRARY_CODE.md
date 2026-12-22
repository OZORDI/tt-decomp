# Library code in the image

This map says which address ranges are statically linked libraries and which are game code. Library code does not have to be
written; the game only needs its entry points. All ranges are half open: the end address belongs to the next range.

## Ranges

|Start|End|What|Confidence|Functions|
|-|-|-|-|-|
|820C0000|82352298|Game and RAGE|high|8,474|
|82352298|82368158|Direct3D (D3D9LTCG)|high|401|
|82368158|823F3F58|Game and RAGE|high| |
|823F3F58|823F6400|zlib 1.2.1 inflate|high|9|
|823F6400|823F6408|Game: shared deleting stub, also used as zlib's free|high|1|
|823F6408|823F6920|zlib 1.2.1 inflate_table|high|1|
|823F6920|8242B760|Game and RAGE|high| |
|8242B760|8243E898|XAPILIB, LIBCMT and LIBCPMT, mixed|high|323|
|8243E898|8243EA40|Library, but not clear which (LIBCMT or XGRAPHC)|medium|3|
|8243EA40|82447A68|XGRAPHC|high|37|
|82447A68|8245FCD8|XACT|high|649|
|8245FCD8|824807A8|XAUD (XAudio)|high|444|
|824807A8|82481AF8|X3DAUD (X3DAudio)|high|13|
|82481AF8|82481D50|XNET|high|25|
|82481D50|82566598|XMEDIA (movie player, video and audio decoders)|high|1,419|
|82566598|82566898|XMP (background music override)|high|5|
|82566898|82569A60|XAPILIB and LIBCMT|high|107|
|82569A60|8256AB38|XONLINE|medium: exact end|25|
|8256AB38|8257B060|XHV (voice chat and its codec)|high; medium for the exact start|259|
|8257B060|8257B8C0|XAPILIB (user profile, timers, mutexes)|high|23|
|8257B8C0|825835D8|Game: compiler-made initialisers of globals|high|625|
|825835D8|825836E8|Library initialisers|medium|5|
|825836E8|82585CA8|Game: compiler-made destructors of globals|high|189|
|82585CA8|82585CEC|Library destructors of globals|medium|3|
|82585CEC|825868FC|Kernel and XAM import thunks|high|193|
|82586A00|82586E4C|Section .no_bbt, XMEDIA|medium|2|
|82587000|8259C3E8|Seven sections .embsec_, XMEDIA|high|57|
|8259C400|825AC1BC|Section BINK, Bink by RAD Game Tools|high|90|

The function numbers come from symbols.txt together with .pdata. "High" for a range means its content; borders were read function by
function and are exact unless the table says otherwise.

## Evidence

1. The XEX header (optional header 0x200FF) lists the linked libraries, all version 2.0.2417: XAPILIB, XBOXKRNL, LIBCPMT, XGRAPHC,
   XACT, XAUD, X3DAUD, XNET, XMEDIA, XMP, XONLINE, XHV, D3D9LTCG. **XACT is a Microsoft library**, not Rockstar code.
2. Link order. The linker placed the game objects first and the libraries after them, in nearly the order of that list. Constant
   data has the same order: from 0x8242B760 to 0x8257B8C0 the functions use 0x82000600-0x82027390, and the libraries follow each
   other there too. Game constants start at 0x82027390.
3. RTTI. The game was built with RTTI, the Microsoft libraries without. No vtable that belongs to a library range has a type
   record. The eight functions in library ranges that appear in a game vtable are tiny (16 bytes or less, except the pure-call
   handler at 0x82430180): the linker merged identical functions. This works both ways: "return 1" at 0x8210CAF8 is used by 53
   library vtable slots.
4. Imports. Outside the import thunks, Xam*, Nt*, NetDll_*, XMA* and XAudio* imports are called only from library ranges. The kernel
   imports the game calls itself are TLS calls, a few Rtl*/Ke*/Xam* ones, and those made by Direct3D.
5. Strings and constants, per library:
   - Direct3D: "ERR[D3D]" and PIX messages, the Vd* display imports, pairs of Set/Get functions for each render and sampler state,
     known signatures (D3DDevice_GetSamplerState_*, D3D::Lock2DSurface). The name "LTCG" explains its place between game
     objects: it was compiled by the linker together with the game.
   - zlib: the copyright text "inflate 1.2.1", its error messages, its length and distance tables. Only fiPackfile calls it. Its
     allocation callback (0x823F63A0) goes through the game's allocator, so that one function was adapted by Rockstar.
   - XACT: C functions that forward to one global engine object, then classes for engine, sound bank, wave bank, cue and sound.
   - XAUD: XAudioRegisterRenderDriverClient, XMACreateContext, voice category imports.
   - X3DAUD: 0x824807A8 takes a speaker mask, tests the low-frequency bit and stores the speed of sound and the float just below it.
   - XNET: every function forwards to one NetDll_ import.
   - XMEDIA: "CCalMoviePlayer::Seek", "WMFDecodeX86", "WMASPDIF", shaders built by the Xbox 360 shader compiler. The code is entered
     from pongXMVMovie at four places. The long functions between 0x82494000 and 0x82566000 are its video and audio decoders.
   - XMP: messages to application 0xFA, sent only by the two movie classes.
   - XHV: XamVoice* imports; one entry point, called when rlVoice starts.
   - Bink: its own section and "Not a Bink file.".

## What is left to write

|Kind|Functions without a body|Bytes|
|-|-|-|
|Library|2,964|1,383,000|
|Initialisers and destructors of game globals|790|38,000|
|Game|8,092|2,813,000|

- About a third of the bytes that looked unfinished is library code. That includes all of the roughly 1,500 functions named
  `atSingleton_*` between 0x82480000 and 0x82580000.
- The initialisers and destructors must not be written as functions. They appear by themselves when each global object is defined with
  its constructor. They are the best source for which globals exist and which constructor arguments they get. The table at
  0x825B0014 lists the initialisers in link order.
- The program still needs replacements for the library functions the game enters: 287 functions, before replacements at a higher
  level (SDL, OpenGL) reduce that number.

## Source files that describe library code

Names in these files that refer to physics, animation or message classes are wrong.

|File|Really|
|-|-|
|src/physics/ph_articulated_collider_state.cpp|Direct3D render and sampler state functions (177)|
|src/physics/ph_vtable_thunks.cpp, ph_xaudio_voice.cpp, ph_xaudio_objects.cpp|XAudio, some XACT and XHV|
|src/physics/ph_instances.cpp|XMEDIA, XAudio, XHV, Direct3D, XONLINE|
|src/physics/ph_object.cpp|XMEDIA (all 37)|
|src/game/misc/cal_*.cpp|XMEDIA; cal_movie_device.cpp is Direct3D|
|src/game/network/msg_xact*.cpp|XACT; tested against the original and usable as its replacement|
|src/rage/audio/aud_scene.cpp|XACT and XAudio entry points|
|src/rage/io/crt_wrappers.cpp, src/crt|C runtime and XAPILIB|
|src/xam/voice_chat.c|XHV|
|src/rage/memory.cpp, src/rage/memory/bit_reader.cpp, src/rage/animation/cr_anim_dof.cpp, src/physics/ph_bound_misnamed.cpp|partly XMEDIA|
|src/rage/io/static_initializers.cpp|initialisers and destructors of globals|
