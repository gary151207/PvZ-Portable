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

#include <algorithm>
#include <cmath>
#include "Board.h"
#include "Plant.h"
#include "Zombie.h"
#include "Cutscene.h"
#include "Projectile.h"
#include "../LawnApp.h"
#include "../Resources.h"
#include "../GameConstants.h"
#include "../Sexy.TodLib/TodFoley.h"
#include "../Sexy.TodLib/TodParticle.h"
#include "../Sexy.TodLib/TodDebug.h"
#include "../Sexy.TodLib/Reanimator.h"
#include "../Sexy.TodLib/Attachment.h"
#include "../Sexy.TodLib/EffectSystem.h"
#include "../Sexy.TodLib/FilterEffect.h"
#include "Widget/AchievementsScreen.h"

//+Gaga: 冻结冰锥命中后把僵尸冻成冰块的概率（百分比）
static const int ICE_SPIKE_FREEZE_CHANCE_PERCENT = 50;
//+Gaga: 火炬树桩点燃的豌豆有 10% 概率变异成蓝火豌豆
static const int BLUE_FIRE_CHANCE_PERCENT = 10;
//+Gaga: 蓝火豌豆的直击与溅射伤害（溅射不衰减）
static const int BLUE_FIRE_DAMAGE = 80;
static constexpr int CACTUS_SPIKE_PENETRATIONS = 5;
static constexpr int BIG_STAR_SCALE = 2;
static constexpr float BIG_CABBAGE_SCALE = 3.0f;
static constexpr int CATTAIL_SKY_HEIGHT = 700;
static constexpr int CATTAIL_SKY_SPEED = 8;
static constexpr int CATTAIL_SKY_PHASE_TICKS = CATTAIL_SKY_HEIGHT / CATTAIL_SKY_SPEED + 1;

//+Gaga: 把火焰动画染成蓝火：先压掉原本的黄色，再盖一层半透明蓝色
static void TintReanimBlue(Reanimation* theReanim)
{
	theReanim->mColorOverride = Color(96, 160, 255);
	theReanim->mExtraOverlayColor = Color(0, 96, 255, 150);
	theReanim->mEnableExtraOverlayDraw = true;
}

ProjectileDefinition gProjectileDefinition[] = {
	{ ProjectileType::PROJECTILE_PEA,           0,  20  },
	{ ProjectileType::PROJECTILE_SNOWPEA,       0,  20  },
	{ ProjectileType::PROJECTILE_CABBAGE,       0,  40  },
	{ ProjectileType::PROJECTILE_MELON,         0,  80  },
	{ ProjectileType::PROJECTILE_PUFF,          0,  20  },
	{ ProjectileType::PROJECTILE_WINTERMELON,   0,  80  },
	{ ProjectileType::PROJECTILE_FIREBALL,      0,  40  },
	{ ProjectileType::PROJECTILE_STAR,          0,  20  },
	{ ProjectileType::PROJECTILE_SPIKE,         0,  20  },
	{ ProjectileType::PROJECTILE_BASKETBALL,    0,  75  },
	{ ProjectileType::PROJECTILE_KERNEL,        0,  20  },
	{ ProjectileType::PROJECTILE_COBBIG,        0,  300 },
	{ ProjectileType::PROJECTILE_BUTTER,        0,  40  },
	{ ProjectileType::PROJECTILE_ZOMBIE_PEA,    0,  20  },
	{ ProjectileType::PROJECTILE_ICE_SPIKE,     0,  20  },
	{ ProjectileType::PROJECTILE_CACTUS_SPIKE,  0,  20  },
	{ ProjectileType::PROJECTILE_CACTUS_SPIKE_WHITE, 0, 30 },
	{ ProjectileType::PROJECTILE_BIG_STAR,      0,  40  },
	{ ProjectileType::PROJECTILE_MAGNET_ITEM,   0,   0  },
	{ ProjectileType::PROJECTILE_BIG_CABBAGE,   0, 120  },
	{ ProjectileType::PROJECTILE_ELECTRIC_STAR, 0,  10  }
};

Projectile::Projectile()
{
}

Projectile::~Projectile()
{
	AttachmentDie(mAttachmentID);
}

void Projectile::ProjectileInitialize(int theX, int theY, int theRenderOrder, int theRow, ProjectileType theProjectileType, ProjectileMotion theMotionType)
{
	int aGridX = mBoard->PixelToGridXKeepOnBoard(theX, theY);
	mProjectileType = theProjectileType;
	mPosX = theX;
	mPosY = theY;
	mPosZ = 0.0f;
	mVelX = 0.0f;
	mVelY = 0.0f;
	mVelZ = 0.0f;
	mAccZ = 0.0f;
	mShadowY = mBoard->GridToPixelY(aGridX, theRow) + (mBoard->StageHasRoof() ? ROOF_SHADOW_OFFSET : 67);
	mHitTorchwoodGridX = -1;
	mBlueFire = false;
	mMelonDamageBoosted = false;
	mCattailDamageBoosted = false;
	mMagnetItemType = MAGNET_ITEM_NONE;
	mMagnetDamage = 0;
	mMotionType = theMotionType;
	mFrame = 0;
	mNumFrames = 1;
	mRow = theRow;
	mCobTargetX = 0.0f;
	mDamageRangeFlags = 0;
	mDead = false;
	mAttachmentID = AttachmentID::ATTACHMENTID_NULL;
	mCobTargetRow = 0;
	mTargetZombieID = ZombieID::ZOMBIEID_NULL;
	mOnHighGround = mBoard->mGridSquareType[aGridX][theRow] == GridSquareType::GRIDSQUARE_HIGH_GROUND;
	mRenderOrder = theRenderOrder;
	mRotation = 0.0f;
	mRotationSpeed = 0.0f;
	mWidth = DEFAULT_WIDTH;
	mHeight = 40;
	mProjectileAge = 0;
	mClickBackoffCounter = 0;
	mAnimTicksPerFrame = 0;

	switch (mProjectileType)
	{
	case PROJECTILE_ELECTRIC_STAR:
		mWidth = IMAGE_PROJECTILE_STAR->GetCelWidth();
		mHeight = IMAGE_PROJECTILE_STAR->GetCelHeight();
		break;
	case PROJECTILE_MAGNET_ITEM:
		mRotationSpeed = 0.12f;
		mDamageRangeFlags = (1U << DAMAGES_GROUND) | (1U << DAMAGES_FLYING);
		FindMagnetTarget();
		break;
	case ProjectileType::PROJECTILE_CABBAGE:
	case ProjectileType::PROJECTILE_BIG_CABBAGE:
	case ProjectileType::PROJECTILE_BUTTER:
		mRotation = -7 * PI / 25;  // DEG_TO_RAD(-50.4f);
		mRotationSpeed = RandRangeFloat(-0.08f, -0.02f);
		break;
	case ProjectileType::PROJECTILE_MELON:
	case ProjectileType::PROJECTILE_WINTERMELON:
		mRotation = -2 * PI / 5;  // DEG_TO_RAD(-72.0f);
		mRotationSpeed = RandRangeFloat(-0.08f, -0.02f);
		break;
	case ProjectileType::PROJECTILE_KERNEL:
		mRotation = 0.0f;
		mRotationSpeed = RandRangeFloat(-0.2f, -0.08f);
		break;
	case ProjectileType::PROJECTILE_SNOWPEA:
	case ProjectileType::PROJECTILE_ICE_SPIKE:
	{
		TodParticleSystem* aParticle = mApp->AddTodParticle(mPosX + 8.0f, mPosY + 13.0f, 400000, ParticleEffect::PARTICLE_SNOWPEA_TRAIL);
		AttachParticle(mAttachmentID, aParticle, 8.0f, 13.0f);
		break;
	}
	case ProjectileType::PROJECTILE_FIREBALL:
		TOD_ASSERT(false);
		break;
	case ProjectileType::PROJECTILE_COBBIG:
		mWidth = IMAGE_REANIM_COBCANNON_COB->GetWidth();
		mHeight = IMAGE_REANIM_COBCANNON_COB->GetHeight();
		mRotation = PI / 2;
		break;
	case ProjectileType::PROJECTILE_PUFF:
	{
		// 每条拖尾常驻约 4 个粒子，淡出时可能翻倍。高负载时仅省去八向孢子的拖尾。
		auto* aHolder = mApp->mEffectSystem->mParticleHolder;
		if (mMotionType == ProjectileMotion::MOTION_FAN &&
			(aHolder->IsOverLoaded() || aHolder->mParticleSystems.mSize >= MAX_PARTICLES_SIZE / 8))
			break;
		TodParticleSystem* aParticle = mApp->AddTodParticle(mPosX + PUFF_CENTER, mPosY + PUFF_CENTER, 400000, ParticleEffect::PARTICLE_PUFFSHROOM_TRAIL);
		AttachParticle(mAttachmentID, aParticle, PUFF_CENTER, PUFF_CENTER);
		break;
	}
	case ProjectileType::PROJECTILE_BASKETBALL:
		mRotation = RandRangeFloat(0.0f, 2 * PI);
		mRotationSpeed = RandRangeFloat(0.05f, 0.1f);
		break;
	case ProjectileType::PROJECTILE_STAR:
	case ProjectileType::PROJECTILE_BIG_STAR:
		mShadowY += 15.0f;
		mRotationSpeed = RandRangeFloat(0.05f, 0.1f);
		if (Rand(2) == 0)
		{
			mRotationSpeed = -mRotationSpeed;
		}
		break;
	default:
		break;
	}

	mAnimCounter = 0;
	mX = static_cast<int>(mPosX);
	mY = static_cast<int>(mPosY);
}

void Projectile::SetStarDirection(int theDirection)
{
	TOD_ASSERT(theDirection >= 0 && theDirection < STAR_DIRECTION_COUNT);
	constexpr float aSpeed = 3.33f;
	static const float aDiagonalX = std::cos(DEG_TO_RAD(30.0f)) * aSpeed;
	static const float aDiagonalY = std::sin(DEG_TO_RAD(30.0f)) * aSpeed;
	static const SexyVector2 aVelocities[STAR_DIRECTION_COUNT] = {
		{ -aSpeed, 0.0f },
		{ 0.0f, aSpeed },
		{ 0.0f, -aSpeed },
		{ aDiagonalX, aDiagonalY },
		{ aDiagonalX, -aDiagonalY }
	};

	mMotionType = ProjectileMotion::MOTION_STAR;
	mVelX = aVelocities[theDirection].x;
	mVelY = aVelocities[theDirection].y;
}

void Projectile::SpawnStarFragments(ZombieID theHitZombieID)
{
	int aX = static_cast<int>(mPosX);
	int aY = static_cast<int>(mPosY);
	for (int i = 0; i < STAR_DIRECTION_COUNT; i++)
	{
		Projectile* aFragment = mBoard->AddProjectile(aX, aY, mRenderOrder, mRow, ProjectileType::PROJECTILE_STAR);
		aFragment->mPosX = mPosX;
		aFragment->mPosY = mPosY;
		aFragment->mShadowY = mShadowY;
		aFragment->mOnHighGround = mOnHighGround;
		aFragment->mDamageRangeFlags = mDamageRangeFlags;
		aFragment->mTargetZombieID = theHitZombieID;
		aFragment->SetStarDirection(i);
	}
}

static bool ZombiePeaCanHitPlant(Plant* thePlant)
{
	if (!thePlant || thePlant->NotOnGround())
		return false;

	switch (thePlant->mSeedType)
	{
	case SEED_PUFFSHROOM:
	case SEED_SUNSHROOM:
	case SEED_POTATOMINE:
	case SEED_SPIKEWEED:
	case SEED_SPIKEROCK:
	case SEED_LILYPAD:
	case SEED_FLOWERPOT:
		return false;
	default:
		return true;
	}
}

Plant* Projectile::FindCollisionTargetPlant()
{
	Rect aProjectileRect = GetProjectileRect();
	const bool aZombiePea = mProjectileType == ProjectileType::PROJECTILE_ZOMBIE_PEA;
	const bool aRoofPea = aZombiePea && mBoard->StageHasRoof();
	const bool aRoofFan = aRoofPea && mMotionType == ProjectileMotion::MOTION_FAN;
	if (aRoofPea)
	{
		aProjectileRect.mX = static_cast<int>(mPosX) - 15;
		aProjectileRect.mY = static_cast<int>(mPosY + mPosZ);
		aProjectileRect.mHeight = IMAGE_PROJECTILEPEA->GetCelHeight();
	}

	const auto aRoofPeaHitsPlant = [&aProjectileRect](Plant* thePlant)
	{
		return GetRectOverlap(aProjectileRect, thePlant->GetPlantRect()) > 8 &&
			thePlant->GetRoofPeaTargetRect().Intersects(aProjectileRect);
	};

	Plant* aPlant = nullptr;
	while (mBoard->IteratePlants(aPlant))
	{
		if (aPlant->mRow != mRow && !aRoofFan)
			continue;

		if (aZombiePea && !ZombiePeaCanHitPlant(aPlant))
			continue;

		if (aRoofPea)
		{
			if (!aRoofPeaHitsPlant(aPlant))
				continue;

			Plant* aPumpkin = mBoard->GetPumpkinAt(aPlant->mPlantCol, aPlant->mRow);
			if (aPumpkin && aPumpkin != aPlant && aRoofPeaHitsPlant(aPumpkin))
				return aPumpkin;
			return aPlant;
		}

		Rect aPlantRect = aPlant->GetPlantRect();
		if (GetRectOverlap(aProjectileRect, aPlantRect) > 8)
		{
			if (aZombiePea)
			{
				Plant* aTarget = mBoard->GetTopPlantAt(aPlant->mPlantCol, aPlant->mRow, PlantPriority::TOPPLANT_EATING_ORDER);
				if (ZombiePeaCanHitPlant(aTarget))
					return aTarget;
			}
			else
			{
				return mBoard->GetTopPlantAt(aPlant->mPlantCol, aPlant->mRow, PlantPriority::TOPPLANT_CATAPULT_ORDER);
			}
		}
	}

	return nullptr;
}

bool Projectile::PeaAboutToHitTorchwood()
{
	// +Gaga: 双发射手扇形散射的豌豆走斜线（MOTION_FAN），同样要在火炬树桩前留出点燃的一帧
	if (mMotionType != ProjectileMotion::MOTION_STRAIGHT && mMotionType != ProjectileMotion::MOTION_FAN)
		return false;

	if (mProjectileType != ProjectileType::PROJECTILE_PEA && mProjectileType != ProjectileType::PROJECTILE_SNOWPEA && mProjectileType != ProjectileType::PROJECTILE_ICE_SPIKE)
		return false;

	Plant* aPlant = nullptr;
	while (mBoard->IteratePlants(aPlant))
	{
		if (aPlant->mSeedType == SeedType::SEED_TORCHWOOD && aPlant->mRow == mRow && !aPlant->NotOnGround() && mHitTorchwoodGridX != aPlant->mPlantCol)
		{
			Rect aPlantAttackRect = aPlant->GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);
			Rect aProjectileRect = GetProjectileRect();
			aProjectileRect.mX += 40;

			if (GetRectOverlap(aPlantAttackRect, aProjectileRect) > 10)
			{
				return true;
			}
		}
	}

	return false;
}

Zombie* Projectile::FindCollisionTarget()
{
	if (PeaAboutToHitTorchwood())  // “卡火炬”的原理，这段代码在两版内测版中均不存在
		return nullptr;

	Rect aProjectileRect = GetProjectileRect();
	Zombie* aBestZombie = nullptr;
	int aMinX = 0;
	const Zombie* aIgnoredZombie = mProjectileType == ProjectileType::PROJECTILE_STAR && mTargetZombieID != ZombieID::ZOMBIEID_NULL
		? mBoard->ZombieTryToGet(mTargetZombieID)
		: nullptr;
	const std::vector<ZombieID>* aSpikeHits = nullptr;
	if (IsCactusSpike())
	{
		auto aHits = mBoard->mCactusSpikeHits.find(this);
		if (aHits != mBoard->mCactusSpikeHits.end())
			aSpikeHits = &aHits->second;
	}

	Zombie* aZombie = nullptr;
	while (mBoard->IterateZombies(aZombie))
	{
		if (aZombie == aIgnoredZombie)
			continue;

		if ((aZombie->mZombieType == ZombieType::ZOMBIE_BOSS || aZombie->mRow == mRow) && aZombie->EffectedByDamage(static_cast<unsigned int>(mDamageRangeFlags)))
		{
			if (aZombie->mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL && mPosZ >= 45.0f)
			{
				continue;
			}

			if (IsStar() && mProjectileAge < 25 && mVelX >= 0.0f && aZombie->mZombieType == ZombieType::ZOMBIE_DIGGER)
			{
				continue;
			}

			Rect aZombieRect = aZombie->GetZombieRect();
			if (GetRectOverlap(aProjectileRect, aZombieRect) > 0)
			{
				if (aSpikeHits && std::binary_search(aSpikeHits->begin(), aSpikeHits->end(), mBoard->ZombieGetID(aZombie)))
					continue;

				if (aBestZombie == nullptr || aZombie->mX < aMinX)
				{
					aBestZombie = aZombie;
					aMinX = aZombie->mX;
				}
			}
		}
	}

	return aBestZombie;
}

static SexyVector2 MagnetTargetOffset(const Projectile& theShot, Zombie& theZombie)
{
	Rect aRect = theZombie.GetZombieRect();
	return SexyVector2(aRect.mX + aRect.mWidth * 0.5f - (theShot.mPosX + theShot.mWidth * 0.5f),
		aRect.mY + aRect.mHeight * 0.5f - (theShot.mPosY + theShot.mHeight * 0.5f));
}

Zombie* Projectile::FindMagnetTarget()
{
	Zombie* aClosest = nullptr;
	float aBestDistance = 0.0f;
	Zombie* aZombie = nullptr;
	while (mBoard->IterateZombies(aZombie))
	{
		if (!aZombie->EffectedByDamage(mDamageRangeFlags))
			continue;
		float aDistance = MagnetTargetOffset(*this, *aZombie).MagnitudeSquared();
		if (!aClosest || aDistance < aBestDistance)
		{
			aClosest = aZombie;
			aBestDistance = aDistance;
		}
	}

	mTargetZombieID = aClosest ? mBoard->ZombieGetID(aClosest) : ZOMBIEID_NULL;
	mMotionType = aClosest ? MOTION_HOMING : MOTION_STRAIGHT;
	return aClosest;
}

void Projectile::CheckForCollision()
{
	if (mMotionType == ProjectileMotion::MOTION_PUFF && mProjectileAge >= 75)
	{
		Die();
		return;
	}

	if (mPosX > WIDE_BOARD_WIDTH || mPosX + mWidth < 0.0f)
	{
		Die();
		return;
	}

	if (mMotionType == ProjectileMotion::MOTION_HOMING)
	{
		Zombie* aZombie = mBoard->ZombieTryToGet(mTargetZombieID);
		if (aZombie && aZombie->EffectedByDamage(static_cast<unsigned int>(mDamageRangeFlags)))
		{
			Rect aProjectileRect = GetProjectileRect();
			Rect aZombieRect = aZombie->GetZombieRect();
			float aHitY = mPosY;
			if (mProjectileType == PROJECTILE_MAGNET_ITEM)
			{
				aProjectileRect.mX = static_cast<int>(mPosX);
				aHitY += mHeight * 0.5f;
			}
			if (GetRectOverlap(aProjectileRect, aZombieRect) >= 0 && aHitY > aZombieRect.mY && aHitY < aZombieRect.mY + aZombieRect.mHeight)
			{
				DoImpact(aZombie);
			}
		}
		return;
	}

	// +Gaga: 斜线飞行的豌豆（双发射手的扇形散射）飞出草坪上下边界后直接消失，与杨桃的斜射一致
	if ((IsStar() || mMotionType == ProjectileMotion::MOTION_FAN) &&
		(mPosY > BOARD_HEIGHT || mPosY < 0.0f))
	{
		Die();
		return;
	}

	// 屋顶先挡住孢子，再检查同一帧是否撞到僵尸。
	if (IsGloomSpore() && mBoard->StageHasRoof() && mShadowY < mPosY)
	{
		DoImpact(nullptr);
		return;
	}

	if ((mProjectileType == ProjectileType::PROJECTILE_PEA || IsStar()) && mShadowY - mPosY > 90.0f)
	{
		return;
	}

	if (mMotionType == ProjectileMotion::MOTION_FLOAT_OVER)
	{
		return;
	}

	if (mProjectileType == ProjectileType::PROJECTILE_ZOMBIE_PEA)
	{
		Plant* aPlant = FindCollisionTargetPlant();
		if (aPlant)
		{
			const ProjectileDefinition& aProjectileDef = GetProjectileDef();
			aPlant->mPlantHealth -= aProjectileDef.mDamage;
			aPlant->mEatenFlashCountdown = std::max(aPlant->mEatenFlashCountdown, 25);

			mApp->PlayFoley(FoleyType::FOLEY_SPLAT);
			mApp->AddTodParticle(mPosX - 3.0f, mPosY + 17.0f, mRenderOrder + 1, ParticleEffect::PARTICLE_PEA_SPLAT);
			Die();
		}
		return;
	}

	while (Zombie* aZombie = FindCollisionTarget())
	{
		if (aZombie->mOnHighGround && CantHitHighGround())
		{
			return;
		}

		DoImpact(aZombie);
		if (!IsCactusSpike() || mDead)
			return;
	}
}

bool Projectile::IsCactusSpike() const
{
	return mProjectileType == ProjectileType::PROJECTILE_CACTUS_SPIKE ||
		mProjectileType == ProjectileType::PROJECTILE_CACTUS_SPIKE_WHITE;
}

bool Projectile::IsStar() const
{
	return mProjectileType == ProjectileType::PROJECTILE_STAR || mProjectileType == ProjectileType::PROJECTILE_BIG_STAR;
}

bool Projectile::IsGloomSpore() const
{
	return mProjectileType == ProjectileType::PROJECTILE_PUFF && mMotionType == ProjectileMotion::MOTION_FAN;
}

bool Projectile::CantHitHighGround()
{
	if (mMotionType == ProjectileMotion::MOTION_BACKWARDS || mMotionType == ProjectileMotion::MOTION_HOMING)
		return false;

	return (
		mProjectileType == ProjectileType::PROJECTILE_PEA ||
		mProjectileType == ProjectileType::PROJECTILE_SNOWPEA ||
		mProjectileType == ProjectileType::PROJECTILE_ICE_SPIKE ||
		IsStar() ||
		mProjectileType == ProjectileType::PROJECTILE_PUFF ||
		mProjectileType == ProjectileType::PROJECTILE_FIREBALL
		) && !mOnHighGround;
}

void Projectile::CheckForHighGround()
{
	float aShadowDelta = mShadowY - mPosY;

	if (mProjectileType == ProjectileType::PROJECTILE_PEA ||
		mProjectileType == ProjectileType::PROJECTILE_SNOWPEA ||
		mProjectileType == ProjectileType::PROJECTILE_ICE_SPIKE ||
		mProjectileType == ProjectileType::PROJECTILE_FIREBALL ||
		mProjectileType == ProjectileType::PROJECTILE_SPIKE ||
		IsCactusSpike() ||
		mProjectileType == ProjectileType::PROJECTILE_COBBIG)
	{
		if (aShadowDelta < 28.0f)
		{
			DoImpact(nullptr);
			return;
		}
	}

	if (mProjectileType == ProjectileType::PROJECTILE_PUFF && !IsGloomSpore() && aShadowDelta < 0.0f)
	{
		DoImpact(nullptr);
		return;
	}

	if (IsStar() && aShadowDelta < 23.0f)
	{
		DoImpact(nullptr);
		return;
	}

	if (CantHitHighGround())
	{
		int aGridX = mBoard->PixelToGridXKeepOnBoard(mPosX + 30, mPosY);
		if (mBoard->mGridSquareType[aGridX][mRow] == GridSquareType::GRIDSQUARE_HIGH_GROUND)
		{
			DoImpact(nullptr);
		}
	}
}

bool Projectile::IsSplashDamage(Zombie* theZombie)
{
	if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL && theZombie && theZombie->IsFireResistant())
		return false;

	return
		mProjectileType == ProjectileType::PROJECTILE_MELON ||
		mProjectileType == ProjectileType::PROJECTILE_WINTERMELON ||
		mProjectileType == ProjectileType::PROJECTILE_FIREBALL;
}

unsigned int Projectile::GetDamageFlags(Zombie* theZombie)
{
	unsigned int aDamageFlags = 0U;

	if (IsSplashDamage(theZombie))
	{
		SetBit(aDamageFlags, static_cast<int>(DamageFlags::DAMAGE_HITS_SHIELD_AND_BODY), true);
	}
	else if (mMotionType == ProjectileMotion::MOTION_LOBBED || mMotionType == ProjectileMotion::MOTION_BACKWARDS)
	{
		SetBit(aDamageFlags, static_cast<int>(DamageFlags::DAMAGE_BYPASSES_SHIELD), true);
	}
	else if (mMotionType == ProjectileMotion::MOTION_STAR && mVelX < 0.0f)
	{
		SetBit(aDamageFlags, static_cast<int>(DamageFlags::DAMAGE_BYPASSES_SHIELD), true);
	}

	if (mProjectileType == ProjectileType::PROJECTILE_SNOWPEA || mProjectileType == ProjectileType::PROJECTILE_ICE_SPIKE || mProjectileType == ProjectileType::PROJECTILE_WINTERMELON)
	{
		SetBit(aDamageFlags, static_cast<int>(DamageFlags::DAMAGE_FREEZE), true);
	}

	return aDamageFlags;
}

bool Projectile::IsZombieHitBySplash(Zombie* theZombie)
{
	Rect aProjectileRect = GetProjectileRect();
	if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL)
	{
		aProjectileRect.mWidth = 100;
	}

	int aRowDeviation = theZombie->mRow - mRow;
	Rect aZombieRect = theZombie->GetZombieRect();
	if (theZombie->IsFireResistant() && mProjectileType == ProjectileType::PROJECTILE_FIREBALL)
	{
		return false;
	}

	if (theZombie->mZombieType == ZombieType::ZOMBIE_BOSS)
	{
		aRowDeviation = 0;
	}
	if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL)
	{
		if (aRowDeviation != 0)
		{
			return false;
		}
	}
	else if (aRowDeviation > 1 || aRowDeviation < -1)
	{
		return false;
	}

	return theZombie->EffectedByDamage(static_cast<unsigned int>(mDamageRangeFlags)) && GetRectOverlap(aProjectileRect, aZombieRect) >= 0;
}

void Projectile::DoSplashDamage(Zombie* theZombie)
{
	int aZombiesGetSplashed = 0;
	Zombie* aZombie = nullptr;
	while (mBoard->IterateZombies(aZombie))
	{
		if (aZombie != theZombie && IsZombieHitBySplash(aZombie))
		{
			aZombiesGetSplashed++;
		}
	}

	int aOriginalDamage = GetDamage();
	int aSplashDamage = aOriginalDamage / 3;
	int aMaxSplashDamageAmount = aOriginalDamage * 7;
	if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL)
	{
		aMaxSplashDamageAmount = aOriginalDamage;
	}
	// +Gaga: 蓝火豌豆的溅射不会衰减：每个被溅射到的僵尸都承受与直击相同的伤害，
	// 也不会因为同时命中的目标变多而被总量上限摊薄
	if (mBlueFire)
	{
		aSplashDamage = aOriginalDamage;
	}
	int aSplashDamageAmount = aSplashDamage * aZombiesGetSplashed;
	if (!mBlueFire && aSplashDamageAmount > aMaxSplashDamageAmount)
	{
		//aSplashDamage *= aMaxSplashDamageAmount / aSplashDamage;
		aSplashDamage = aOriginalDamage * aMaxSplashDamageAmount / (aSplashDamageAmount * 3);
		aSplashDamage = std::max(aSplashDamage, 1);
	}

	aZombie = nullptr;
	while (mBoard->IterateZombies(aZombie))
	{
		if (IsZombieHitBySplash(aZombie))
		{
			unsigned int aDamageFlags = GetDamageFlags(aZombie);
			if (aZombie == theZombie)
			{
				aZombie->TakeDamage(aOriginalDamage, aDamageFlags);
			}
			else
			{
				aZombie->TakeDamage(aSplashDamage, aDamageFlags);
			}
		}
	}
}

void Projectile::LaunchCattailLob(Zombie* theTargetZombie, int theFallbackX, int theFallbackRow, bool theDamageBoosted)
{
	mMotionType = ProjectileMotion::MOTION_CATTAIL_LOB;
	mVelZ = -CATTAIL_SKY_SPEED;
	mRotation = PI / 2.0f;
	mWidth = IMAGE_PROJECTILECACTUS->GetCelWidth();
	mHeight = IMAGE_PROJECTILECACTUS->GetCelHeight();
	mCattailDamageBoosted = theDamageBoosted;
	mCobTargetX = theFallbackX;
	mCobTargetRow = theFallbackRow;
	if (theTargetZombie && theTargetZombie->EffectedByDamage(mDamageRangeFlags))
	{
		mTargetZombieID = mBoard->ZombieGetID(theTargetZombie);
		mCobTargetX = theTargetZombie->ZombieTargetLeadX(2 * CATTAIL_SKY_PHASE_TICKS);
		mCobTargetRow = theTargetZombie->mRow;
	}
}

void Projectile::UpdateCattailLobMotion()
{
	if (mVelZ < 0.0f && mPosZ <= -CATTAIL_SKY_HEIGHT)
	{
		Zombie* aTarget = mBoard->ZombieTryToGet(mTargetZombieID);
		if (aTarget && aTarget->EffectedByDamage(mDamageRangeFlags))
		{
			mCobTargetX = aTarget->ZombieTargetLeadX(CATTAIL_SKY_PHASE_TICKS);
			mCobTargetRow = aTarget->mRow;
		}

		mVelZ = CATTAIL_SKY_SPEED;
		mRotation = -PI / 2.0f;
		mRow = mCobTargetRow;
		mCobTargetX = ClampFloat(mCobTargetX, LAWN_XMIN, LAWN_XMIN + MAX_GRID_SIZE_X * 80 - 1);
		int aCol = mBoard->PixelToGridXKeepOnBoard(mCobTargetX, 0);
		mShadowY = mBoard->GridToPixelY(aCol, mRow) + 40.0f;
		mOnHighGround = mBoard->mGridSquareType[aCol][mRow] == GridSquareType::GRIDSQUARE_HIGH_GROUND;
		mPosX = mCobTargetX - mWidth * 0.5f;
		mPosY = mShadowY - (mWidth + mHeight) * 0.5f;
		mRenderOrder = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PROJECTILE, mRow, 0);
	}

	mPosZ += mVelZ;
	if (mVelZ > 0.0f && mPosZ >= 0.0f)
	{
		int aDamage = mCattailDamageBoosted ? Plant::CATTAIL_BOOSTED_BLAST_DAMAGE : Plant::CATTAIL_BLAST_DAMAGE;
		mBoard->DamageZombiesInTileRadius(mRow, mCobTargetX, Plant::CATTAIL_BLAST_RADIUS, aDamage, mDamageRangeFlags);
		TodParticleSystem* aBlast = mApp->AddTodParticle(mCobTargetX, mShadowY, static_cast<int>(RenderLayer::RENDER_LAYER_TOP), ParticleEffect::PARTICLE_POWIE);
		if (aBlast)
		{
			aBlast->OverrideColor("PowieWord", Color(255, 255, 255, 0));
		}
		mApp->PlayFoley(FoleyType::FOLEY_CHERRYBOMB);
		Die();
	}
}

// GOTY @Patoke: 0x471B41
void Projectile::UpdateLobMotion()
{
	if (mProjectileType == ProjectileType::PROJECTILE_COBBIG && mPosZ < -700.0f)
	{
		mVelZ = 8.0f;
		mRow = mCobTargetRow;
		mPosX = mCobTargetX;
		int aCobTargetCol = mBoard->PixelToGridXKeepOnBoard(mCobTargetX, 0);
		mPosY = mBoard->GridToPixelY(aCobTargetCol, mCobTargetRow);
		mShadowY = mPosY + 67.0f;
		mRotation = -PI / 2;
	}

	mVelZ += mAccZ;
	if (mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_HIGH_GRAVITY)
	{
		mVelZ += mAccZ;
	}
	mPosX += mVelX;
	mPosY += mVelY;
	mPosZ += mVelZ;

	bool isRising = mVelZ < 0.0f;
	if (isRising && (mProjectileType == ProjectileType::PROJECTILE_BASKETBALL || mProjectileType == ProjectileType::PROJECTILE_COBBIG))
	{
		return;
	}
	if (mProjectileAge > 20)
	{
		if (isRising)
		{
			return;
		}

		float aMinCollisionZ = 0.0f;
		if (mProjectileType == ProjectileType::PROJECTILE_BUTTER)
		{
			aMinCollisionZ = -32.0f;
		}
		else if (mProjectileType == ProjectileType::PROJECTILE_BASKETBALL)
		{
			aMinCollisionZ = 60.0f;
		}
		else if (mProjectileType == ProjectileType::PROJECTILE_MELON || mProjectileType == ProjectileType::PROJECTILE_WINTERMELON)
		{
			aMinCollisionZ = -35.0f;
		}
		else if (mProjectileType == ProjectileType::PROJECTILE_CABBAGE ||
			mProjectileType == ProjectileType::PROJECTILE_BIG_CABBAGE || mProjectileType == ProjectileType::PROJECTILE_KERNEL)
		{
			aMinCollisionZ = -30.0f;
		}
		else if (mProjectileType == ProjectileType::PROJECTILE_COBBIG)
		{
			aMinCollisionZ = -60.0f;
		}
		if (mBoard->mPlantRow[mRow] == PlantRowType::PLANTROW_POOL)
		{
			aMinCollisionZ += 40.0f;
		}

		if (mPosZ <= aMinCollisionZ)
		{
			return;
		}
	}

	Plant* aPlant = nullptr;
	Zombie* aZombie = nullptr;
	if (mProjectileType == ProjectileType::PROJECTILE_BASKETBALL || mProjectileType == ProjectileType::PROJECTILE_ZOMBIE_PEA)
	{
		aPlant = FindCollisionTargetPlant();
	}
	else
	{
		aZombie = FindCollisionTarget();
	}

	float aGroundZ = 80.0f;
	if (mProjectileType == ProjectileType::PROJECTILE_COBBIG)
	{
		aGroundZ = -40.0f;
	}
	bool hitGround = mPosZ > aGroundZ;
	if (aZombie == nullptr && aPlant == nullptr && !hitGround)
	{
		return;
	}

	if (aPlant)
	{
		Plant* aUmbrellaPlant = mBoard->FindUmbrellaPlant(aPlant->mPlantCol, aPlant->mRow);
		if (aUmbrellaPlant)
		{
			if (aUmbrellaPlant->mState == PlantState::STATE_UMBRELLA_REFLECTING)
			{
				mApp->PlayFoley(FoleyType::FOLEY_SPLAT);
				int aRenderPosition = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_TOP, 0, 1);
				mApp->AddTodParticle(mPosX + 20.0f, mPosY + 20.0f, aRenderPosition, ParticleEffect::PARTICLE_UMBRELLA_REFLECT);
				Die();
			}
			else if (aUmbrellaPlant->mState != PlantState::STATE_UMBRELLA_TRIGGERED)
			{
				mApp->PlayFoley(FoleyType::FOLEY_UMBRELLA);
				aUmbrellaPlant->DoSpecial();
			}
		}
		else
		{
			aPlant->mPlantHealth -= GetProjectileDef().mDamage;
			aPlant->mEatenFlashCountdown = std::max(aPlant->mEatenFlashCountdown, 25);
			mApp->PlayFoley(FoleyType::FOLEY_SPLAT);
			Die();
		}
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_COBBIG)
	{
		// @Patoke: implemented
		int aBeforeGargantuarCount = mBoard->GetLiveGargantuarCount();
		mBoard->KillAllZombiesInRadius(mRow, mPosX + 80, mPosY + 40, 115, 1, true, mDamageRangeFlags);
		int aAfterGargantuarCount = mBoard->GetLiveGargantuarCount();
		mBoard->mGargantuarsKillsByCornCob += aBeforeGargantuarCount - aAfterGargantuarCount;
		if (mBoard->mGargantuarsKillsByCornCob >= 2)
			ReportAchievement::GiveAchievement(mApp, PopcornParty, true);

		DoImpact(nullptr);
	}
	else
	{
		DoImpact(aZombie);
	}
}

void Projectile::UpdateNormalMotion()
{
	if (mMotionType == ProjectileMotion::MOTION_BACKWARDS)
	{
		mPosX -= 3.33f;
	}
	else if (mMotionType == ProjectileMotion::MOTION_HOMING)
	{
		Zombie* aZombie = mBoard->ZombieTryToGet(mTargetZombieID);
		if (mProjectileType == PROJECTILE_MAGNET_ITEM)
		{
			if (!aZombie || !aZombie->EffectedByDamage(mDamageRangeFlags))
				aZombie = FindMagnetTarget();
			SexyVector2 aMotion = aZombie ? MagnetTargetOffset(*this, *aZombie) : SexyVector2(PEA_FLIGHT_SPEED, 0.0f);
			aMotion *= PEA_FLIGHT_SPEED / std::max(PEA_FLIGHT_SPEED, aMotion.Magnitude());
			mVelX = aMotion.x;
			mVelY = aMotion.y;
		}
		else if (aZombie && aZombie->EffectedByDamage(static_cast<unsigned int>(mDamageRangeFlags)))
		{
			Rect aZombieRect = aZombie->GetZombieRect();
			SexyVector2 aTargetCenter(aZombie->ZombieTargetLeadX(0.0f), aZombieRect.mY + aZombieRect.mHeight / 2);
			SexyVector2 aProjectileCenter(mPosX + mWidth / 2, mPosY + mHeight / 2);
			SexyVector2 aToTarget = (aTargetCenter - aProjectileCenter).Normalize();
			SexyVector2 aMotion(mVelX, mVelY);

			aMotion += aToTarget * (0.001f * mProjectileAge);
			aMotion = aMotion.Normalize();
			aMotion *= 2.0f;

			mVelX = aMotion.x;
			mVelY = aMotion.y;
			mRotation = -atan2(mVelY, mVelX);
		}

		mPosY += mVelY;
		mPosX += mVelX;
		mShadowY += mVelY;
		mRow = mBoard->PixelToGridYKeepOnBoard(mPosX, mPosY);
	}
	else if (mMotionType == ProjectileMotion::MOTION_STAR)
	{
		mPosY += mVelY;
		mPosX += mVelX;
		mShadowY += mVelY;

		if (mVelY != 0.0f)
		{
			mRow = mBoard->PixelToGridYKeepOnBoard(mPosX, mPosY);
		}
	}
	else if (IsGloomSpore())
	{
		// 上喷口出生时就可能在上一行。按当前中心直接换行，水平孢子保持原行。
		const float aPreviousX = mPosX;
		mPosX += mVelX;
		mPosY += mVelY;
		mShadowY += mVelY;
		// 屏幕上的纵向移动不改变离地高度。屋顶坡度才会改变孢子与屋面的距离。
		if (mBoard->StageHasRoof() && mVelX != 0.0f)
			mShadowY += Board::GetRoofSlopeOffset(mPosX + PUFF_CENTER) - Board::GetRoofSlopeOffset(aPreviousX + PUFF_CENTER);
		if (mVelY != 0.0f)
			mRow = mBoard->PixelToGridYKeepOnBoard(mPosX + PUFF_CENTER, mPosY + PUFF_CENTER);
		mX = static_cast<int>(mPosX);
		mY = static_cast<int>(mPosY);
	}
	else if (mMotionType == ProjectileMotion::MOTION_FAN)
	{
		// +Gaga: 双发射手扇形散射的斜线飞行。行号用「高度差」跟随豌豆的高度：
		// 只取这一帧跨过的高度所对应的换行数，出膛口本身高过本行地面也不会让行号一开始就偏到上一行。
		int aOldRow = mBoard->PixelToGridYKeepOnBoard(mPosX, mPosY);
		int aNewRow = mBoard->PixelToGridYKeepOnBoard(mPosX, mPosY + mVelY);

		mPosX += mVelX;
		mPosY += mVelY;
		mShadowY += mVelY;
		mRow = ClampInt(mRow + aNewRow - aOldRow, 0, MAX_GRID_SIZE_Y - 1);
	}
	else if (mMotionType == ProjectileMotion::MOTION_BEE)
	{
		if (mProjectileAge < 60)
		{
			mPosY -= 0.5f;
		}
		mPosX += 3.33f;
	}
	else if (mMotionType == ProjectileMotion::MOTION_FLOAT_OVER)
	{
		if (mVelZ < 0.0f)
		{
			mVelZ += 0.002f;
			mVelZ = std::min(mVelZ, 0.0f);
			mPosY += mVelZ;
			mRotation = 0.3f - 0.7f * mVelZ * PI * 0.25f;
		}
		mPosX += 0.4f;
	}
	else if (mMotionType == ProjectileMotion::MOTION_BEE_BACKWARDS)
	{
		if (mProjectileAge < 60)
		{
			mPosY -= 0.5f;
		}
		mPosX -= 3.33f;
	}
	else if (mMotionType == ProjectileMotion::MOTION_THREEPEATER)
	{
		mPosX += 3.33f;
		mPosY += mVelY;
		mVelY *= 0.97f;
		mShadowY += mVelY;
	}
	else
	{
		mPosX += 3.33f;
	}

	if (mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_HIGH_GRAVITY)
	{
		if (mMotionType == ProjectileMotion::MOTION_FLOAT_OVER)
		{
			mVelZ += 0.004f;
		}
		else
		{
			mVelZ += 0.2f;
		}

		mPosY += mVelZ;
	}

	CheckForCollision();
	if (!mDead)
		CheckForHighGround();
}

void Projectile::UpdateMotion()
{
	if (mAnimTicksPerFrame > 0)
	{
		mAnimCounter = (mAnimCounter + 1) % (mNumFrames * mAnimTicksPerFrame);
		mFrame = mAnimCounter / mAnimTicksPerFrame;
	}

	int aOldRow = mRow;
	float aOldY = mBoard->GetPosYBasedOnRow(mPosX, mRow);
	if (mMotionType == ProjectileMotion::MOTION_LOBBED)
	{
		UpdateLobMotion();
	}
	else if (mMotionType == ProjectileMotion::MOTION_CATTAIL_LOB)
	{
		UpdateCattailLobMotion();
	}
	else
	{
		UpdateNormalMotion();
	}

	float aSlopeHeightChange = 0.0f;
	// 八向孢子已在碰撞前补偿坡度，特殊投掷物自行设置落点高度。
	if (!IsGloomSpore() && mProjectileType != ProjectileType::PROJECTILE_COBBIG && mMotionType != ProjectileMotion::MOTION_CATTAIL_LOB)
	{
		aSlopeHeightChange = mBoard->GetPosYBasedOnRow(mPosX, aOldRow) - aOldY;
	}
	if (mMotionType == ProjectileMotion::MOTION_FLOAT_OVER)
	{
		mPosY += aSlopeHeightChange;
	}
	if (mMotionType == ProjectileMotion::MOTION_LOBBED)
	{
		mPosY += aSlopeHeightChange;
		mPosZ -= aSlopeHeightChange;
	}
	mShadowY += aSlopeHeightChange;
	mX = static_cast<int>(mPosX);
	mY = static_cast<int>(mPosY + mPosZ);
}

void Projectile::PlayImpactSound(Zombie* theZombie)
{
	if (mProjectileType == PROJECTILE_MAGNET_ITEM)
	{
		mApp->PlayFoley(mMagnetItemType == MAGNET_ITEM_JACK_IN_THE_BOX ? FOLEY_EXPLOSION : FOLEY_SHIELD_HIT);
		return;
	}
	bool aPlayHelmSound = true;
	bool aPlaySplatSound = true;
	if (mProjectileType == ProjectileType::PROJECTILE_KERNEL)
	{
		mApp->PlayFoley(FoleyType::FOLEY_KERNEL_SPLAT);
		aPlayHelmSound = false;
		aPlaySplatSound = false;
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_BUTTER)
	{
		mApp->PlayFoley(FoleyType::FOLEY_BUTTER);
		aPlaySplatSound = false;
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL && IsSplashDamage(theZombie))
	{
		mApp->PlayFoley(FoleyType::FOLEY_IGNITE);
		aPlayHelmSound = false;
		aPlaySplatSound = false;
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_MELON || mProjectileType == ProjectileType::PROJECTILE_WINTERMELON)
	{
		mApp->PlayFoley(FoleyType::FOLEY_MELONIMPACT);
		aPlaySplatSound = false;
	}

	if (aPlayHelmSound && theZombie)
	{
		if (theZombie->mHelmType == HELMTYPE_PAIL)
		{
			mApp->PlayFoley(FoleyType::FOLEY_SHIELD_HIT);
			aPlaySplatSound = false;
		}
		else if (theZombie->mHelmType == HELMTYPE_TRAFFIC_CONE || theZombie->mHelmType == HELMTYPE_DIGGER || theZombie->mHelmType == HELMTYPE_FOOTBALL)
		{
			mApp->PlayFoley(FoleyType::FOLEY_PLASTIC_HIT);
		}
	}

	if (aPlaySplatSound)
	{
		mApp->PlayFoley(FoleyType::FOLEY_SPLAT);
	}
}

void Projectile::DoImpact(Zombie* theZombie)
{
	PlayImpactSound(theZombie);

	if (theZombie && mProjectileType == PROJECTILE_MAGNET_ITEM && mMagnetItemType == MAGNET_ITEM_JACK_IN_THE_BOX)
	{
		int aX = mPosX + mWidth / 2;
		int aY = mPosY + mHeight / 2;
		// ApplyBurn handles the box's 1800 ash damage. Do not also deal direct damage.
		mBoard->KillAllZombiesInRadius(theZombie->mRow, aX, aY, JackInTheBoxZombieRadius, 1, true, 127, false);
		mApp->AddTodParticle(aX, aY, Board::MakeRenderOrder(RENDER_LAYER_TOP, 0, 0), PARTICLE_JACKEXPLODE);
		mBoard->ShakeBoard(4, -6);
		Die();
		return;
	}

	if (theZombie && IsCactusSpike())
	{
		auto& aHits = mBoard->mCactusSpikeHits[this];
		bool aWhiteSpike = mProjectileType == ProjectileType::PROJECTILE_CACTUS_SPIKE_WHITE;
		if (aWhiteSpike)
		{
			// 丢弃已经释放的僵尸 ID，保留当前还在场上的所有命中记录。
			std::erase_if(aHits, [&](ZombieID theID) { return mBoard->ZombieTryToGet(theID) == nullptr; });
		}
		ZombieID aZombieID = mBoard->ZombieGetID(theZombie);
		aHits.insert(std::lower_bound(aHits.begin(), aHits.end(), aZombieID), aZombieID);
		theZombie->TakeDamage(GetDamage(), GetDamageFlags(theZombie));
		if (!aWhiteSpike && aHits.size() > CACTUS_SPIKE_PENETRATIONS)
			Die();
		return;
	}

	if (IsSplashDamage(theZombie))
	{
		if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL && theZombie)
		{
			theZombie->RemoveColdEffects();
		}

		DoSplashDamage(theZombie);
	}
	else if (theZombie)
	{
		unsigned int aDamageFlags = GetDamageFlags(theZombie);
		theZombie->TakeDamage(GetDamage(), aDamageFlags);

		// +Gaga: 冻结冰锥命中后有 50% 概率把僵尸冻成冰块（与寒冰菇一致）；
		// 若这一发已把僵尸打死，HitIceTrap 内部会因 CanBeFrozen() 失败而自行空转
		if (mProjectileType == ProjectileType::PROJECTILE_ICE_SPIKE && Sexy::Rand(100) < ICE_SPIKE_FREEZE_CHANCE_PERCENT)
		{
			theZombie->HitIceTrap();
		}
	}

	float aLastPosX = mPosX - mVelX;
	float aLastPosY = mPosY + mPosZ - mVelY - mVelZ;
	ParticleEffect aEffect = ParticleEffect::PARTICLE_NONE;
	float aSplatPosX = mPosX + 12.0f;
	float aSplatPosY = mPosY + 12.0f;
	switch (mProjectileType)
	{
	case ProjectileType::PROJECTILE_MELON:
		mApp->AddTodParticle(aLastPosX + 30.0f, aLastPosY + 30.0f, mRenderOrder + 1, ParticleEffect::PARTICLE_MELONSPLASH);
		break;
	case ProjectileType::PROJECTILE_WINTERMELON:
		mApp->AddTodParticle(aLastPosX + 30.0f, aLastPosY + 30.0f, mRenderOrder + 1, ParticleEffect::PARTICLE_WINTERMELON);
		break;
	case ProjectileType::PROJECTILE_COBBIG:
	{
		int aRenderOrder = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_GROUND, mCobTargetRow, 2);
		mApp->AddTodParticle(mPosX + 80.0f, mPosY + 40.0f, aRenderOrder, ParticleEffect::PARTICLE_BLASTMARK);
		mApp->AddTodParticle(mPosX + 80.0f, mPosY + 40.0f, mRenderOrder + 1, ParticleEffect::PARTICLE_POPCORNSPLASH);
		mApp->PlaySample(SOUND_DOOMSHROOM);
		mBoard->ShakeBoard(3, -4);
		break;
	}
	case ProjectileType::PROJECTILE_PEA:
		aSplatPosX -= 15.0f;
		aEffect = ParticleEffect::PARTICLE_PEA_SPLAT;
		break;
	case ProjectileType::PROJECTILE_SNOWPEA:
	case ProjectileType::PROJECTILE_ICE_SPIKE:
		aSplatPosX -= 15.0f;
		aEffect = ParticleEffect::PARTICLE_SNOWPEA_SPLAT;
		break;
	case ProjectileType::PROJECTILE_FIREBALL:
	{
		if (IsSplashDamage(theZombie))
		{
			Reanimation* aFireReanim = mApp->AddReanimation(mPosX + 38.0f, mPosY - 20.0f, mRenderOrder + 1, ReanimationType::REANIM_JALAPENO_FIRE);
			aFireReanim->mAnimTime = 0.25f;
			aFireReanim->mAnimRate = 24.0f;
			aFireReanim->OverrideScale(0.7f, 0.4f);
			if (mBlueFire)
			{
				TintReanimBlue(aFireReanim);
			}
		}
		break;
	}
	case ProjectileType::PROJECTILE_STAR:
	case ProjectileType::PROJECTILE_BIG_STAR:
		aEffect = ParticleEffect::PARTICLE_STAR_SPLAT;
		break;
	case ProjectileType::PROJECTILE_PUFF:
		if (mMotionType == ProjectileMotion::MOTION_FAN && mApp->mEffectSystem->mParticleHolder->IsOverLoaded())
			break;
		aSplatPosX -= 20.0f;
		aEffect = ParticleEffect::PARTICLE_PUFF_SPLAT;
		break;
	case ProjectileType::PROJECTILE_CABBAGE:
	case ProjectileType::PROJECTILE_BIG_CABBAGE:
		aSplatPosX = aLastPosX - 38.0f;
		aSplatPosY = aLastPosY + 23.0f;
		aEffect = ParticleEffect::PARTICLE_CABBAGE_SPLAT;
		break;
	case ProjectileType::PROJECTILE_BUTTER:
		aSplatPosX = aLastPosX - 20.0f;
		aSplatPosY = aLastPosY + 63.0f;
		aEffect = ParticleEffect::PARTICLE_BUTTER_SPLAT;

		if (theZombie)
		{
			theZombie->ApplyButter();
		}
		break;
	default:
		break;
	}

	if (aEffect != ParticleEffect::PARTICLE_NONE)
	{
		if (theZombie)
		{
			float aPosX = aSplatPosX + 52.0f - theZombie->mX;
			float aPosY = aSplatPosY - theZombie->mY;
			if (theZombie->mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL || theZombie->mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING_IN_POOL)
			{
				aPosY += 60.0f;
			}
			if (mMotionType == ProjectileMotion::MOTION_BACKWARDS)
			{
				aPosX -= 80.0f;
			}
			else if (mPosX > theZombie->mX + 40 && mMotionType != ProjectileMotion::MOTION_LOBBED)
			{
				aPosX -= 60.0f;
			}

			aPosY = ClampFloat(aPosY, 20.0f, 100.0f);
			theZombie->AddAttachedParticle(aPosX, aPosY, aEffect);
		}
		else
		{
			mApp->AddTodParticle(aSplatPosX, aSplatPosY, mRenderOrder + 1, aEffect);
		}
	}

	if (theZombie && mProjectileType == ProjectileType::PROJECTILE_BIG_STAR)
	{
		SpawnStarFragments(mBoard->ZombieGetID(theZombie));
	}
	Die();
}

void Projectile::UpdateElectricStar()
{
	constexpr float aSlowdown = 1.5f;
	constexpr float aRadialSpeed = 2.4f / aSlowdown;
	constexpr float aLightningRadius = 1.5f * 80.0f;

	// Advance by the difference between two points on the expanding spiral.
	const float aPreviousRadius = aRadialSpeed * (mProjectileAge - 1);
	const float aRadius = aPreviousRadius + aRadialSpeed;
	const float aOriginX = mPosX - aPreviousRadius * std::cos(mRotation);
	const float aOriginY = mPosY - aPreviousRadius * std::sin(mRotation);
	mRotation += mRotationSpeed / aSlowdown;
	mPosX = aOriginX + aRadius * std::cos(mRotation);
	mPosY = aOriginY + aRadius * std::sin(mRotation);
	mX = static_cast<int>(mPosX);
	mY = static_cast<int>(mPosY);
	const float aCenterX = mPosX + mWidth * 0.5f;
	const float aCenterY = mPosY + mHeight * 0.5f;
	mRow = mBoard->PixelToGridYKeepOnBoard(aCenterX, aCenterY);
	mRenderOrder = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PROJECTILE, mRow, 0);

	// A spiral can return after crossing an edge. Retire it only once the
	// entire board is inside the expanding circle, including the lightning reach.
	const float aPivotX = aOriginX + mWidth * 0.5f;
	const float aPivotY = aOriginY + mHeight * 0.5f;
	const float aFarX = std::max(aPivotX, WIDE_BOARD_WIDTH - aPivotX);
	const float aFarY = std::max(aPivotY, BOARD_HEIGHT - aPivotY);
	if (aRadius > std::hypot(aFarX, aFarY) + aLightningRadius)
	{
		Die();
		return;
	}

	const bool aPulse = mProjectileAge % ELECTRIC_STAR_LIGHTNING_INTERVAL == 0;
	if (aPulse)
		mBoard->mElectricStarLightningTargets.erase(this);
	const Rect aProjectileRect(mX, mY, mWidth, mHeight);
	int aHitCount = 0;
	Zombie* aZombie = nullptr;
	while (mBoard->IterateZombies(aZombie))
	{
		if (aZombie->IsDeadOrDying() || !aZombie->EffectedByDamage(mDamageRangeFlags))
			continue;

		const Rect aZombieRect = aZombie->GetZombieRect();
		const auto aDamageFlags = GetDamageFlags(aZombie);
		if (aProjectileRect.Intersects(aZombieRect))
			aZombie->TakeDamage(GetDamage(), aDamageFlags);
		if (!aPulse || aHitCount == ELECTRIC_STAR_MAX_TARGETS || aZombie->IsDeadOrDying())
			continue;

		const float aDeltaX = std::clamp(aCenterX, float(aZombieRect.mX), float(aZombieRect.mX + aZombieRect.mWidth)) - aCenterX;
		const float aDeltaY = std::clamp(aCenterY, float(aZombieRect.mY), float(aZombieRect.mY + aZombieRect.mHeight)) - aCenterY;
		if (aDeltaX * aDeltaX + aDeltaY * aDeltaY <= aLightningRadius * aLightningRadius)
		{
			mBoard->mElectricStarLightningTargets[this].push_back(mBoard->ZombieGetID(aZombie));
			++aHitCount;
			aZombie->TakeDamage(GetDamage(), aDamageFlags);
		}
	}
}

void Projectile::DrawElectricStar(Graphics* g)
{
	Image* aImage = FilterEffectGetImage(IMAGE_PROJECTILE_STAR, FILTER_EFFECT_WHITE);
	const int aWidth = aImage->GetCelWidth();
	const int aHeight = aImage->GetCelHeight();
	SexyTransform2D aTransform;
	TodScaleRotateTransformMatrix(aTransform, mPosX + aWidth * 0.5f + mBoard->mX,
		mPosY + aHeight * 0.5f + mBoard->mY, mRotation, 1.0f, 1.0f);
	TodBltMatrix(g, aImage, aTransform, g->mClipRect, Color(172, 235, 255),
		g->mDrawMode, Rect(0, 0, aWidth, aHeight));

	if (mProjectileAge % ELECTRIC_STAR_LIGHTNING_INTERVAL >= 6)
		return;
	auto aTargets = mBoard->mElectricStarLightningTargets.find(this);
	if (aTargets == mBoard->mElectricStarLightningTargets.end())
		return;

	Graphics aLightningGraphics(*g);
	aLightningGraphics.SetColor(Color(114, 222, 255));
	const int aStartX = mWidth / 2;
	const int aStartY = mHeight / 2;
	for (ZombieID aTarget : aTargets->second)
	{
		Zombie* aZombie = mBoard->ZombieTryToGet(aTarget);
		if (!aZombie || aZombie->mDead)
			continue;
		const Rect aRect = aZombie->GetZombieRect();
		const int aEndX = std::clamp(mX + aStartX, aRect.mX, aRect.mX + aRect.mWidth) - mX;
		const int aEndY = std::clamp(mY + aStartY, aRect.mY, aRect.mY + aRect.mHeight) - mY;
		const int aMidX = (aStartX + aEndX) / 2 + (aEndY - aStartY) / 9;
		const int aMidY = (aStartY + aEndY) / 2 - (aEndX - aStartX) / 9;
		aLightningGraphics.DrawLineAA(aStartX, aStartY, aMidX, aMidY);
		aLightningGraphics.DrawLineAA(aMidX, aMidY, aEndX, aEndY);
	}
}

void Projectile::Update()
{
	mProjectileAge++;
	if (mApp->mGameScene != GameScenes::SCENE_PLAYING && !mBoard->mCutScene->ShouldRunUpsellBoard())
		return;
	if (mProjectileType == PROJECTILE_ELECTRIC_STAR)
	{
		UpdateElectricStar();
		return;
	}

	int aTime = 20;
	if (mProjectileType == ProjectileType::PROJECTILE_PEA || 
		mProjectileType == ProjectileType::PROJECTILE_SNOWPEA || 
		mProjectileType == ProjectileType::PROJECTILE_ICE_SPIKE || 
		mProjectileType == ProjectileType::PROJECTILE_CABBAGE ||
		mProjectileType == ProjectileType::PROJECTILE_BIG_CABBAGE ||
		mProjectileType == ProjectileType::PROJECTILE_MELON || 
		mProjectileType == ProjectileType::PROJECTILE_WINTERMELON || 
		mProjectileType == ProjectileType::PROJECTILE_KERNEL || 
		mProjectileType == ProjectileType::PROJECTILE_BUTTER || 
		mProjectileType == ProjectileType::PROJECTILE_COBBIG || 
		mProjectileType == ProjectileType::PROJECTILE_ZOMBIE_PEA || 
		mProjectileType == ProjectileType::PROJECTILE_SPIKE || IsCactusSpike())
	{
		aTime = 0;
	}
	if (mProjectileAge > aTime)
	{
		mRenderOrder = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PROJECTILE, mRow, 0);
	}

	if (mClickBackoffCounter > 0)
	{
		mClickBackoffCounter--;
	}
	mRotation += mRotationSpeed;

	UpdateMotion();
	AttachmentUpdateAndMove(mAttachmentID, mPosX, mPosY + mPosZ);
}

void Projectile::Draw(Graphics* g)
{
	if (mProjectileType == PROJECTILE_ELECTRIC_STAR)
	{
		DrawElectricStar(g);
		return;
	}
	const ProjectileDefinition& aProjectileDef = GetProjectileDef();

	if (mProjectileType == PROJECTILE_MAGNET_ITEM)
	{
		int aCol;
		Image* aMetal = MagnetItem::GetImage(static_cast<MagnetItemType>(mMagnetItemType), aCol);
		if (!aMetal)
			return;
		int aWidth = aMetal->GetCelWidth();
		int aHeight = aMetal->GetCelHeight();
		float aScale = std::min(0.8f, 54.0f / std::max(aWidth, aHeight));
		SexyTransform2D aTransform;
		TodScaleRotateTransformMatrix(aTransform, mPosX + mWidth / 2 + mBoard->mX, mPosY + mHeight / 2 + mBoard->mY,
			mRotation, aScale, aScale);
		TodBltMatrix(g, aMetal, aTransform, g->mClipRect, Color::White, g->mDrawMode, Rect(aCol * aWidth, 0, aWidth, aHeight));
		return;
	}

	Image* aImage = nullptr;
	float aScale = 1.0f;
	switch (mProjectileType)
	{
	case ProjectileType::PROJECTILE_COBBIG:
		aImage = IMAGE_REANIM_COBCANNON_COB;
		aScale = 0.9f;
		break;
	case ProjectileType::PROJECTILE_PEA:
	case ProjectileType::PROJECTILE_ZOMBIE_PEA:
		aImage = IMAGE_PROJECTILEPEA;
		break;
	case ProjectileType::PROJECTILE_SNOWPEA:
		aImage = IMAGE_PROJECTILESNOWPEA;
		break;
	case ProjectileType::PROJECTILE_ICE_SPIKE:
		aImage = IMAGE_PROJECTILE_ICE_SPIKE;
		break;
	case ProjectileType::PROJECTILE_FIREBALL:
		aImage = nullptr;
		break;
	case ProjectileType::PROJECTILE_SPIKE:
	case ProjectileType::PROJECTILE_CACTUS_SPIKE:
		aImage = IMAGE_PROJECTILECACTUS;
		break;
	case ProjectileType::PROJECTILE_CACTUS_SPIKE_WHITE:
		aImage = IMAGE_PROJECTILE_CACTUS_WHITE;
		break;
	case ProjectileType::PROJECTILE_STAR:
		aImage = IMAGE_PROJECTILE_STAR;
		break;
	case ProjectileType::PROJECTILE_BIG_STAR:
		aImage = IMAGE_PROJECTILE_STAR;
		aScale = BIG_STAR_SCALE;
		break;
	case ProjectileType::PROJECTILE_PUFF:
		aImage = IMAGE_PUFFSHROOM_PUFF1;
		aScale = TodAnimateCurveFloat(0, 30, mProjectileAge, 0.3f, 1.0f, TodCurves::CURVE_LINEAR);
		break;
	case ProjectileType::PROJECTILE_BASKETBALL:
		aImage = IMAGE_REANIM_ZOMBIE_CATAPULT_BASKETBALL;
		aScale = 1.1f;
		break;
	case ProjectileType::PROJECTILE_CABBAGE:
	case ProjectileType::PROJECTILE_BIG_CABBAGE:
		aImage = IMAGE_REANIM_CABBAGEPULT_CABBAGE;
		aScale = mProjectileType == ProjectileType::PROJECTILE_BIG_CABBAGE ? BIG_CABBAGE_SCALE : 1.0f;
		break;
	case ProjectileType::PROJECTILE_KERNEL:
		aImage = IMAGE_REANIM_CORNPULT_KERNAL;
		aScale = 0.95f;
		break;
	case ProjectileType::PROJECTILE_BUTTER:
		aImage = IMAGE_REANIM_CORNPULT_BUTTER;
		aScale = 0.8f;
		break;
	case ProjectileType::PROJECTILE_MELON:
		aImage = mMelonDamageBoosted ? IMAGE_REANIM_MELONPULT_SLICE : IMAGE_REANIM_MELONPULT_MELON;
		aScale = 1.0f;
		break;
	case ProjectileType::PROJECTILE_WINTERMELON:
		aImage = mMelonDamageBoosted ? IMAGE_REANIM_WINTERMELON_SLICE : IMAGE_REANIM_WINTERMELON_PROJECTILE;
		aScale = 1.0f;
		break;
	default:
		TOD_ASSERT(false);
		break;
	}

	bool aMirror = false;
	if (mMotionType == ProjectileMotion::MOTION_BEE_BACKWARDS)
	{
		aMirror = true;
	}

	if (aImage)
	{
		TOD_ASSERT(aProjectileDef.mImageRow < aImage->mNumRows);
		TOD_ASSERT(mFrame < aImage->mNumCols);

		int aCelWidth = aImage->GetCelWidth();
		int aCelHeight = aImage->GetCelHeight();
		Rect aSrcRect(aCelWidth * mFrame, aCelHeight * aProjectileDef.mImageRow, aCelWidth, aCelHeight);
		if (FloatApproxEqual(mRotation, 0.0f) && FloatApproxEqual(aScale, 1.0f))
		{
			Rect aDestRect(0, 0, aCelWidth, aCelHeight);
			g->DrawImageMirror(aImage, aDestRect, aSrcRect, aMirror);
		}
		else
		{
			float aOffsetX = mPosX + aCelWidth * 0.5f;
			float aOffsetY = mPosZ + mPosY + aCelHeight * 0.5f;
			SexyTransform2D aTransform;
			TodScaleRotateTransformMatrix(aTransform, aOffsetX + mBoard->mX, aOffsetY + mBoard->mY, mRotation, aScale, aScale);
			TodBltMatrix(g, aImage, aTransform, g->mClipRect, Color::White, g->mDrawMode, aSrcRect);
		}
	}

	if (mAttachmentID != AttachmentID::ATTACHMENTID_NULL)
	{
		Graphics theParticleGraphics(*g);
		MakeParentGraphicsFrame(&theParticleGraphics);
		AttachmentDraw(mAttachmentID, &theParticleGraphics, false);
	}
}

void Projectile::DrawShadow(Graphics* g)
{
	if (mProjectileType == PROJECTILE_ELECTRIC_STAR)
		return;
	int aCelCol = 0;
	float aScale = 1.0f;
	float aStretch = 1.0f;
	float aOffsetX = mPosX - mX;
	float aOffsetY = mPosY - mY;

	int aGridX = mBoard->PixelToGridXKeepOnBoard(mX, mY);
	bool isHighGround = false;
	if (mBoard->mGridSquareType[aGridX][mRow] == GridSquareType::GRIDSQUARE_HIGH_GROUND)
	{
		isHighGround = true;
	}
	if (mOnHighGround && !isHighGround)
	{
		aOffsetY += HIGH_GROUND_HEIGHT;
	}
	else if (!mOnHighGround && isHighGround)
	{
		aOffsetY -= HIGH_GROUND_HEIGHT;
	}

	if (mBoard->StageIsNight())
	{
		aCelCol = 1;
	}

	switch (mProjectileType)
	{
	case ProjectileType::PROJECTILE_PEA:
	case ProjectileType::PROJECTILE_ZOMBIE_PEA:
		aOffsetX += 3.0f;
		break;

	case ProjectileType::PROJECTILE_SNOWPEA:
	case ProjectileType::PROJECTILE_ICE_SPIKE:
		aOffsetX += -1.0f;
		aScale = 1.3f;
		break;

	case ProjectileType::PROJECTILE_STAR:
	case ProjectileType::PROJECTILE_BIG_STAR:
		aOffsetX += 7.0f;
		break;

	case ProjectileType::PROJECTILE_CABBAGE:
	case ProjectileType::PROJECTILE_BIG_CABBAGE:
	case ProjectileType::PROJECTILE_KERNEL:
	case ProjectileType::PROJECTILE_BUTTER:
	case ProjectileType::PROJECTILE_MELON:
	case ProjectileType::PROJECTILE_WINTERMELON:
		aOffsetX += 3.0f;
		aOffsetY += 10.0f;
		aScale = 1.6f;
		break;

	case ProjectileType::PROJECTILE_PUFF:
		return;
		
	case ProjectileType::PROJECTILE_COBBIG:
		aScale = 1.0f;
		aStretch = 3.0f;
		aOffsetX += 57.0f;
		break;

	case ProjectileType::PROJECTILE_FIREBALL:
		aScale = 1.4f;
		break;
	default:
		break;
	}

	if (mMotionType == ProjectileMotion::MOTION_LOBBED || mMotionType == ProjectileMotion::MOTION_CATTAIL_LOB)
	{
		float aHeight = ClampFloat(-mPosZ, 0.0f, 200.0f);
		aScale *= 200.0f / (aHeight + 200.0f);
	}

	if (mProjectileType == ProjectileType::PROJECTILE_BIG_CABBAGE)
	{
		// TodDrawImageCelScaledF scales from the top left. Keep the shadow centered.
		float aHalfGrowth = 0.5f * aScale * (BIG_CABBAGE_SCALE - 1.0f);
		aOffsetX -= IMAGE_PEA_SHADOWS->GetCelWidth() * aHalfGrowth;
		aOffsetY -= IMAGE_PEA_SHADOWS->GetCelHeight() * aHalfGrowth;
		aScale *= BIG_CABBAGE_SCALE;
	}
	TodDrawImageCelScaledF(g, IMAGE_PEA_SHADOWS, aOffsetX, (mShadowY - mPosY + aOffsetY), aCelCol, 0, aScale * aStretch, aScale);
}

void Projectile::Die()
{
	mDead = true;

	if (mProjectileType == ProjectileType::PROJECTILE_PUFF || mProjectileType == ProjectileType::PROJECTILE_SNOWPEA || mProjectileType == ProjectileType::PROJECTILE_ICE_SPIKE)
	{
		AttachmentCrossFade(mAttachmentID, "FadeOut");
		AttachmentDetach(mAttachmentID);
	}
	else
	{
		AttachmentDie(mAttachmentID);
	}
}

Rect Projectile::GetProjectileRect()
{
	if (mProjectileType == ProjectileType::PROJECTILE_PEA || 
		mProjectileType == ProjectileType::PROJECTILE_SNOWPEA ||
		mProjectileType == ProjectileType::PROJECTILE_ICE_SPIKE ||
		mProjectileType == ProjectileType::PROJECTILE_ZOMBIE_PEA)
	{
		return Rect(mX - 15, mY, mWidth + 15, mHeight);
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_COBBIG)
	{
		return Rect(mX + mWidth / 2 - 115, mY + mHeight / 2 - 115, 230, 230);
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_BIG_STAR)
	{
		int aWidth = mWidth * BIG_STAR_SCALE;
		int aHeight = mHeight * BIG_STAR_SCALE;
		return Rect(mX + (mWidth - aWidth) / 2, mY + (mHeight - aHeight) / 2, aWidth, aHeight);
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_MELON || mProjectileType == ProjectileType::PROJECTILE_WINTERMELON)
	{
		return Rect(mX + 20, mY, 60, mHeight);
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_FIREBALL)
	{
		return Rect(mX, mY, mWidth - 10, mHeight);
	}
	else if (mProjectileType == ProjectileType::PROJECTILE_SPIKE || IsCactusSpike())
	{
		return Rect(mX - 25, mY, mWidth + 25, mHeight);
	}
	else
	{
		return Rect(mX, mY, mWidth, mHeight);
	}
}

void Projectile::AttachFirePeaReanim()
{
	float aOffsetX = -25.0f;
	float aOffsetY = -25.0f;
	Reanimation* aFirePeaReanim = mApp->AddReanimation(0.0f, 0.0f, 0, ReanimationType::REANIM_FIRE_PEA);
	if (mMotionType == ProjectileMotion::MOTION_BACKWARDS)
	{
		aFirePeaReanim->OverrideScale(-1.0f, 1.0f);
		aOffsetX += 80.0f;
	}

	aFirePeaReanim->SetPosition(mPosX + aOffsetX, mPosY + aOffsetY);
	aFirePeaReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
	aFirePeaReanim->mAnimRate = RandRangeFloat(50.0f, 80.0f);
	if (mBlueFire)
	{
		TintReanimBlue(aFirePeaReanim);
	}
	AttachReanim(mAttachmentID, aFirePeaReanim, aOffsetX, aOffsetY);
}

void Projectile::ConvertToFireball(int theGridX)
{
	if (mHitTorchwoodGridX == theGridX)
		return;

	mProjectileType = ProjectileType::PROJECTILE_FIREBALL;
	mHitTorchwoodGridX = theGridX;
	// +Gaga: 火炬树桩点燃的火豌豆有 10% 概率变异成蓝火豌豆
	mBlueFire = Sexy::Rand(100) < BLUE_FIRE_CHANCE_PERCENT;
	mApp->PlayFoley(FoleyType::FOLEY_FIREPEA);
	AttachFirePeaReanim();
}

void Projectile::IgniteToFireball()
{
	// +Gaga: 被火焰（火爆辣椒的火浪）点燃的普通豌豆、冰豌豆、冻结冰锥都直接变成火豌豆。
	// 与经过火炬树桩不同的是：这里不看格子，也不播点燃音效——一整排豌豆同时被点燃时会糊成一片
	if (mProjectileType != ProjectileType::PROJECTILE_PEA &&
		mProjectileType != ProjectileType::PROJECTILE_SNOWPEA &&
		mProjectileType != ProjectileType::PROJECTILE_ICE_SPIKE)
	{
		return;
	}

	// 冰豌豆与冻结冰锥身上挂着雪花拖尾，先清掉，否则变成火豌豆后身后还会一路冒雪
	if (mProjectileType == ProjectileType::PROJECTILE_SNOWPEA || mProjectileType == ProjectileType::PROJECTILE_ICE_SPIKE)
	{
		AttachmentDie(mAttachmentID);
	}

	mProjectileType = ProjectileType::PROJECTILE_FIREBALL;
	AttachFirePeaReanim();
}

void Projectile::ConvertToPea(int theGridX)
{
	if (mHitTorchwoodGridX == theGridX)
		return;

	AttachmentDie(mAttachmentID);
	mProjectileType = ProjectileType::PROJECTILE_PEA;
	mHitTorchwoodGridX = theGridX;
	mApp->PlayFoley(FoleyType::FOLEY_THROW);
}

ProjectileDefinition& Projectile::GetProjectileDef()
{
	ProjectileDefinition& aProjectileDef = gProjectileDefinition[mProjectileType];
	TOD_ASSERT(aProjectileDef.mProjectileType == mProjectileType);

	return aProjectileDef;
}

int Projectile::GetDamage()
{
	if (mProjectileType == PROJECTILE_MAGNET_ITEM)
		return mMagnetDamage;

	// +Gaga: 蓝火豌豆使用独立的 80 点伤害，其余弹丸仍按弹丸表取值
	if (mBlueFire)
	{
		return BLUE_FIRE_DAMAGE;
	}

	if (mMelonDamageBoosted &&
		(mProjectileType == ProjectileType::PROJECTILE_MELON || mProjectileType == ProjectileType::PROJECTILE_WINTERMELON))
	{
		return GetProjectileDef().mDamage * 2;
	}

	return GetProjectileDef().mDamage;
}
