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

#ifndef __ZOMBIE_H__
#define __ZOMBIE_H__

#include <cstdint>
#include "GameObject.h"
#include "../GameConstants.h"

#define MAX_ZOMBIE_FOLLOWERS 4
#define NUM_BOBSLED_FOLLOWERS 3
#define NUM_BACKUP_DANCERS 4
#define NUM_BOSS_BUNGEES 3

constexpr const int ZOMBIE_START_RANDOM_OFFSET = 40;
constexpr const int BUNGEE_ZOMBIE_HEIGHT = 3000;
constexpr const int RENDER_GROUP_SHIELD = 1;
constexpr const int RENDER_GROUP_ARMS = 2;
constexpr const int RENDER_GROUP_OVER_SHIELD = 3;
constexpr const int RENDER_GROUP_BOSS_BACK_LEG = 4;
constexpr const int RENDER_GROUP_BOSS_FRONT_LEG = 5;
constexpr const int RENDER_GROUP_BOSS_BACK_ARM = 6;
constexpr const int RENDER_GROUP_BOSS_FIREBALL_ADDITIVE = 7;
constexpr const int RENDER_GROUP_BOSS_FIREBALL_TOP = 8;
constexpr const int ZOMBIE_LIMP_SPEED_FACTOR = 2;
constexpr const int POGO_BOUNCE_TIME = 80;
constexpr const int DOLPHIN_JUMP_TIME = 120;
constexpr const int JackInTheBoxZombieRadius = 115;
constexpr const int JackInTheBoxPlantRadius = 90;
constexpr const int BOBSLED_CRASH_TIME = 150;
constexpr const int ZOMBIE_BACKUP_DANCER_RISE_HEIGHT = -200;
constexpr const int BOSS_FLASH_HEALTH_FRACTION = 10;
constexpr const int TICKS_BETWEEN_EATS = 4;
constexpr const int DAMAGE_PER_EAT = TICKS_BETWEEN_EATS;
constexpr const float THOWN_ZOMBIE_GRAVITY = 0.05f;
constexpr const float CHILLED_SPEED_FACTOR = 0.4f;
constexpr const float POISON_PEA_SLOW_FACTOR = 0.5f;
constexpr const int POISON_PEA_DURATION_TICKS = 500;
constexpr const int POISON_PEA_PULSE_TICKS = 100;
constexpr const int POISON_PEA_DAMAGE_PER_STACK = 50;
constexpr const int POISON_PEA_MAX_STACKS = 5;
constexpr const float CLIP_HEIGHT_LIMIT = -100.0f;
constexpr const float CLIP_HEIGHT_OFF = -200.0f;
const Color ZOMBIE_MINDCONTROLLED_COLOR = Color(128, 0, 192, 255);

enum ZombieAttackType : int32_t
{
    ATTACKTYPE_CHEW,
    ATTACKTYPE_DRIVE_OVER,
    ATTACKTYPE_VAULT,
    ATTACKTYPE_LADDER
};

enum ZombieParts : int32_t
{
    PART_BODY,
    PART_HEAD,
    PART_HEAD_EATING,
    PART_TONGUE,
    PART_ARM,
    PART_HAIR,
    PART_HEAD_YUCKY,
    PART_ARM_PICKAXE,
    PART_ARM_POLEVAULT,
    PART_ARM_LEASH,
    PART_ARM_FLAG,
    PART_POGO,
    PART_DIGGER
};

class ZombieDrawPosition
{
public:
    int                             mHeadX;
    int                             mHeadY;
    int                             mArmY;
    float                           mBodyY;
    float                           mImageOffsetX;
    float                           mImageOffsetY;
    float                           mClipHeight;
};

class Plant;
class Reanimation;
class TodParticleSystem;
class Zombie : public GameObject
{
public:
    enum
    {
        ZOMBIE_WAVE_DEBUG = -1,
        ZOMBIE_WAVE_CUTSCENE = -2,
        ZOMBIE_WAVE_UI = -3,
        ZOMBIE_WAVE_WINNER = -4
    };

public:
	ZombieType			            mZombieType;
	ZombiePhase			            mZombiePhase;
	float				            mPosX;
	float				            mPosY;
	float				            mVelX;
    int32_t                         mAnimCounter;
    int32_t                         mGroanCounter;
    int32_t                         mAnimTicksPerFrame;
    int32_t                         mAnimFrames;
    int32_t                         mFrame;
    int32_t                         mPrevFrame;
    bool                            mVariant;
    bool                            mIsEating;
    int32_t                         mJustGotShotCounter;
    int32_t                         mShieldJustGotShotCounter;
    int32_t                         mShieldRecoilCounter;
    int32_t                         mZombieAge;
    ZombieHeight                    mZombieHeight;
    int32_t                         mPhaseCounter;
    int32_t                         mGatlingScatterCountdown;
    int32_t                         mGatlingScatterChance;
    int32_t                         mFromWave;
    bool                            mDroppedLoot;
    bool                            mDroppedSun;
    int32_t                         mZombieFade;
    bool                            mFlatTires;
    int32_t                         mUseLadderCol;
    int32_t                         mTargetCol;
    float                           mAltitude;
    bool                            mHitUmbrella;
    Rect                            mZombieRect;
    Rect                            mZombieAttackRect;
    int32_t                         mChilledCounter;
    int32_t                         mButteredCounter;
    int32_t                         mIceTrapCounter;
    // 火豌豆易伤（紫火豌豆命中）：> 0 时该僵尸受到的**任何**伤害 +FIRE_PEA_VULN_PERCENT%，
    // 并且整体染红；每帧自减，归零即恢复原样。重复命中只刷新为满 FIRE_PEA_VULN_TICKS（不叠加）。
    int32_t                         mFireVulnCounter;
    bool                            mMindControlled;
    // 火炬树桩召唤出来的魅惑僵尸（只记录来源）。
    // 它原本的用途是"死亡时不释放樱桃炸弹爆炸"——那条特性已按需求删除，
    // 但字段本身必须保留：`.v4` 的僵尸 tail 是按顺序逐字段读写的，删掉中间这一段会让
    // 后面的字段（如 mFireVulnCounter）在旧存档里错位。
    bool                            mTorchwoodSummoned;
    bool                            mBlowingAway;
    bool                            mHasHead;
    bool                            mHasArm;
    bool                            mHasObject;
    bool                            mInPool;
    bool                            mOnHighGround;
    bool                            mYuckyFace;
    int32_t                         mYuckyFaceCounter;
    HelmType                        mHelmType;
    int32_t                         mBodyHealth;
    int32_t                         mBodyMaxHealth;
    int32_t                         mHelmHealth;
    int32_t                         mHelmMaxHealth;
    ShieldType                      mShieldType;
    int32_t                         mShieldHealth;
    int32_t                         mShieldMaxHealth;
    int32_t                         mFlyingHealth;
    int32_t                         mFlyingMaxHealth;
    bool                            mDead;
    ZombieID                        mRelatedZombieID;
    ZombieID                        mFollowerZombieID[MAX_ZOMBIE_FOLLOWERS];
    bool                            mPlayingSong;
    int32_t                         mParticleOffsetX;
    int32_t                         mParticleOffsetY;
    AttachmentID                    mAttachmentID;
    int32_t                         mSummonCounter;
    ReanimationID                   mBodyReanimID;
    float                           mScaleZombie;
    float                           mVelZ;
    float                           mOriginalAnimRate;
    PlantID                         mTargetPlantID;
    int32_t                         mBossMode;
    int32_t                         mTargetRow;
    int32_t                         mBossBungeeCounter;
    int32_t                         mBossStompCounter;
    int32_t                         mBossHeadCounter;
    ReanimationID                   mBossFireBallReanimID;
    ReanimationID                   mSpecialHeadReanimID;
    int32_t                         mFireballRow;
    bool                            mIsFireBall;
    ReanimationID                   mMoweredReanimID;
    int32_t                         mLastPortalX;
    int32_t                         mConheadPatrolState;   // 路障射手僵尸：0=向左(朝第2列) 1=向右(朝第8列)
    int32_t                         mPoisonPeaStacks;
    int32_t                         mPoisonPeaTicks;
    int32_t                         mPoisonPeaPulseTicks;
    int32_t                         mLotusStunTicks;
    int32_t                         mBonkFloatTicks = 0;
    int32_t                         mBloomerangSpinTicks = 0;
    int32_t                         mPepperBurnTicks = 0;
    int32_t                         mPepperBurnPulseTicks = 0;
    AttachmentID                    mPepperBurnAttachmentID = AttachmentID::ATTACHMENTID_NULL;
    int32_t                         mLightningReedStunTicks = 0;
    int32_t                         mLightningReedChainTicks = 0;
    ZombieID                        mLightningReedMembers[3] = { ZombieID::ZOMBIEID_NULL, ZombieID::ZOMBIEID_NULL, ZombieID::ZOMBIEID_NULL };
    ReanimationID                   mLightningReedChainReanimID = ReanimationID::REANIMATIONID_NULL;

public:
    Zombie();
    ~Zombie();

    void                            ZombieInitialize(int theRow, ZombieType theType, bool theVariant, Zombie* theParentZombie, int theFromWave, bool theConeHelm = false, bool theBalloonPeaHead = false);
    void                            Animate();
    void                            CheckIfPreyCaught();
    void                            EatZombie(Zombie* theZombie);
    void                            EatPlant(Plant* thePlant);
    void                            Update();
    void                            DieNoLoot();
    /*inline*/ void                 DieWithLoot();
    void                            Draw(Graphics* g);
//  void                            DrawZombie(Graphics* g, const ZombieDrawPosition& theDrawPos);
//  void                            DrawZombieWithParts(Graphics* g, const ZombieDrawPosition& theDrawPos);
    void                            DrawZombiePart(Graphics* g, Image* theImage, int theFrame, int theRow, const ZombieDrawPosition& theDrawPos);
    void                            DrawBungeeCord(Graphics* g, int theOffsetX);
    bool                            CanReceiveLightningReedControl();
    void                            ApplyLightningReedStun();
    void                            ClearLightningReedChain(bool theWholeGroup);
    void                            ValidateLightningReedChain();
    void                            UpdateLightningReed();
    static void                     DrawLightningReedChains(Board* theBoard, Graphics* g);
    void                            TakeDamage(int theDamage, unsigned int theDamageFlags);
    /*inline*/ void                 Heal(int theAmount);
    /*inline*/ void                 SetRow(int theRow);
    void                            KnockBack(float theAmount);
    float                           GetPosYBasedOnRow(int theRow);
    void                            ApplyChill(bool theIsIceTrap);
    // 紫火豌豆命中：把"受到的伤害 +40%"的易伤计时刷新为满 FIRE_PEA_VULN_TICKS（4 秒）。
    void                            ApplyFireVulnerability();
    void                            UpdateZombieBungee();
    void                            BungeeLanding();
    bool                            EffectedByDamage(unsigned int theDamageRangeFlags);
    void                            PickRandomSpeed();
    void                            UpdateZombiePolevaulter();
    void                            UpdateZombieDolphinRider();
    void                            PickBungeeZombieTarget(int theColumn);
    int                             CountBungeesTargetingSunFlowers();
    Plant*                          FindPlantTarget(ZombieAttackType theAttackType);
    void                            CheckSquish(ZombieAttackType theAttackType);
    void                            RiseFromGrave(int theCol, int theRow);
    void                            UpdateZombieRiseFromGrave();
    void                            UpdateDamageStates(unsigned int theDamageFlags);
    void                            UpdateZombiePool();
    void                            CheckForPool();
    void                            GetDrawPos(ZombieDrawPosition& theDrawPos);
    void                            UpdateZombieHighGround();
    void                            CheckForHighGround();
    bool                            IsOnHighGround();
    void                            DropLoot();
    bool                            TrySpawnLevelAward();
    /*inline*/ void                 StartZombieSound();
    void                            StopZombieSound();
    void                            UpdateZombieJackInTheBox();
    void                            RevertToJackInTheBox();
    void                            DrawZombieHead(Graphics* g, const ZombieDrawPosition& theDrawPos, int theFrame);
    void                            UpdateZombiePosition();
    Rect                            GetZombieRect();
    Rect                            GetZombieAttackRect();
    void                            UpdateZombieWalking();
    void                            UpdateZombieBobsled();
    void                            BobsledCrash();
    Plant*                          IsStandingOnSpikeweed();
    void                            CheckForZombieStep();
    void                            CountExpectedMowers() { ; }
    /*inline*/ void                 OverrideParticleColor(TodParticleSystem* aParticle);
    /*inline*/ void                 OverrideParticleScale(TodParticleSystem* aParticle);
    void                            PoolSplash(bool theInToPoolSound);
    void                            UpdateZombieFlyer();
    void                            UpdateZombiePogo();
    void                            UpdateZombieNewspaper();
    void                            LandFlyer(unsigned int theDamageFlags);
    void                            UpdateZombieDigger();
    bool                            IsWalkingBackwards();
    TodParticleSystem*              AddAttachedParticle(int thePosX, int thePosY, ParticleEffect theEffect);
    void                            PogoBreak(unsigned int theDamageFlags);
    void                            UpdateZombieFalling();
    void                            UpdateZombieDancer();
    ZombieID                        SummonBackupDancer(int theRow, int thePosX);
    void                            SummonBackupDancers();
    int                             GetDancerFrame();
    void                            BungeeStealTarget();
    void                            BungeeLiftTarget();
    void                            UpdateYuckyFace();
    void                            DrawIceTrap(Graphics* g, const ZombieDrawPosition& theDrawPos, bool theFront);
    void                            HitIceTrap();
    int                             GetHelmDamageIndex();
    int                             GetShieldDamageIndex();
    void                            DrawReanim(Graphics* g, const ZombieDrawPosition& theDrawPos, int theBaseRenderGroup);
    void                            UpdatePlaying();
    bool                            NeedsMoreBackupDancers();
    void                            ConvertToNormalZombie();
    void                            UpdateDancerWalking() { ; }
    void                            StartEating();
    void                            StopEating();
    void                            UpdateAnimSpeed();
    /*inline*/ void                 ReanimShowPrefix(const char* theTrackPrefix, int theRenderGroup);
    void                            PlayDeathAnim(unsigned int theDamageFlags);
    void                            UpdateDeath();
    void                            DrawShadow(Graphics* g);
    bool                            HasShadow();
    Reanimation*                    LoadReanim(ReanimationType theReanimationType);
    /*inline*/ int                  TakeFlyingDamage(int theDamage, unsigned int theDamageFlags);
    int                             TakeShieldDamage(int theDamage, unsigned int theDamageFlags);
    int                             TakeHelmDamage(int theDamage, unsigned int theDamageFlags);
    void                            TakeBodyDamage(int theDamage, unsigned int theDamageFlags);
    void                            ApplyPoisonPea();
    void                            UpdatePoisonPea();
    void                            ApplyPepperBurn();
    void                            UpdatePepperBurn();
    void                            AttachShield();
    void                            DetachShield();
    void                            UpdateReanim();
    void                            GetTrackPosition(const char* theTrackName, float& thePosX, float& thePosY);
    void                            LoadPlainZombieReanim();
    void                            ShowDoorArms(bool theShow);
    /*inline*/ void                 ReanimShowTrack(const char* theTrackName, int theRenderGroup);
    /*inline*/ void                 PlayZombieAppearSound();
    void                            StartMindControlled();
    // 魅惑上身（药效、粒子、速度与动画节奏）：魅惑菇被啃食时与魅惑大喷菇的烟雾命中时共用同一套流程。
    // 免疫魅惑的类型（BOSS 路障射手僵尸）在 StartMindControlled() 里直接返回，这里不会产生任何效果。
    void                            ApplyCharmedByPlant();
    // 对"敌对阵营"的僵尸造成范围伤害：自己未被魅惑就打**被魅惑**的僵尸，自己被魅惑就打**未被魅惑**的僵尸。
    // 判定矩形 = GetZombieAttackRect()（跟着朝向翻转，所以被魅惑的僵尸打的是它面朝的那一侧）。
    // 用途：巨人/红眼巨人的砸击（GARGANTUAR_ZOMBIE_SMASH_DAMAGE）与冰车的碾压
    // （ZAMBONI_ZOMBIE_GRIND_DAMAGE，每游戏刻一次）。
    void                            DamageOpposingZombiesInAttackRect(int theDamage);
    bool                            IsFlying();
    void                            DropHead(unsigned int theDamageFlags);
    bool                            CanTargetPlant(Plant* thePlant, ZombieAttackType theAttackType);
    void                            UpdateZombieCatapult();
    Plant*                          FindCatapultTarget();
    void                            ZombieCatapultFire(Plant* thePlant);
    void                            UpdateClimbingLadder();
    void                            UpdateZombieGargantuar();
    int                             GetBodyDamageIndex();
    void                            ApplyBurn();
    void                            UpdateBurn();
    bool                            ZombieNotWalking();
    Zombie*                         FindZombieTarget();
    /*inline*/ void                 PlayZombieReanim(const char* theTrackName, ReanimLoopType theLoopType, int theBlendTime, float theAnimRate);
    void                            UpdateZombieBackupDancer();
    ZombiePhase                     GetDancerPhase();
    bool                            IsMovingAtChilledSpeed();
    float                           GetMovementSlowFactor();
    void                            StartWalkAnim(int theBlendTime);
    Reanimation*                    AddAttachedReanim(int thePosX, int thePosY, ReanimationType theReanimType);
    void                            DragUnder();
    static /*inline*/ void          SetupDoorArms(Reanimation* aReanim, bool theShow);
    static void                     SetupReanimLayers(Reanimation* aReanim, ZombieType theZombieType);
    /*inline*/ bool                 IsOnBoard();
    void                            DrawButter(Graphics* g, const ZombieDrawPosition& theDrawPos);
    bool                            IsImmobilizied();
    void                            ApplyButter();
    void                            ApplyLotusStun();
    void                            ApplyBloomerangSpin();
    void                            UpdateBloomerangSpin();
    void                            ApplyBonkFloat();
    float                           ZombieTargetLeadX(float theTime);
    void                            UpdateZombieImp();
    void                            SquishAllInSquare(int theX, int theY, ZombieAttackType theAttackType);
    void                            RemoveIceTrap();
    bool                            IsBouncingPogo();
    int                             GetBobsledPosition();
    void                            DrawBobsledReanim(Graphics* g, const ZombieDrawPosition& theDrawPos, bool theBeforeZombie);
    void                            BobsledDie();
    void                            BobsledBurn();
    bool                            IsBobsledTeamWithSled();
    bool                            CanBeFrozen();
    bool                            CanBeChilled();
    void                            UpdateZombieSnorkel();
    void                            ReanimIgnoreClipRect(const char* theTrackName, bool theIgnoreClipRect);
    void                            SetAnimRate(float theAnimRate);
    void                            ApplyAnimRate(float theAnimRate);
    /*inline*/ bool                 IsDeadOrDying();
    bool                            IsUnderground();
    void                            DrawDancerReanim(Graphics* g);
    void                            DrawBungeeReanim(Graphics* g);
    void                            DrawBungeeTarget(Graphics* g);
    void                            BungeeDie();
    void                            ZamboniDeath(unsigned int theDamageFlags);
    void                            CatapultDeath(unsigned int theDamageFlags);
    bool                            SetupDrawZombieWon(Graphics* g);
    void                            WalkIntoHouse();
    void                            UpdateZamboni();
    void                            UpdateZombieChimney();
    void                            UpdateLadder();
    void                            DropArm(unsigned int theDamageFlags);
    bool                            CanLoseBodyParts();
    void                            DropHelm(unsigned int theDamageFlags);
    void                            DropShield(unsigned int theDamageFlags);
    void                            ReanimReenableClipping();
    void                            UpdateBoss();
    void                            BossPlayIdle();
    void                            BossRVLanding();
    void                            BossStompContact();
    bool                            BossAreBungeesDone();
    void                            BossBungeeSpawn();
    void                            BossSpawnAttack();
    void                            BossBungeeAttack();
    void                            BossRVAttack();
    void                            BossSpawnContact();
    void                            BossBungeeLeave();
    void                            BossStompAttack();
    bool                            BossCanStompRow(int theRow);
    void                            BossDie();
    void                            BossHeadAttack();
    void                            BossHeadSpitContact();
    void                            BossHeadSpit();
    void                            UpdateBossFireball();
    void                            BossDestroyFireball();
    void                            BossDestroyIceballInRow();
    void                            DiggerLoseAxe();
    void                            BungeeDropZombie(Zombie* theDroppedZombie, int theGridX, int theGridY);
    void                            ShowYuckyFace(bool theShow);
    void                            AnimateChewSound();
    void                            AnimateChewEffect();
    void                            UpdateActions();
    void                            CheckForBoardEdge();
    void                            UpdateYeti();
    void                            DrawBossPart(Graphics* g, BossPart theBossPart);
    void                            BossSetupReanim();
    void                            MowDown();
    void                            UpdateMowered();
    void                            DropFlag();
    void                            DropPole();
    void                            DrawBossBackArm(Graphics* g, const ZombieDrawPosition& theDrawPos);
    static void                     PreloadZombieResources(ZombieType theZombieType);
    void                            BossStartDeath();
    void                            RemoveColdEffects();
    void                            BossHeadSpitEffect();
    void                            DrawBossFireBall(Graphics* g);
    void                            UpdateZombiePeaHead();
    void                            UpdateZombieBossConheadPea();
    void                            UpdateZombieJalapenoHead();
    void                            ApplyBossSmokeParticles(bool theEnable);
    void                            UpdateZombiquarium();
    bool                            ZombiquariumFindClosestBrain();
    void                            UpdateZombieGatlingHead();
    void                            UpdateZombieSquashHead();
    bool                            IsTanglekelpTarget();
    bool                            HasYuckyFaceImage();
    bool                            IsTangleKelpTarget();
    bool                            IsFireResistant();
    /*inline*/ void                 EnableMustache(bool theEnableMustache);
    /*inline*/ void                 EnableFuture(bool theEnableFuture);
    /*inline*/ void                 EnableDance();
    void                            BungeeDropPlant();
    void                            RemoveButter();
    void                            BalloonPropellerHatSpin(bool theSpinning);
    void                            DoDaisies();
    static /*inline*/ bool          ZombieTypeCanGoOnHighGround(ZombieType theZombieType);
    static /*inline*/ bool          ZombieTypeCanGoInPool(ZombieType theZombieType);
    void                            SetupWaterTrack(const char* theTrackName);
    void                            BurnRow(int theRow);
    void                            SetupReanimForLostHead();
    void                            SetupReanimForLostArm(unsigned int theDamageFlags);
    bool                            IsSquashTarget(Plant* theExcept);
    static /*inline*/ bool			IsZombotany(ZombieType theZombieType);
    // 撑杆跳系列（ZOMBIE_POLEVAULTER + 橄榄撑杆跳僵尸 ZOMBIE_POLEVAULTER_FOOTBALL）：
    // 除"本体血量 / 橄榄球头盔"以外的行为完全共用，所有撑杆跳特例都用这一个判定。
    static /*inline*/ bool          IsPolevaulter(ZombieType theZombieType);
};

class ZombieDefinition
{
public:
    ZombieType                      mZombieType;
    ReanimationType                 mReanimationType;
    int                             mZombieValue;
    int                             mStartingLevel;
    int                             mFirstAllowedWave;
    int                             mPickWeight;
    const char*                 mZombieName;
};
extern ZombieDefinition gZombieDefs[NUM_ZOMBIE_TYPES];

/*inline*/ ZombieDefinition&            GetZombieDefinition(ZombieType theZombieType);

#endif
