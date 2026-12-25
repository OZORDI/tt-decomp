/**
 * types.cpp — the classes that are in resource files, for tools/assets/layout.py
 *
 * layout.py compiles this file twice, for the console and for the host, and reads the layout of every class below, and
 * of every class that they lead to, from the debug information. Nothing here is linked into the game.
 */
#include "game/level/lvl_level.hpp"
#include "game/level/lvl_table.hpp"
#include "game/creature/fx_cloth.hpp"
#include "game/pong_drawable.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/fx_lvl_anim.hpp"
#include "graphics/grc_texture_xenon.hpp"
#include "graphics/grc_vertex_buffer.hpp"
#include "physics/environment_cloth.hpp"
#include "physics/ph_archetype.hpp"
#include "physics/ph_bound.hpp"
#include "physics/ph_bound_layout.hpp"
#include "physics/ph_collider.hpp"
#include "physics/ph_physics.hpp"
#include "physics/ph_polytree.hpp"
#include "rage/animation/anim_channel.hpp"
#include "rage/animation/anim_dof.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/data/at_string_map.hpp"
#include "rage/grblendshapes/grb_blend_shape.hpp"
#include "rage/grmodel/grm_edge_model.hpp"
#include "rage/grmodel/grm_geometry.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"

/** The first object of each kind of file, and classes that are only found by a number or by an address in an integer. */
struct ResourceClasses {
    lvlLevel* m_01;
    lvlTable* m_02;

    grmModelGeom* m_10;
    grmShaderBasic* m_11;
    grmShaderFx* m_12;
    grcTextureXenon* m_13;
    grcTextureReference* m_14;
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
    phPolytree* m_35;
    phPolygonLayout* m_36;
    phBoundRef* m_37;
    phMat44* m_38;
    rage::phCollider* m_39;
    environmentClothLayout* m_50;
    clothControllerLayout* m_51;
    phClothVerletInst* m_52;
    rage::phClothVerletBehavior* m_53;
    rage::phVerletCloth* m_54;
    rage::phVerletEdge* m_55;
    rage::phClothPolygonMap* m_56;

    AnimChannelRawFloat* m_40;
    AnimChannelRawVector* m_41;
    AnimChannelRawQuaternion* m_42;
    AnimChannelStaticFloat* m_43;
    AnimChannelCurveFloat* m_44;
    AnimChannelQuantizeFloat* m_45;
    AnimChannelRawInt* m_46;
    AnimChannelRawBool* m_47;
    AnimChannelStaticQuaternion* m_48;

    decltype(sizeof(atArray<uint32_t>)) m_90;
    decltype(sizeof(rage::ResourceOwner<grbBlendShape>)) m_91;
};
ResourceClasses g_resourceClasses;
