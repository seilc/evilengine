#ifndef ZBOMB_H
#define ZBOMB_H

#include "zHitParameters.h"

struct xBound;
struct xEnt;
struct xVec3;
struct zPlayer;

#if RAT || ROTU
void bound_damage(xBound& bound, xEnt* fromEnt, S32 player_damage, S32 obj_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback, zHitSource hitSource, zHitTarget hitTarget);
void bound_damage_against_player(xBound& bound, xEnt* fromEnt, zPlayer* playerEnt, S32 player_damage, F32 awayKnockback, F32 upKnockback, zHitSource hitSource, zHitTarget hitTarget);
void cylinder_damage(xEnt* fromEnt, const xVec3& epicenter, F32 blastRadius, F32 blastHeight_2, S32 player_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback, zHitSource hitSource, zHitTarget hitTarget); // UNUSED
void sphere_damage(xEnt* fromEnt, const xVec3& epicenter, F32 blastRadius, S32 player_damage, S32 obj_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback, zHitSource hitSource, zHitTarget hitTarget = zHT_GENERAL);
void sphere_damage_against_player(xEnt* fromEnt, zPlayer* playerEnt, const xVec3& epicenter, F32 blastRadius, S32 player_damage, F32 awayKnockback, F32 upKnockback, zHitSource hitSource, zHitTarget hitTarget);

inline void bound_damage(xBound& bound, xEnt* fromEnt, S32 player_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback, zHitSource hitSource, zHitTarget hitTarget); // UNUSED

inline void sphere_damage(xEnt* fromEnt, const xVec3& epicenter, F32 blastRadius, S32 player_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback, zHitSource hitSource, zHitTarget hitTarget)
{
    sphere_damage(fromEnt, epicenter, blastRadius, player_damage, npc_damage, npc_damage, awayKnockback, upKnockback, hitSource, hitTarget);
}
inline void sphere_damage(xEnt* fromEnt, const xVec3& epicenter, F32 blastRadius, S32 damage, F32 awayKnockback, F32 upKnockback, zHitSource hitSource, zHitTarget hitTarget)
{
    sphere_damage(fromEnt, epicenter, blastRadius, damage, damage, awayKnockback, upKnockback, hitSource, hitTarget);
}
#else
#if IN_JUL19
void bound_damage(xBound& bound, xEnt* fromEnt, S32 player_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback);
#else
void bound_damage(xBound& bound, xEnt* fromEnt, S32 player_damage, S32 obj_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback);
#endif
void cylinder_damage(xEnt* fromEnt, const xVec3& epicenter, F32 blastRadius, F32 blastHeight_2, S32 player_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback);
#if IN_JUL19
void sphere_damage(xEnt* fromEnt, const xVec3& epicenter, F32 blastRadius, S32 player_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback);
#else
void sphere_damage(xEnt* fromEnt, const xVec3& epicenter, F32 blastRadius, S32 player_damage, S32 obj_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback);

inline void bound_damage(xBound& bound, xEnt* fromEnt, S32 player_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback)
{
    bound_damage(bound, fromEnt, player_damage, npc_damage, npc_damage, awayKnockback, upKnockback);
}
#endif

inline void cylinder_damage(xEnt* fromEnt, const xVec3& epicenter, F32 blastRadius, F32 blastHeight_2, S32 damage, F32 awayKnockback, F32 upKnockback)
{
    cylinder_damage(fromEnt, epicenter, blastRadius, blastHeight_2, damage, damage, awayKnockback, upKnockback);
}

#if !IN_JUL19
inline void sphere_damage(xEnt* fromEnt, const xVec3& epicenter, F32 blastRadius, S32 player_damage, S32 npc_damage, F32 awayKnockback, F32 upKnockback)
{
    sphere_damage(fromEnt, epicenter, blastRadius, player_damage, npc_damage, npc_damage, awayKnockback, upKnockback);
}
#endif

inline void sphere_damage(xEnt* fromEnt, const xVec3& epicenter, F32 blastRadius, S32 damage, F32 awayKnockback, F32 upKnockback)
{
    sphere_damage(fromEnt, epicenter, blastRadius, damage, damage, awayKnockback, upKnockback);
}

namespace z {

class bomb
{
public:
    static void scene_setup();
};

}
#endif

#endif
