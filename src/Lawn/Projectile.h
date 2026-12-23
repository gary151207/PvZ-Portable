/*
 * Copyright (C) 2026 Zhou Qiankang <wszqkzqk@qq.com>
 *
 * SPDX-License-Identifier: LGPL-3.0-or-later
 *
 * This file is part of PvZ-Portable.
 *
 * PvZ-Portable is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * PvZ-Portable is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with PvZ-Portable. If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef __PROJECTILE_H__
#define __PROJECTILE_H__

#include <cstdint>
#include "../ConstEnums.h"
#include "GameObject.h"

class Plant;
class Zombie;
namespace Sexy
{
    class Graphics;
};
using namespace Sexy;

class ProjectileDefinition
{
public:
    ProjectileType          mProjectileType;
    int32_t                 mImageRow;
    int32_t                 mDamage;
};
extern ProjectileDefinition gProjectileDefinition[NUM_PROJECTILES];

class Projectile : public GameObject
{
public:
    int32_t                 mFrame;
    int32_t                 mNumFrames;
    int32_t                 mAnimCounter;
    float                   mPosX;
    float                   mPosY;
    float                   mPosZ;
    float                   mVelX;
    float                   mVelY;
    float                   mVelZ;
    float                   mAccZ;
    float                   mShadowY;
    bool                    mDead;
    int32_t                 mAnimTicksPerFrame;
    ProjectileMotion        mMotionType;
    ProjectileType          mProjectileType;
    int32_t                 mProjectileAge;
    int32_t                 mClickBackoffCounter;
    float                   mRotation;
    float                   mRotationSpeed;
    bool                    mOnHighGround;
    uint8_t                 mMagnetItemType; // MagnetItemType and damage fit the legacy alignment gap.
    uint16_t                mMagnetDamage;
    int32_t                 mDamageRangeFlags;
    int32_t                 mHitTorchwoodGridX;
    bool                    mBlueFire;  // +Gaga: 火炬树桩点燃时随机变异出的蓝火豌豆
    bool                    mMelonDamageBoosted;  // +Gaga: 西瓜片/冰瓜片的双倍伤害标记
    bool                    mCattailDamageBoosted;  // Fits in the alignment padding before mAttachmentID.
    AttachmentID            mAttachmentID;
    float                   mCobTargetX;
    int32_t                 mCobTargetRow;
    ZombieID                mTargetZombieID; // For star fragments, the zombie to skip.
    int32_t                 mLastPortalX;

public:
    static constexpr int    STAR_DIRECTION_COUNT = 5;
    static constexpr int    PUFF_CENTER = 13;
    static constexpr int    ROOF_SHADOW_OFFSET = 55;
    static constexpr int    DEFAULT_WIDTH = 40;

    Projectile();
    ~Projectile();

    void                    ProjectileInitialize(int theX, int theY, int theRenderOrder, int theRow, ProjectileType theProjectileType, ProjectileMotion theMotionType);
    void                    SetStarDirection(int theDirection);
    void                    Update();
    void                    Draw(Graphics* g);
    void                    DrawShadow(Graphics* g);
    void                    Die();
    void                    DoImpact(Zombie* theZombie);
    void                    UpdateMotion();
    void                    CheckForCollision();
    Zombie*                 FindCollisionTarget();
    void                    UpdateLobMotion();
    void                    LaunchCattailLob(Zombie* theTargetZombie, int theFallbackX, int theFallbackRow, bool theDamageBoosted);
    void                    UpdateCattailLobMotion();
    void                    CheckForHighGround();
    bool                    CantHitHighGround();
    bool                    IsCactusSpike() const;
    void                    DoSplashDamage(Zombie* theZombie);
    ProjectileDefinition&   GetProjectileDef();
    int                     GetDamage();
    unsigned int            GetDamageFlags(Zombie* theZombie/* = nullptr*/);
    Rect                    GetProjectileRect();
    void                    UpdateNormalMotion();
    Plant*                  FindCollisionTargetPlant();
    void                    ConvertToFireball(int theGridX);
    void                    ConvertToPea(int theGridX);
    void                    IgniteToFireball();
    void                    AttachFirePeaReanim();
    bool                    IsSplashDamage(Zombie* theZombie/* = nullptr*/);
    void                    PlayImpactSound(Zombie* theZombie);
    bool                    IsZombieHitBySplash(Zombie* theZombie);
    bool                    PeaAboutToHitTorchwood();

private:
    static constexpr int    ELECTRIC_STAR_LIGHTNING_INTERVAL = 30;
    static constexpr int    ELECTRIC_STAR_MAX_TARGETS = 5;
    void                    UpdateElectricStar();
    void                    DrawElectricStar(Graphics* g);
    bool                    IsGloomSpore() const;
    Zombie*                 FindMagnetTarget();
    bool                    IsStar() const;
    void                    SpawnStarFragments(ZombieID theHitZombieID);
};

#endif
