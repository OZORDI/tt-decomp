/**
 * types.cpp — the classes that are in resource files, for tools/assets/layout.py
 *
 * layout.py compiles this file twice, for the console and for the host, and reads the layout of every class below, and
 * of every class that they lead to, from the debug information. Nothing here is linked into the game.
 */
#include "anim/pcr_anim_blenders.hpp"
#include "anim/pcr_anim_events.hpp"
#include "anim/pcr_face_anim_blender.hpp"
#include "anim/pcr_serve_blender.hpp"
#include "anim/pcr_swing.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "anim/pong_blender_resource.hpp"
#include "game/ball/pong_paddle.hpp"
#include "game/creature/locomotion_state_internal.hpp"
#include "game/creature/look_at_driver.hpp"
#include "game/level/lvl_level.hpp"
#include "game/level/lvl_table.hpp"
#include "game/creature/fx_cloth.hpp"
#include "game/creature/fx_hair.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/creature/pong_hair_data.hpp"
#include "game/network/pong_remote_player.hpp"
#include "game/player/ai_player.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/pong_drawable.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/fx_ambient.hpp"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/fx_body_springs.hpp"
#include "graphics/fx_crowd.hpp"
#include "graphics/fx_lvl_anim.hpp"
#include "graphics/fx_reticle.hpp"
#include "graphics/fx_strings.hpp"
#include "graphics/grc_texture_xenon.hpp"
#include "graphics/grc_vertex_buffer.hpp"
#include "physics/environment_cloth.hpp"
#include "physics/frag_type_child.hpp"
#include "physics/ph_archetype.hpp"
#include "physics/ph_bound.hpp"
#include "physics/ph_bound_layout.hpp"
#include "physics/ph_cloth_topology.hpp"
#include "physics/ph_collider.hpp"
#include "physics/ph_physics.hpp"
#include "physics/ph_polytree.hpp"
#include "rage/animation/anim_channel.hpp"
#include "rage/animation/anim_dof.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/ik_solver.hpp"
#include "rage/animation/motion_clip.hpp"
#include "rage/animation/motion_clip_factory.hpp"
#include "rage/animation/registered_playback.hpp"
#include "rage/animation/registered_root.hpp"
#include "rage/animation/registration_curve.hpp"
#include "rage/curve/cv_curve.hpp"
#include "rage/data/at_string_map.hpp"
#include "rage/grblendshapes/grb_blend_shape.hpp"
#include "rage/grmodel/grm_edge_model.hpp"
#include "rage/grmodel/grm_geometry.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/swf_definitions.hpp"
#include "ui/portraits.hpp"

/** The first object of each kind of file, and classes that are only found by a number or by an address in an integer. */
struct ResourceClasses {
    lvlLevel* m_01;
    lvlTable* m_02;
    pongPlayer* m_03;
    PortraitResource* m_04;
    pongPaddle* m_05;
    fxAmbient* m_06;
    fxCrowdManager* m_07;

    rage::grmModelGeom* m_10;
    rage::grmShaderBasic* m_11;
    rage::grmShaderFx* m_12;
    rage::grcTextureXenon* m_13;
    rage::grcTextureReference* m_14;
    grcTextureDictionary* m_15;

    phDemoObject* m_20;
    rage::phInst* m_21;
    rage::phArchetype* m_22;
    rage::phArchetypePhys* m_23;
    rage::phArchetypeDamp* m_24;
    rage::phBoundSphere* m_25;
    rage::phBoundCapsule* m_26;
    rage::phBoundBox* m_27;
    rage::phBoundGeometry* m_28;
    rage::phBoundOctree* m_29;
    rage::phBoundQuadtree* m_30;
    rage::phBoundOTGrid* m_31;
    rage::phBoundRibbon* m_32;
    rage::phBoundSurface* m_33;
    rage::phBoundComposite* m_34;
    rage::phBoundTaperedCapsule* m_57;
    phPolytree* m_35;
    phPolygonLayout* m_36;
    phBoundRef* m_37;
    phMat44* m_38;
    rage::phCollider* m_39;
    rage::environmentCloth* m_50;
    rage::clothController* m_51;
    rage::phClothVerletInst* m_52;
    rage::phClothVerletBehavior* m_53;
    rage::phVerletCloth* m_54;
    rage::phVerletEdge* m_55;
    rage::phClothPolygonMap* m_56;
    rage::phClothTopology* m_58;

    rage::crAnimDofVector3* m_16;
    rage::crAnimDofQuaternion* m_17;
    rage::crAnimDofFloat* m_18;
    rage::crAnimChannelRawFloat* m_40;
    rage::crAnimChannelRawVector3* m_41;
    rage::crAnimChannelRawQuaternion* m_42;
    rage::crAnimChannelStaticFloat* m_43;
    rage::crAnimChannelCurveFloat* m_44;
    rage::crAnimChannelQuantizeFloat* m_45;
    rage::crAnimChannelRawInt* m_46;
    rage::crAnimChannelRawBool* m_47;
    rage::crAnimChannelStaticQuaternion* m_48;

    pcrAnimEventFootContact* m_60;
    pcrAnimEventFootScuff* m_61;
    pcrAnimEventFootStep* m_62;
    pcrAnimEventFootStomp* m_63;
    pcrAnimEventMsg* m_64;
    pcrAnimEventMsg_s* m_65;
    pcrSwingMissRangeSphere* m_66;
    pcrSwingMissRangeHeading* m_67;
    pongSkelLookAtDriver* m_68;
    pongBlendLookAtDriver* m_69;
    LocomotionStateAnim* m_70;
    LocomotionStateMf* m_71;
    rage::crIKSolverSimpleSpine* m_72;
    rage::crIKSolverSimpleHead* m_73;
    rage::crIKSolverGleicherLimb* m_74;
    rage::crIKSolverIterativeLimb* m_75;
    rage::mfHierarchyRAGE* m_76;
    LookAtWanderer* m_77;
    ClipPlayer* m_78;
    rage::fragType* m_80;
    rage::fragTypeChild* m_81;
    rage::fragTypeGroupLayout* m_82;
    rage::fragDrawable* m_83;
    rage::evtSet* m_84;
    rage::evtInstance* m_85;

    rage::swfFILE* m_110;
    rage::swfSHAPE* m_111;
    rage::swfSPRITE* m_112;
    rage::swfBUTTON* m_113;
    rage::swfBITMAP* m_114;
    rage::swfFONT* m_115;
    rage::swfTEXT* m_116;
    rage::swfEDITTEXT* m_117;
    rage::swfCMD_PlaceObject2* m_118;
    rage::swfCMD_PlaceObject2ClipEvent* m_119;
    rage::swfCMD_RemoveObject2* m_120;
    rage::swfCMD_DoAction* m_121;
    rage::swfCMD_DoInitAction* m_122;
    rage::swfFONTSHEET* m_123;
    rage::swfGRADIENT* m_124;
    rage::swfACTIONS* m_125;

    decltype(sizeof(atArray<uint32_t>)) m_90;
    decltype(sizeof(atArray<void*>)) m_92;
    decltype(sizeof(rage::atMap<const char*, pcrAnimObserved*>::Entry)) m_100;
    decltype(sizeof(rage::atMap<const char*, ClipPlayer*>::Entry)) m_101;
    decltype(sizeof(VectorN<30>)) m_98;
    decltype(sizeof(VectorN<90>)) m_99;
    decltype(sizeof(cvCurveNurbs<VectorN<30>>)) m_94;
    decltype(sizeof(cvCurveNurbs<VectorN<90>>)) m_95;
    decltype(sizeof(cvCurveNurbsWM<Vector2WM>)) m_96;
    decltype(sizeof(cvCurveNurbsWM<Vector3WM>)) m_97;
    decltype(sizeof(cvCurveNurbsWM<VectorN<30>>)) m_104;
    decltype(sizeof(cvCurveNurbsWM<VectorN<90>>)) m_105;
    decltype(sizeof(rage::atMap<const char*, pongAnimationInfo*>::Entry)) m_93;
    decltype(sizeof(rage::ResourceOwner<grbBlendShape>)) m_91;
    decltype(sizeof(rage::ResourceOwner<rage::crAnimChannel>)) m_102;
    decltype(sizeof(rage::atMap<const char*, rage::crAnimation*>::Entry)) m_103;
};
ResourceClasses g_resourceClasses;
