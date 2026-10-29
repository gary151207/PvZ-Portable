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

#include "Coin.h"
#include "Plant.h"
#include "Board.h"
#include "Zombie.h"
#include "Cutscene.h"
#include "GridItem.h"
#include "ZenGarden.h"
#include "Challenge.h"
#include "Projectile.h"
#include "SeedPacket.h"
#include "../LawnApp.h"
#include "CursorObject.h"
#include "../GameConstants.h"
#include "System/PlayerInfo.h"
#include "System/ReanimationLawn.h"
#include "../Sexy.TodLib/TodFoley.h"
#include "../Sexy.TodLib/TodDebug.h"
#include "../Sexy.TodLib/Attachment.h"
#include "../Sexy.TodLib/Reanimator.h"
#include "../Sexy.TodLib/TodParticle.h"
#include "../Sexy.TodLib/EffectSystem.h"
#include "../Sexy.TodLib/TodStringFile.h"
#include "../Sexy.TodLib/TodCommon.h"
#include "graphics/MemoryImage.h"
#include "Widget/AchievementsScreen.h"
#include <vector>
#include <algorithm>
#include <iterator>

// 大喷菇群：左右两只小喷菇是独立 reanim（游戏里由 EffectSystem 按世界坐标绘制）。
// 这两个偏移同时被 PlantInitialize（创建）与 SyncFumeGroupPuffs（重定位）使用，集中在这里方便调参。
static constexpr float FUME_GROUP_PUFF_OFFSET_X = 20.0f;
static constexpr float FUME_GROUP_PUFF_OFFSET_Y = 22.0f;
// PAM frames 140-503, played at 120 FPS: four action points in about 3 seconds.
static constexpr int CARROT_VOLLEY_TICKS = 304;
static constexpr int CARROT_ACTION_TICKS[] = { 40, 113, 188, 266 };
static constexpr int BONK_PUNCH_TICKS = 33;
static constexpr int BONK_UPPERCUT_TICKS = 33;
static constexpr int BONK_QUAKE_TICKS = 42;
static constexpr int BONK_ATTACK_INTERVAL = 40;
static constexpr int CELERY_HIDE_TICKS = 300;
static constexpr int CELERY_HIT_INTERVAL = 50;

PlantDefinition gPlantDefs[SeedType::NUM_SEED_TYPES] = {
    { SeedType::SEED_PEASHOOTER,        nullptr, ReanimationType::REANIM_PEASHOOTER,    0,  100,    750,    PlantSubClass::SUBCLASS_SHOOTER,    75,     "PEASHOOTER" },
    { SeedType::SEED_SUNFLOWER,         nullptr, ReanimationType::REANIM_SUNFLOWER,     1,  50,     750,    PlantSubClass::SUBCLASS_NORMAL,     1250,   "SUNFLOWER" },
    { SeedType::SEED_CHERRYBOMB,        nullptr, ReanimationType::REANIM_CHERRYBOMB,    3,  150,    3000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "CHERRY_BOMB" },
    { SeedType::SEED_WALLNUT,           nullptr, ReanimationType::REANIM_WALLNUT,       2,  50,     2000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "WALL_NUT" },
    { SeedType::SEED_POTATOMINE,        nullptr, ReanimationType::REANIM_POTATOMINE,    37, 25,     2000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "POTATO_MINE" },
    { SeedType::SEED_SNOWPEA,           nullptr, ReanimationType::REANIM_SNOWPEA,       4,  175,    750,    PlantSubClass::SUBCLASS_SHOOTER,    75,     "SNOW_PEA" },
    { SeedType::SEED_CHOMPER,           nullptr, ReanimationType::REANIM_CHOMPER,       31, 150,    750,    PlantSubClass::SUBCLASS_NORMAL,     0,      "CHOMPER" },
    { SeedType::SEED_REPEATER,          nullptr, ReanimationType::REANIM_REPEATER,      5,  200,    750,    PlantSubClass::SUBCLASS_SHOOTER,    75,     "REPEATER" },
    { SeedType::SEED_PUFFSHROOM,        nullptr, ReanimationType::REANIM_PUFFSHROOM,    6,  0,      750,    PlantSubClass::SUBCLASS_SHOOTER,    75,     "PUFF_SHROOM" },
    { SeedType::SEED_SUNSHROOM,         nullptr, ReanimationType::REANIM_SUNSHROOM,     7,  25,     750,    PlantSubClass::SUBCLASS_NORMAL,     1250,   "SUN_SHROOM" },
    { SeedType::SEED_FUMESHROOM,        nullptr, ReanimationType::REANIM_FUMESHROOM,    9,  75,     750,    PlantSubClass::SUBCLASS_SHOOTER,    90,     "FUME_SHROOM" },
    { SeedType::SEED_GRAVEBUSTER,       nullptr, ReanimationType::REANIM_GRAVE_BUSTER,  40, 75,     750,    PlantSubClass::SUBCLASS_NORMAL,     0,      "GRAVE_BUSTER" },
    { SeedType::SEED_HYPNOSHROOM,       nullptr, ReanimationType::REANIM_HYPNOSHROOM,   10, 75,     2000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "HYPNO_SHROOM" },
    { SeedType::SEED_SCAREDYSHROOM,     nullptr, ReanimationType::REANIM_SCRAREYSHROOM, 33, 25,     750,    PlantSubClass::SUBCLASS_SHOOTER,    75,     "SCAREDY_SHROOM" },
    { SeedType::SEED_ICESHROOM,         nullptr, ReanimationType::REANIM_ICESHROOM,     36, 75,     3000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "ICE_SHROOM" },
    { SeedType::SEED_DOOMSHROOM,        nullptr, ReanimationType::REANIM_DOOMSHROOM,    20, 125,    3000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "DOOM_SHROOM" },
    { SeedType::SEED_LILYPAD,           nullptr, ReanimationType::REANIM_LILYPAD,       19, 0,      150,    PlantSubClass::SUBCLASS_NORMAL,     0,      "LILY_PAD" },
    { SeedType::SEED_SQUASH,            nullptr, ReanimationType::REANIM_SQUASH,        21, 50,     2000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "SQUASH" },
    { SeedType::SEED_THREEPEATER,       nullptr, ReanimationType::REANIM_THREEPEATER,   12, 325,    750,    PlantSubClass::SUBCLASS_SHOOTER,    90,     "THREEPEATER" },
    { SeedType::SEED_TANGLEKELP,        nullptr, ReanimationType::REANIM_TANGLEKELP,    17, 25,     2000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "TANGLE_KELP" },
    { SeedType::SEED_JALAPENO,          nullptr, ReanimationType::REANIM_JALAPENO,      11, 125,    3000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "JALAPENO" },
    { SeedType::SEED_SPIKEWEED,         nullptr, ReanimationType::REANIM_SPIKEWEED,     22, 100,    750,    PlantSubClass::SUBCLASS_NORMAL,     0,      "SPIKEWEED" },
    { SeedType::SEED_TORCHWOOD,         nullptr, ReanimationType::REANIM_TORCHWOOD,     29, 175,    750,    PlantSubClass::SUBCLASS_NORMAL,     0,      "TORCHWOOD" },
    { SeedType::SEED_TALLNUT,           nullptr, ReanimationType::REANIM_TALLNUT,       28, 125,    2000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "TALL_NUT" },
    { SeedType::SEED_SEASHROOM,         nullptr, ReanimationType::REANIM_SEASHROOM,     39, 0,      2000,   PlantSubClass::SUBCLASS_SHOOTER,    75,     "SEA_SHROOM" },
    { SeedType::SEED_PLANTERN,          nullptr, ReanimationType::REANIM_PLANTERN,      38, 25,     2000,   PlantSubClass::SUBCLASS_NORMAL,     2500,   "PLANTERN" },
    { SeedType::SEED_CACTUS,            nullptr, ReanimationType::REANIM_CACTUS,        15, 125,    750,    PlantSubClass::SUBCLASS_SHOOTER,    75,     "CACTUS" },
    { SeedType::SEED_BLOVER,            nullptr, ReanimationType::REANIM_BLOVER,        18, 100,    750,    PlantSubClass::SUBCLASS_NORMAL,     0,      "BLOVER" },
    { SeedType::SEED_SPLITPEA,          nullptr, ReanimationType::REANIM_SPLITPEA,      32, 125,    750,    PlantSubClass::SUBCLASS_SHOOTER,    75,     "SPLIT_PEA" },
    { SeedType::SEED_STARFRUIT,         nullptr, ReanimationType::REANIM_STARFRUIT,     30, 125,    750,    PlantSubClass::SUBCLASS_SHOOTER,    100,    "STARFRUIT" },
    { SeedType::SEED_PUMPKINSHELL,      nullptr, ReanimationType::REANIM_PUMPKIN,       25, 125,    2000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "PUMPKIN" },
    { SeedType::SEED_MAGNETSHROOM,      nullptr, ReanimationType::REANIM_MAGNETSHROOM,  35, 100,    750,    PlantSubClass::SUBCLASS_NORMAL,     0,      "MAGNET_SHROOM" },
    { SeedType::SEED_CABBAGEPULT,       nullptr, ReanimationType::REANIM_CABBAGEPULT,   13, 100,    750,    PlantSubClass::SUBCLASS_SHOOTER,    175,    "CABBAGE_PULT" },
    { SeedType::SEED_FLOWERPOT,         nullptr, ReanimationType::REANIM_FLOWER_POT,    33, 0,      150,    PlantSubClass::SUBCLASS_NORMAL,     0,      "FLOWER_POT" },
    { SeedType::SEED_KERNELPULT,        nullptr, ReanimationType::REANIM_KERNELPULT,    13, 100,    750,    PlantSubClass::SUBCLASS_SHOOTER,    175,    "KERNEL_PULT" },
    { SeedType::SEED_INSTANT_COFFEE,    nullptr, ReanimationType::REANIM_COFFEEBEAN,    33, 75,     750,    PlantSubClass::SUBCLASS_NORMAL,     0,      "COFFEE_BEAN" },
    { SeedType::SEED_GARLIC,            nullptr, ReanimationType::REANIM_GARLIC,        8,  50,     750,    PlantSubClass::SUBCLASS_NORMAL,     0,      "GARLIC" },
    { SeedType::SEED_UMBRELLA,          nullptr, ReanimationType::REANIM_UMBRELLALEAF,  23, 100,    750,    PlantSubClass::SUBCLASS_NORMAL,     0,      "UMBRELLA_LEAF" },
    { SeedType::SEED_MARIGOLD,          nullptr, ReanimationType::REANIM_MARIGOLD,      24, 50,     2000,   PlantSubClass::SUBCLASS_NORMAL,     2500,   "MARIGOLD" },
    { SeedType::SEED_MELONPULT,         nullptr, ReanimationType::REANIM_MELONPULT,     14, 300,    750,    PlantSubClass::SUBCLASS_SHOOTER,    150,    "MELON_PULT" },
    { SeedType::SEED_GATLINGPEA,        nullptr, ReanimationType::REANIM_GATLINGPEA,    5,  250,    3000,    PlantSubClass::SUBCLASS_SHOOTER,    100,     "GATLING_PEA" },
    { SeedType::SEED_TWINSUNFLOWER,     nullptr, ReanimationType::REANIM_TWIN_SUNFLOWER,1,  150,    3000,   PlantSubClass::SUBCLASS_NORMAL,     1250,   "TWIN_SUNFLOWER" },
    { SeedType::SEED_GLOOMSHROOM,       nullptr, ReanimationType::REANIM_GLOOMSHROOM,   27, 150,    3000,   PlantSubClass::SUBCLASS_SHOOTER,    175,     "GLOOM_SHROOM" },
    { SeedType::SEED_CATTAIL,           nullptr, ReanimationType::REANIM_CATTAIL,       27, 225,    3000,   PlantSubClass::SUBCLASS_SHOOTER,    100,    "CATTAIL" },
    { SeedType::SEED_WINTERMELON,       nullptr, ReanimationType::REANIM_WINTER_MELON,  27, 200,    3000,   PlantSubClass::SUBCLASS_SHOOTER,    140,    "WINTER_MELON" },
    { SeedType::SEED_GOLD_MAGNET,       nullptr, ReanimationType::REANIM_GOLD_MAGNET,   27, 50,     3000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "GOLD_MAGNET" },
    { SeedType::SEED_SPIKEROCK,         nullptr, ReanimationType::REANIM_SPIKEROCK,     27, 125,    3000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "SPIKEROCK" },
    { SeedType::SEED_COBCANNON,         nullptr, ReanimationType::REANIM_COBCANNON,     16, 500,    3000,   PlantSubClass::SUBCLASS_NORMAL,     600,    "COB_CANNON" },
    { SeedType::SEED_IMITATER,          nullptr, ReanimationType::REANIM_IMITATER,      33, 0,      750,    PlantSubClass::SUBCLASS_NORMAL,     0,      "IMITATER" },
    { SeedType::SEED_EXPLODE_O_NUT,     nullptr, ReanimationType::REANIM_WALLNUT,       2,  0,      2000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "EXPLODE_O_NUT" },
    { SeedType::SEED_GIANT_WALLNUT,     nullptr, ReanimationType::REANIM_WALLNUT,       2,  200,    5000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "GIANT_WALLNUT" },   // 巨大坚果：200 阳光 / 50s 冷却（旅行红卡）
    { SeedType::SEED_SPROUT,            nullptr, ReanimationType::REANIM_ZENGARDEN_SPROUT,          33, 0,      3000,   PlantSubClass::SUBCLASS_NORMAL,     0,      "SPROUT" },
    { SeedType::SEED_LEFTPEATER,        nullptr, ReanimationType::REANIM_REPEATER,      5,  200,    750,    PlantSubClass::SUBCLASS_SHOOTER,    75,     "REPEATER" },
    { SeedType::SEED_FUMESHROOM_GROUP,  nullptr, ReanimationType::REANIM_FUMESHROOM,    9,  0,      3000,   PlantSubClass::SUBCLASS_SHOOTER,    90,     "FUMESHROOM_GROUP" },
    { SeedType::SEED_PEATER_1_5,        nullptr, ReanimationType::REANIM_REPEATER,      5,  150,    750,    PlantSubClass::SUBCLASS_SHOOTER,    75,     "PEATER_1_5" },   // 1.5 发射手：150 阳光 / 普通冷却（旅行红卡，贴图 = 去掉眉毛的双发射手）
    { SeedType::SEED_ELECTRIC_GATLING_PEA, nullptr, ReanimationType::REANIM_GATLINGPEA, 5,  200,    3000,   PlantSubClass::SUBCLASS_SHOOTER,    100,    "ELECTRIC_GATLING_PEA" },   // 究极电能机枪射手：200 阳光 / 30.01s 冷却（旅行红卡，由机枪射手升级，100% 电能豌豆）
    { SeedType::SEED_ELECTRIC_STARFRUIT, nullptr, ReanimationType::REANIM_STARFRUIT, 30, 300,    3000,   PlantSubClass::SUBCLASS_SHOOTER,    100,    "ELECTRIC_STARFRUIT" },  // 究极电能星星果：300 阳光 / 30.01s 冷却（旅行红卡，由杨桃升级，5 颗追踪电能星星）
    { SeedType::SEED_SNOW_GATLING_PEA, nullptr, ReanimationType::REANIM_GATLINGPEA, 5, 175,    750,    PlantSubClass::SUBCLASS_SHOOTER,    100,    "SNOW_GATLING_PEA" },  // 隐藏合成态：消耗寒冰射手卡，属性与机枪射手一致
    { SeedType::SEED_FIRE_PEASHOOTER, nullptr, ReanimationType::REANIM_FIRE_PEASHOOTER, 0, 175, 750,  PlantSubClass::SUBCLASS_SHOOTER,    FIRE_PEASHOOTER_LAUNCH_RATE, "FIRE_PEASHOOTER" },  // 火豌豆射手（旅行红卡）：175 阳光，每 1.125 秒一发 65 伤害紫火豌豆 + 命中易伤
    { SeedType::SEED_FIRE_GATLING_PEA, nullptr, ReanimationType::REANIM_GATLINGPEA, 5, 175, 750, PlantSubClass::SUBCLASS_SHOOTER, 100, "FIRE_GATLING_PEA" },  // 隐藏合成态（火豌豆射手 × 机枪射手）：消耗火豌豆射手卡，属性与机枪射手一致
    { SeedType::SEED_THREE_GATLING_PEA, nullptr, ReanimationType::REANIM_THREE_GATLINGPEA, 12, 325, 750, PlantSubClass::SUBCLASS_SHOOTER, 100, "THREE_GATLING_PEA" },  // 隐藏合成态（三线射手 × 机枪射手）：消耗三线射手卡（325），每轮每行 4 连发
    { SeedType::SEED_LASER_PEA, nullptr, ReanimationType::REANIM_GATLINGPEA, 5, 400, 750, PlantSubClass::SUBCLASS_SHOOTER, LASER_PEA_LAUNCH_RATE, "LASER_PEA" },  // 激光豌豆（旅行红卡）：400 阳光，每 0.8 秒一道贯穿本行的绿色激光、每只僵尸 20 伤害
    { SeedType::SEED_SPORESHROOM, nullptr, ReanimationType::REANIM_SPORESHROOM, 6, 150, 500, PlantSubClass::SUBCLASS_SHOOTER, 290, "SPORE_SHROOM" },
    { SeedType::SEED_HYPNOSHROOM_FUME, nullptr, ReanimationType::REANIM_FUMESHROOM, 9, 0, 3000, PlantSubClass::SUBCLASS_SHOOTER, 90, "HYPNOSHROOM_FUME" },
    // ↑ 魅惑大喷菇（旅行专属形态）：没有单独卡牌，属性沿用大喷菇（60 伤害穿透烟雾 / 90 帧节奏）。
    //   默认写原版大喷菇的 reanim：只有专用贴图确实可用时，HypnoFumeshroomReanimType() 才会把运行时
    //   类型换成 REANIM_HYPNOSHROOM_FUME —— 这样即使漏改某个调用点，也只会退回原版观感，不会出问题。
    { SeedType::SEED_POISON_PEASHOOTER, nullptr, ReanimationType::REANIM_POISON_PEASHOOTER, 0, 175, 500, PlantSubClass::SUBCLASS_SHOOTER, 150, "POISON_PEASHOOTER" },
    { SeedType::SEED_GATLING_CACTUS, nullptr, ReanimationType::REANIM_GATLING_CACTUS, 15, 125, 750, PlantSubClass::SUBCLASS_SHOOTER, 100, "GATLING_CACTUS" },
    { SeedType::SEED_COCONUT_CANNON, nullptr, ReanimationType::REANIM_COCONUT_CANNON, 0, 400, 500, PlantSubClass::SUBCLASS_NORMAL, 0, "COCONUT_CANNON" },
    { SeedType::SEED_WIND_PEASHOOTER, nullptr, ReanimationType::REANIM_WIND_PEASHOOTER, 0, 200, 750, PlantSubClass::SUBCLASS_SHOOTER, 75, "WIND_PEASHOOTER" },  // 风神豌豆射手（旅行红卡）：200 阳光 / 7.5 秒冷却，每发 40 伤害风神豌豆 + 击退僵尸，其余节奏同豌豆射手
    { SeedType::SEED_LOTUS_POD, nullptr, ReanimationType::REANIM_LOTUS_POD, 0, 200, 500, PlantSubClass::SUBCLASS_SHOOTER, 290, "LOTUS_POD" },
    { SeedType::SEED_CARROTILLERY, nullptr, ReanimationType::REANIM_CARROTILLERY, 0, 450, 1000, PlantSubClass::SUBCLASS_NORMAL, 0, "CARROTILLERY" },
    { SeedType::SEED_OAK_ARCHER, nullptr, ReanimationType::REANIM_OAK_ARCHER, 0, 275, 750, PlantSubClass::SUBCLASS_SHOOTER, 430, "OAK_ARCHER" },
    { SeedType::SEED_BONK_CHOY, nullptr, ReanimationType::REANIM_BONK_CHOY, 0, 150, 500, PlantSubClass::SUBCLASS_NORMAL, 0, "BONK_CHOY" },
    { SeedType::SEED_BLOOMERANG, nullptr, ReanimationType::REANIM_BLOOMERANG, 0, 175, 500, PlantSubClass::SUBCLASS_SHOOTER, 290, "BLOOMERANG" },
    { SeedType::SEED_PEPPER_PULT, nullptr, ReanimationType::REANIM_PEPPER_PULT, 0, 200, 500, PlantSubClass::SUBCLASS_SHOOTER, 290, "PEPPER_PULT" },
    { SeedType::SEED_CELERY_STALKER, nullptr, ReanimationType::REANIM_CELERY_STALKER, 0, 50, 1500, PlantSubClass::SUBCLASS_NORMAL, 0, "CELERY_STALKER" },
    { SeedType::SEED_LASER_BEAN, nullptr, ReanimationType::REANIM_LASER_BEAN, 0, 200, 500, PlantSubClass::SUBCLASS_SHOOTER, 67, "LASER_BEAN" },
    { SeedType::SEED_LIGHTNING_REED, nullptr, ReanimationType::REANIM_LIGHTNING_REED, 0, 125, 500, PlantSubClass::SUBCLASS_SHOOTER, 150, "LIGHTNING_REED" },
    // ↑ 上面两只究极植物默认写原版植物的 reanim：只有专用贴图确实可用时，
    //   ElectricGatlingReanimType() / ElectricStarfruitReanimType() 才会把运行时类型换成
    //   REANIM_ELECTRIC_*。这样即使漏改某个调用点，也只会退回旧观感，不会出问题。
};

Plant::Plant()
{
}

// 专用"部位贴图"接入的公共实现（究极电能机枪射手 / 究极电能星星果共用）：
// 逐帧把 REANIM_ELECTRIC_* 定义里的原版贴图换成 main.pak 里那一套专用贴图
// （例如 reanim/ElectricGatling_* / reanim/Electric_Starfruit_*）。
//
// 为什么必须改定义、而不是给每个轨道挂 mImageOverride：
//   眨眼类轨道会**同时**引用两张图（不同帧换图），而 mImageOverride 是"整个轨道一张图"，
//   会把眨眼动画压成同一张。两者都是独立定义的（ReanimatorEnsureDefinitionLoaded 按
//   ReanimationType 分槽装载），所以改它不会影响原版植物。
//
// 安全阀：这些是"部位"贴图，必须自带透明通道。若某张图不透明（背景被烘焙成白底），
//   直接用会在植物周围画出白方块 —— 此时整体回退（返回 false），由调用方改用染色兜底，
//   宁可不好看也不画白块。另外 reanim 是按"帧号"索引到贴图某一列的，尺寸不符会串帧，
//   因此尺寸也必须与被替换的原贴图完全一致。
struct ReanimArtSwap
{
    const char* mOldPath;   // 定义里原本引用的贴图路径 = 贴图加载器使用的键（DefinitionLoadImage）
    const char* mNewPath;   // 专用贴图路径（大小写不敏感，扩展名可省）
    const char* mImageId;   // 登记到资源管理器时用的名字
};

static bool ApplyReanimArtSwaps(ReanimationType theType, const ReanimArtSwap* theSwaps, size_t theCount, const char* theLogTag)
{
    ReanimatorEnsureDefinitionLoaded(theType, true);
    ReanimatorDefinition* aDef = &gReanimatorDefArray[theType];
    if (aDef == nullptr || aDef->mTracks.tracks == nullptr)
        return false;

    std::vector<Image*> aOldImages(theCount, nullptr);
    std::vector<Image*> aNewImages(theCount, nullptr);
    for (size_t i = 0; i < theCount; i++)
    {
        SharedImageRef aImageRef = gSexyAppBase->GetSharedImage(theSwaps[i].mNewPath);
        MemoryImage* aImage = dynamic_cast<MemoryImage*>((Image*)aImageRef);
        if (aImage == nullptr)
        {
            TodTrace("%s art missing: %s", theLogTag, theSwaps[i].mNewPath);
            return false;   // 缺一张就整体回退，避免半套贴图
        }
        // mHasTrans / mHasAlpha 平时要等首次绘制时 TodSandImageIfNeeded() 才会算出来，
        // 这里先手动算一遍再判断（CommitBits 只分析像素，代价很小，而且只在首次装载时做一次）
        aImage->CommitBits();
        if (!aImage->mHasTrans && !aImage->mHasAlpha)
        {
            TodTrace("%s art has no transparency: %s", theLogTag, theSwaps[i].mNewPath);
            return false;   // 背景被烘焙成白色 → 用了会画成白方块
        }

        // reanim 是按"帧号"索引到贴图某一列的，尺寸必须与被替换的原贴图完全一致，否则会串帧
        SharedImageRef aOldRef = gSexyAppBase->GetSharedImage(theSwaps[i].mOldPath);
        Image* aOldImage = (Image*)aOldRef;
        if (aOldImage == nullptr)
        {
            TodTrace("%s base art missing: %s", theLogTag, theSwaps[i].mOldPath);
            return false;
        }
        if (aImage->mWidth != aOldImage->mWidth || aImage->mHeight != aOldImage->mHeight)
        {
            TodTrace("%s art size mismatch: %s is %dx%d, expected %dx%d",
                theLogTag, theSwaps[i].mNewPath, aImage->mWidth, aImage->mHeight, aOldImage->mWidth, aOldImage->mHeight);
            return false;
        }
        aOldImages[i] = aOldImage;

        TodAddImageToMap(&aImageRef, theSwaps[i].mImageId);   // 交给资源管理器长期持有，避免被回收
        TodMarkImageForSanding(aImage);
        aNewImages[i] = aImage;
    }

    // 按"原图指针"逐帧替换：同一条轨道上可能有多张图（眨眼），只能靠指针区分
    for (size_t i = 0; i < theCount; i++)
    {
        Image* aOldImage = aOldImages[i];

        for (int aTrack = 0; aTrack < aDef->mTracks.count; aTrack++)
        {
            ReanimatorTrack& aTrackDef = aDef->mTracks.tracks[aTrack];
            for (int aFrame = 0; aFrame < aTrackDef.mTransforms.count; aFrame++)
            {
                ReanimatorTransform& aTransform = aTrackDef.mTransforms.mTransforms[aFrame];
                if (aTransform.mImage == aOldImage)
                    aTransform.mImage = aNewImages[i];
            }
        }
    }

    TodTrace("%s: custom art applied", theLogTag);
    return true;
}

static bool sElectricGatlingArtChecked = false;
static bool sElectricGatlingArtApplied = false;

bool ElectricGatlingHasCustomArt()
{
    if (sElectricGatlingArtChecked)
        return sElectricGatlingArtApplied;
    sElectricGatlingArtChecked = true;

    static const ReanimArtSwap aSwaps[] = {
        { "reanim/GATLINGPEA_HEAD",          "reanim/ELECTRICGATLING_HEAD",          "IMAGE_REANIM_ELECTRICGATLING_HEAD" },
        { "reanim/GATLINGPEA_MOUTH",         "reanim/ELECTRICGATLING_MOUTH",         "IMAGE_REANIM_ELECTRICGATLING_MOUTH" },
        { "reanim/GATLINGPEA_MOUTH_OVERLAY", "reanim/ELECTRICGATLING_MOUTH_OVERLAY", "IMAGE_REANIM_ELECTRICGATLING_MOUTH_OVERLAY" },
        { "reanim/GATLINGPEA_BARREL",        "reanim/ELECTRICGATLING_BARREL",        "IMAGE_REANIM_ELECTRICGATLING_BARREL" },
        // 注意：这两张在 pak 里的文件名拼写是 Eletric（少了 c），按原名照抄
        { "reanim/GATLINGPEA_BLINK1",        "reanim/ELETRICGATLING_BLINK1",         "IMAGE_REANIM_ELETRICGATLING_BLINK1" },
        { "reanim/GATLINGPEA_BLINK2",        "reanim/ELETRICGATLING_BLINK2",         "IMAGE_REANIM_ELETRICGATLING_BLINK2" },
    };

    sElectricGatlingArtApplied = ApplyReanimArtSwaps(
        ReanimationType::REANIM_ELECTRIC_GATLINGPEA, aSwaps, LENGTH(aSwaps), "Electric Gatling Pea");
    return sElectricGatlingArtApplied;
}

bool ElectricGatlingUsesCustomArt()
{
    if (!ELECTRIC_GATLING_USE_CUSTOM_ART)
        return false;   // 专用贴图暂未启用（见 GameConstants.h 的说明）
    return ElectricGatlingHasCustomArt();
}

ReanimationType ElectricGatlingReanimType()
{
    return ElectricGatlingUsesCustomArt()
        ? ReanimationType::REANIM_ELECTRIC_GATLINGPEA
        : ReanimationType::REANIM_GATLINGPEA;
}

static bool sSnowGatlingArtChecked = false;
static bool sSnowGatlingArtApplied = false;

bool SnowGatlingHasCustomArt()
{
    if (sSnowGatlingArtChecked)
        return sSnowGatlingArtApplied;
    sSnowGatlingArtChecked = true;

    // 与究极电能机枪射手同一套部件（排列顺序也一致）：head/mouth/mouth_overlay/barrel/blink1/blink2 + 头盔。
    // 其中 blink1/blink2 必须逐帧按"原图指针"换：anim_blink 与 idle_shoot_blink 各引用两张 blink 图，
    // 挂 mImageOverride（一条轨道一张图）会把眨眼压成同一张。眉毛 PeaShooter_eyebrow 没有寒冰版本，继续复用原版。
    static const ReanimArtSwap aSwaps[] = {
        { "reanim/GATLINGPEA_HEAD",          "reanim/SNOWGATLING_HEAD",          "IMAGE_REANIM_SNOWGATLING_HEAD" },
        { "reanim/GATLINGPEA_MOUTH",         "reanim/SNOWGATLING_MOUTH",         "IMAGE_REANIM_SNOWGATLING_MOUTH" },
        { "reanim/GATLINGPEA_MOUTH_OVERLAY", "reanim/SNOWGATLING_MOUTH_OVERLAY", "IMAGE_REANIM_SNOWGATLING_MOUTH_OVERLAY" },
        { "reanim/GATLINGPEA_BARREL",        "reanim/SNOWGATLING_BARREL",        "IMAGE_REANIM_SNOWGATLING_BARREL" },
        // 注意：寒冰这两张在 pak 里的拼写是完整的 SnowGatling（电能那套是 EletricGatling，少了 c）
        { "reanim/GATLINGPEA_BLINK1",        "reanim/SNOWGATLING_BLINK1",        "IMAGE_REANIM_SNOWGATLING_BLINK1" },
        { "reanim/GATLINGPEA_BLINK2",        "reanim/SNOWGATLING_BLINK2",        "IMAGE_REANIM_SNOWGATLING_BLINK2" },
        { "reanim/GATLINGPEA_HELMET",        "reanim/SNOWGATLING_HELMET",        "IMAGE_REANIM_SNOWGATLING_HELMET" },
    };

    sSnowGatlingArtApplied = ApplyReanimArtSwaps(
        ReanimationType::REANIM_SNOW_GATLINGPEA, aSwaps, LENGTH(aSwaps), "Snow Gatling Pea");
    return sSnowGatlingArtApplied;
}

bool SnowGatlingUsesCustomArt()
{
    return SnowGatlingHasCustomArt();
}

ReanimationType SnowGatlingReanimType()
{
    return SnowGatlingUsesCustomArt()
        ? ReanimationType::REANIM_SNOW_GATLINGPEA
        : ReanimationType::REANIM_GATLINGPEA;
}

static bool sFireGatlingArtChecked = false;
static bool sFireGatlingArtApplied = false;

bool FireGatlingHasCustomArt()
{
    if (sFireGatlingArtChecked)
        return sFireGatlingArtApplied;
    sFireGatlingArtChecked = true;

    // 与寒冰机枪射手同一套部件，只是少了枪管（barrel）：打包进来的只有
    // head / mouth / mouth_overlay / blink1 / blink2 / helmet 六张，
    // **没有** FireGatling_barrel.png，所以枪管继续用原版机枪射手的绿色枪管。
    // 这也正好绕开 ApplyReanimArtSwaps 的"缺一张就整体回退"：这里只列出确实存在的那几张。
    // blink1/blink2 必须逐帧按"原图指针"换（anim_blink 与 idle_shoot_blink 各引用两张 blink 图），
    // 挂 mImageOverride（一条轨道一张图）会把眨眼压成同一张。
    // 眉毛 PeaShooter_eyebrow 没有火焰版本，继续复用原版。
    static const ReanimArtSwap aSwaps[] = {
        { "reanim/GATLINGPEA_HEAD",          "reanim/FIREGATLING_HEAD",          "IMAGE_REANIM_FIREGATLING_HEAD" },
        { "reanim/GATLINGPEA_MOUTH",         "reanim/FIREGATLING_MOUTH",         "IMAGE_REANIM_FIREGATLING_MOUTH" },
        { "reanim/GATLINGPEA_MOUTH_OVERLAY", "reanim/FIREGATLING_MOUTH_OVERLAY", "IMAGE_REANIM_FIREGATLING_MOUTH_OVERLAY" },
        { "reanim/GATLINGPEA_BLINK1",        "reanim/FIREGATLING_BLINK1",        "IMAGE_REANIM_FIREGATLING_BLINK1" },
        { "reanim/GATLINGPEA_BLINK2",        "reanim/FIREGATLING_BLINK2",        "IMAGE_REANIM_FIREGATLING_BLINK2" },
        { "reanim/GATLINGPEA_HELMET",        "reanim/FIREGATLING_HELMET",        "IMAGE_REANIM_FIREGATLING_HELMET" },
    };

    sFireGatlingArtApplied = ApplyReanimArtSwaps(
        ReanimationType::REANIM_FIRE_GATLINGPEA, aSwaps, LENGTH(aSwaps), "Fire Gatling Pea");
    return sFireGatlingArtApplied;
}

bool FireGatlingUsesCustomArt()
{
    return FireGatlingHasCustomArt();
}

ReanimationType FireGatlingReanimType()
{
    return FireGatlingUsesCustomArt()
        ? ReanimationType::REANIM_FIRE_GATLINGPEA
        : ReanimationType::REANIM_GATLINGPEA;
}

// 激光豌豆：换图只换**一张**（枪管），另外还要把机枪射手多出来的三条枪管轨道
// （GatlingPea_barrel2/3/4）与枪口叠加层（GatlingPea_mouth_overlay）隐藏掉 ——
// 于是整株只画一根枪管、一张嘴，这也正是这只植物"其余部位沿用机枪射手、但只有一根枪管"的做法。
//
// 贴图为什么是 LaserPea_barrel_small.png：玩家的原图是 500x500，而机枪射手的枪管部件是 43x27，
// reanim 按帧号索引贴图列（尺寸不符会串帧），ApplyReanimArtSwaps 的安全阀要求两者宽高完全一致。
// 所以 `tools/make-laser-pea-barrel.py` 离线把原图裁切（只取较长的那根主枪管）并缩放着色成 43x27。
static const char* LASER_PEA_HIDDEN_TRACKS[] = {
    "GatlingPea_barrel2",
    "GatlingPea_barrel3",
    "GatlingPea_barrel4",
    "GatlingPea_mouth_overlay",
};

// 留下的那根枪管轨道（绘制顺序是 barrel3 → barrel4 → barrel2 → barrel1，barrel1 画在最上面）
static const char* LASER_PEA_BARREL_TRACK = "GatlingPea_barrel1";

// 把上面那几条轨道藏起来。body 与 head 两个实例都要调：这些轨道只在 head 层有数据，
// 但照 FirePeaShooterHideTracks 的既有做法两处都过一遍，避免将来 reanim 改动后漏掉。
void LaserPeaHideExtraTracks(Reanimation* theReanim)
{
    if (theReanim == nullptr)
        return;

    for (size_t i = 0; i < LENGTH(LASER_PEA_HIDDEN_TRACKS); i++)
    {
        if (theReanim->TrackExists(LASER_PEA_HIDDEN_TRACKS[i]))
            theReanim->AssignRenderGroupToTrack(LASER_PEA_HIDDEN_TRACKS[i], RENDER_GROUP_HIDDEN);
    }
}

// 留下的那根枪管（GatlingPea_barrel1）在 reanim 里是按"机枪射手四段枪管的总成"定位的，
// 激光豌豆只有一段，所以整体再往前挪 LASER_PEA_BARREL_OFFSET_X 像素 —— 与 Plant::Fire 里
// 光束起点的 +LASER_PEA_BARREL_OFFSET_X 是同一个数，两处必须一起改。
// 走轨道实例的 mShakeX（与 FirePeaShooter 的火焰偏移同一套做法）：mShakeOverride 为 0，
// 所以 Reanimation::Update 不会把 mShakeX 随机覆盖掉，而且只挪这一条轨道。
// 这条轨道属于 **head 实例**（枪管和脸在同一层），所以传 head 实例进来即可。
void LaserPeaShiftBarrel(Reanimation* theReanim)
{
    if (theReanim == nullptr)
        return;

    ReanimatorTrackInstance* aTrackInstance = theReanim->GetTrackInstanceByName(LASER_PEA_BARREL_TRACK);
    if (aTrackInstance == nullptr)
        return;

    aTrackInstance->mShakeX = LASER_PEA_BARREL_OFFSET_X;
}

static bool sLaserPeaArtChecked = false;
static bool sLaserPeaArtApplied = false;

bool LaserPeaHasCustomArt()
{
    if (sLaserPeaArtChecked)
        return sLaserPeaArtApplied;
    sLaserPeaArtChecked = true;

    // 只换枪管一张：head / mouth / blink / helmet 全部沿用机枪射手（"其余部位都沿用普通的机枪射手"）。
    static const ReanimArtSwap aSwaps[] = {
        { "reanim/GATLINGPEA_BARREL", "reanim/LASERPEA_BARREL_SMALL", "IMAGE_REANIM_LASERPEA_BARREL" },
    };

    sLaserPeaArtApplied = ApplyReanimArtSwaps(
        ReanimationType::REANIM_LASER_PEA, aSwaps, LENGTH(aSwaps), "Laser Pea");
    return sLaserPeaArtApplied;
}

bool LaserPeaUsesCustomArt()
{
    return LaserPeaHasCustomArt();
}

ReanimationType LaserPeaReanimType()
{
    return LaserPeaUsesCustomArt()
        ? ReanimationType::REANIM_LASER_PEA
        : ReanimationType::REANIM_GATLINGPEA;
}

// 火豌豆射手：两套"部位贴图"共用同一个装载函数（都是 REANIM_FIRE_PEASHOOTER 这个独立槽位）。
//   1) head / mouth / blink1 / blink2 —— 走公共的 ApplyReanimArtSwaps（必须与 PeaShooter 同名图尺寸一致）。
//   2) fire1 / fire2 —— 不替换定义里的任何图，而是**覆盖头顶后面那撮小叶子最上面的一支
//      （idle_headleaf_tip_top）**："背后的火"指的就是豌豆射手脑袋左上后方那一小块叶子
//      （不是底下的大叶子）。这两张 128x128 的火焰正是照着这条轨道的描点/缩放（0.555 倍）画的，
//      覆盖上去正好落在那一块，并且白拿这撮小叶子的摇摆动画；每帧在两张之间切换就是火苗跳动。
//      这条轨道属于 **head 实例**（帧区间 29..53），body 实例在这一层是空白帧，所以覆盖要挂在 head 上。
//      层级也正合适：head 实例挂在身体 anim_stem 上、在 body 的茎/前叶**之后**绘制，
//      而 headleaves 又排在 anim_face（脸）**之前** —— 于是火焰刚好是"脑袋后面烧、脸挡着前面"。
// 因此火焰图**不参与尺寸校验**（本来就不等于那片小叶子的 17x22），只要求带透明通道。
static bool sFirePeaShooterArtChecked = false;
static bool sFirePeaShooterArtApplied = false;
static Image* sFirePeaShooterFireImage[2] = { nullptr, nullptr };

// 火覆盖的那条轨道（脑袋后面那撮小叶子最上面的一支）：它同时充当火焰的定位锚点。
// 这一支的描点中心在 (16.7, 21.5)，于是 128x128 火焰的可见部分落在 (-5.8,12.9)-(27.0,37.3) ——
// 正好是"脑袋左上后方"那一块（换 2ndfarthest 会整体低 13 单位，贴在头下缘）。
static const char* FIRE_PEASHOOTER_FIRE_TRACK = "idle_headleaf_tip_top";

bool FirePeaShooterHasCustomArt()
{
    if (sFirePeaShooterArtChecked)
        return sFirePeaShooterArtApplied;
    sFirePeaShooterArtChecked = true;

    // 注意：PeaShooter.reanim 并不引用 PeaShooter_Lips，所以 FirePeaShooter_lips.png 没有可替换的目标，
    // 与原版 PeaShooter_Lips.png 一样是未使用素材。
    static const ReanimArtSwap aSwaps[] = {
        { "reanim/PEASHOOTER_HEAD",   "reanim/FIREPEASHOOTER_HEAD",   "IMAGE_FIREPEASHOOTER_HEAD" },
        { "reanim/PEASHOOTER_MOUTH",  "reanim/FIREPEASHOOTER_MOUTH",  "IMAGE_FIREPEASHOOTER_MOUTH" },
        { "reanim/PEASHOOTER_BLINK1", "reanim/FIREPEASHOOTER_BLINK1", "IMAGE_FIREPEASHOOTER_BLINK1" },
        { "reanim/PEASHOOTER_BLINK2", "reanim/FIREPEASHOOTER_BLINK2", "IMAGE_FIREPEASHOOTER_BLINK2" },
    };

    bool aApplied = ApplyReanimArtSwaps(
        ReanimationType::REANIM_FIRE_PEASHOOTER, aSwaps, LENGTH(aSwaps), "Fire Pea Shooter");

    if (aApplied)
    {
        static const char* aFirePaths[] = { "reanim/FIREPEASHOOTER_FIRE1", "reanim/FIREPEASHOOTER_FIRE2" };
        static const char* aFireNames[] = { "IMAGE_FIREPEASHOOTER_FIRE1", "IMAGE_FIREPEASHOOTER_FIRE2" };
        for (int i = 0; i < 2; i++)
        {
            SharedImageRef aImageRef = gSexyAppBase->GetSharedImage(aFirePaths[i]);
            MemoryImage* aImage = dynamic_cast<MemoryImage*>((Image*)aImageRef);
            if (aImage == nullptr)
            {
                TodTrace("Fire Pea Shooter fire art missing: %s", aFirePaths[i]);
                aApplied = false;   // 缺一张就整体回退，避免"只闪一半"
                break;
            }
            aImage->CommitBits();
            if (!aImage->mHasTrans && !aImage->mHasAlpha)
            {
                TodTrace("Fire Pea Shooter fire art has no transparency: %s", aFirePaths[i]);
                aApplied = false;
                break;
            }

            TodAddImageToMap(&aImageRef, aFireNames[i]);   // 交给资源管理器长期持有，避免被回收
            TodMarkImageForSanding(aImage);
            sFirePeaShooterFireImage[i] = aImage;
        }
    }

    if (!aApplied)
    {
        sFirePeaShooterFireImage[0] = nullptr;
        sFirePeaShooterFireImage[1] = nullptr;
    }

    sFirePeaShooterArtApplied = aApplied;
    return aApplied;
}

Image* FirePeaShooterFireImage(int theIndex)
{
    if (!FirePeaShooterHasCustomArt())
        return nullptr;
    return sFirePeaShooterFireImage[theIndex & 1];
}

void FirePeaShooterHideTracks(Reanimation* theReanim)
{
    if (theReanim == nullptr)
        return;

    // 火豌豆射手一律不要的六条"原版豌豆射手才有"的装饰轨道：
    //   - PeaShooter_eyebrow：新头本身没画眉毛，留着会多出一条原版的绿眉毛（与 1.5 发射手同款处理）
    //   - 头顶那撮小叶子里**除锚点（idle_headleaf_tip_top）以外**的五支：整撮都被火取代了，
    //     留着就是火里戳出来的几片绿叶（它们有的排在火之前、有的排在火之后，
    //     也就是有的会被火盖住、有的会盖在火上面）
    static const char* aHiddenTracks[] = {
        "PeaShooter_eyebrow",
        "idle_headleaf_farthest",
        "idle_headleaf_3rdfarthest",
        "idle_headleaf_2ndfarthest",
        "idle_headleaf_tip_bottom",
        "idle_headleaf_nearest",
    };

    for (size_t i = 0; i < LENGTH(aHiddenTracks); i++)
    {
        if (theReanim->TrackExists(aHiddenTracks[i]))
            theReanim->AssignRenderGroupToTrack(aHiddenTracks[i], RENDER_GROUP_HIDDEN);
    }
}

void FirePeaShooterApplyFireOverride(Reanimation* theReanim, int theFireIndex)
{
    if (theReanim == nullptr || !theReanim->TrackExists(FIRE_PEASHOOTER_FIRE_TRACK))
        return;

    // 覆盖的是"脑袋左上后方那撮小叶子"里最上面的一支：那支的叶子图被整体替换成火焰，
    // 位置/缩放/摇摆都跟着轨道走，并且沿用轨道原本的图层（在脸之前 → 火在脑袋背后）。
    theReanim->SetImageOverride(FIRE_PEASHOOTER_FIRE_TRACK, FirePeaShooterFireImage(theFireIndex));

    // 想让火再挪一点就改 FIRE_PEASHOOTER_FIRE_OFFSET_*：那两条轨道位移只作用在这条轨道上
    // （mShakeOverride 为 0，所以 Reanimation::Update 不会把 mShakeX/Y 随机覆盖掉）。
    ReanimatorTrackInstance* aTrackInstance = theReanim->GetTrackInstanceByName(FIRE_PEASHOOTER_FIRE_TRACK);
    aTrackInstance->mShakeX = FIRE_PEASHOOTER_FIRE_OFFSET_X;
    aTrackInstance->mShakeY = FIRE_PEASHOOTER_FIRE_OFFSET_Y;
}

// 究极电能星星果专用贴图：只换星形主体与两张眼睛图（叶/茎/嘴/笑保持原版）。
// 玩家若没打包这三张图，就回退到"杨桃贴图 + 电能蓝叠加"。
static bool sElectricStarfruitArtChecked = false;
static bool sElectricStarfruitArtApplied = false;

bool ElectricStarfruitHasCustomArt()
{
    if (sElectricStarfruitArtChecked)
        return sElectricStarfruitArtApplied;
    sElectricStarfruitArtChecked = true;

    static const ReanimArtSwap aSwaps[] = {
        { "reanim/STARFRUIT_BODY",  "reanim/ELECTRIC_STARFRUIT_BODY",  "IMAGE_REANIM_ELECTRIC_STARFRUIT_BODY" },
        { "reanim/STARFRUIT_EYES1", "reanim/ELECTRIC_STARFRUIT_EYES1", "IMAGE_REANIM_ELECTRIC_STARFRUIT_EYES1" },
        { "reanim/STARFRUIT_EYES2", "reanim/ELECTRIC_STARFRUIT_EYES2", "IMAGE_REANIM_ELECTRIC_STARFRUIT_EYES2" },
    };

    sElectricStarfruitArtApplied = ApplyReanimArtSwaps(
        ReanimationType::REANIM_ELECTRIC_STARFRUIT, aSwaps, LENGTH(aSwaps), "Electric Starfruit");
    return sElectricStarfruitArtApplied;
}

bool ElectricStarfruitUsesCustomArt()
{
    if (!ELECTRIC_STARFRUIT_USE_CUSTOM_ART)
        return false;
    return ElectricStarfruitHasCustomArt();
}

ReanimationType ElectricStarfruitReanimType()
{
    return ElectricStarfruitUsesCustomArt()
        ? ReanimationType::REANIM_ELECTRIC_STARFRUIT
        : ReanimationType::REANIM_STARFRUIT;
}

bool PlantFiresElectricChainProjectile(const Plant* thePlant)
{
    if (thePlant == nullptr)
        return false;

    return thePlant->mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA ||
           thePlant->mSeedType == SeedType::SEED_ELECTRIC_STARFRUIT;
}

// 魅惑大喷菇专用贴图：**只换脑袋一张**（reanim/HypnoFumeshroom_head.png，92x71，
// 与 reanim/FumeShroom_head.png 同尺寸），身体/喷口/尖端/眨眼全部沿用原版大喷菇。
// 玩家若没打包这张图，就整体回退成普通大喷菇的观感（HypnoFumeshroomReanimType() 返回 REANIM_FUMESHROOM）。
static bool sHypnoFumeshroomArtChecked = false;
static bool sHypnoFumeshroomArtApplied = false;

bool HypnoFumeshroomHasCustomArt()
{
    if (sHypnoFumeshroomArtChecked)
        return sHypnoFumeshroomArtApplied;
    sHypnoFumeshroomArtChecked = true;

    static const ReanimArtSwap aSwaps[] = {
        { "reanim/FUMESHROOM_HEAD", "reanim/HYPNOFUMESHROOM_HEAD", "IMAGE_REANIM_HYPNOFUMESHROOM_HEAD" },
    };

    sHypnoFumeshroomArtApplied = ApplyReanimArtSwaps(
        ReanimationType::REANIM_HYPNOSHROOM_FUME, aSwaps, LENGTH(aSwaps), "Hypno Fume-shroom");
    return sHypnoFumeshroomArtApplied;
}

bool HypnoFumeshroomUsesCustomArt()
{
    return HypnoFumeshroomHasCustomArt();
}

ReanimationType HypnoFumeshroomReanimType()
{
    return HypnoFumeshroomUsesCustomArt()
        ? ReanimationType::REANIM_HYPNOSHROOM_FUME
        : ReanimationType::REANIM_FUMESHROOM;
}

// GOTY @Patoke: 0x461483
void Plant::PlantInitialize(int theGridX, int theGridY, SeedType theSeedType, SeedType theImitaterType)
{
    // 必须在下面 AddReanimation() 之前换好贴图：Atlas 是在第一次初始化该类型动画时按当时的贴图建好的
    ReanimationType aReanimType = GetPlantDefinition(theSeedType).mReanimationType;
    if (theSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA)
        aReanimType = ElectricGatlingReanimType();
    else if (theSeedType == SeedType::SEED_ELECTRIC_STARFRUIT)
        aReanimType = ElectricStarfruitReanimType();
    else if (theSeedType == SeedType::SEED_SNOW_GATLING_PEA)
        aReanimType = SnowGatlingReanimType();
    else if (theSeedType == SeedType::SEED_FIRE_GATLING_PEA)
        aReanimType = FireGatlingReanimType();
    else if (theSeedType == SeedType::SEED_LASER_PEA)
        aReanimType = LaserPeaReanimType();
    else if (theSeedType == SeedType::SEED_HYPNOSHROOM_FUME)
        aReanimType = HypnoFumeshroomReanimType();

    mPlantCol = theGridX;
    mRow = theGridY;
    if (mBoard)
    {
        mX = mBoard->GridToPixelX(theGridX, theGridY);
        mY = mBoard->GridToPixelY(theGridX, theGridY);
    }
    mAnimCounter = 0;
    mAnimPing = true;
    mFrame = 0;
    mShootingCounter = 0;
    mCarrotVolleyShotsFired = 0;
    mTorchwoodPeaCount = 0;
    mShakeOffsetX = 0.0f;
    mShakeOffsetY = 0.0f;
    mFrameLength = RandRangeInt(12, 18);
    mTargetX = -1;
    mTargetY = -1;
    mStartRow = mRow;
    mNumFrames = 5;
    mState = PlantState::STATE_NOTREADY;
    mDead = false;
    mSquished = false;
    mSeedType = theSeedType;
    mImitaterType = theImitaterType;
    mPlantHealth = 300;
    mDoSpecialCountdown = 0;
    mDisappearCountdown = 200;
    mStateCountdown = 0;
    mParticleID = ParticleSystemID::PARTICLESYSTEMID_NULL;
    mBodyReanimID = ReanimationID::REANIMATIONID_NULL;
    mHeadReanimID = ReanimationID::REANIMATIONID_NULL;
    mHeadReanimID2 = ReanimationID::REANIMATIONID_NULL;
    mHeadReanimID3 = ReanimationID::REANIMATIONID_NULL;
    mBlinkReanimID = ReanimationID::REANIMATIONID_NULL;
    mLightReanimID = ReanimationID::REANIMATIONID_NULL;
    mSleepingReanimID = ReanimationID::REANIMATIONID_NULL;
    mEliteSunReanimID = ReanimationID::REANIMATIONID_NULL;
    mTravelPuffLReanimID = ReanimationID::REANIMATIONID_NULL;
    mTravelPuffRReanimID = ReanimationID::REANIMATIONID_NULL;
    mPuffLShootCounter = 0;
    mPuffRShootCounter = 0;
    mBlinkCountdown = 0;
    mRecentlyEatenCountdown = 0;
    mGatlingScatterCountdown = 0;
    mGatlingScatterChance = 3;
    mTallnutCounterCooldown = 0;
    mUmbrellaRegenCountdown = UMBRELLA_REGEN_COOLDOWN;
    mEatenFlashCountdown = 0;
    mBeghouledFlashCountdown = 0;
    mWidth = 80;
    mHeight = 80;
    memset(mMagnetItems, 0, sizeof(mMagnetItems));
    const PlantDefinition& aPlantDef = GetPlantDefinition(theSeedType);
    mIsAsleep = false;
    mWakeUpCounter = 0;
    mOnBungeeState = PlantOnBungeeState::NOT_ON_BUNGEE;
    mPottedPlantIndex = -1;
    mLaunchRate = aPlantDef.mLaunchRate;
    mScaredyShroomLaunchRate = 150;
    mSubclass = aPlantDef.mSubClass;
    mRenderOrder = CalcRenderOrder();
    // 精英豌豆射手：只有豌豆射手与双发射手各有 20% 概率是"精英"（淡蓝 + 日光 + 波浪散射）。
    // 风神豌豆射手**明确不参与**：它不做首发大豌豆、也不做精英掷骰，
    // 每一发都是同样的 40 伤害风神豌豆 + 击退（防回归断言见 scripts/check-wind-peashooter.ps1）。
    mIsElite = ((theSeedType == SeedType::SEED_PEASHOOTER || theSeedType == SeedType::SEED_REPEATER) && Sexy::Rand(100) < 20);
    mHasFiredFirstPea = false;
    mPeater15DoubleShot = false;
    mPeater15UpgradeCountdown = 0;   // 非 1.5 发射手保持 0；1.5 发射手在下面按种子置为升级等待帧数
    mBonkPunchCount = 0;
    mBonkUppercutCount = 0;
    mLaserBeanChargeTicks = 0;
    mLaserBeanBoostTicks = 0;
    mLightningReedChainAttack = false;

    Reanimation* aBodyReanim = nullptr;
    if (aReanimType != ReanimationType::REANIM_NONE)
    {
        float aOffsetY = PlantDrawHeightOffset(mBoard, this, mSeedType, mPlantCol, mRow);
        aBodyReanim = mApp->AddReanimation(0.0f, aOffsetY, mRenderOrder + 1, aReanimType);
        aBodyReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
        aBodyReanim->mAnimRate = RandRangeFloat(10.0f, 15.0f);

        if (aBodyReanim->TrackExists("anim_idle"))
            aBodyReanim->SetFramesForLayer("anim_idle");

        if (mApp->IsWallnutBowlingLevel() && aBodyReanim->TrackExists("_ground"))
        {
            aBodyReanim->SetFramesForLayer("_ground");
            if (mSeedType == SeedType::SEED_WALLNUT || mSeedType == SeedType::SEED_EXPLODE_O_NUT)
                aBodyReanim->mAnimRate = RandRangeFloat(12.0f, 18.0f);
            else if (mSeedType == SeedType::SEED_GIANT_WALLNUT)
                aBodyReanim->mAnimRate = RandRangeFloat(6.0f, 10.0f);
        }

        aBodyReanim->mIsAttachment = true;
        mBodyReanimID = mApp->ReanimationGetID(aBodyReanim);
        mBlinkCountdown = 400 + Sexy::Rand(400);
    }

    if (IsNocturnal(mSeedType) && mBoard && !mBoard->StageIsNight())
        SetSleeping(true);

    if (mLaunchRate > 0)
    {
        if (MakesSun())
            mLaunchCounter = RandRangeInt(300, mLaunchRate / 2);
        else
            mLaunchCounter = RandRangeInt(0, mLaunchRate);
    }
    else
        mLaunchCounter = 0;

    switch (theSeedType)
    {
    case SeedType::SEED_SPORESHROOM:
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 30.0f;
            aBodyReanim->SetFramesForLayer("anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_POISON_PEASHOOTER:
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 30.0f;
            aBodyReanim->SetFramesForLayer("anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_COCONUT_CANNON:
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 30.0f;
            aBodyReanim->SetFramesForLayer("anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_LOTUS_POD:
        mPlantHealth = 750;
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 25.0f;
            aBodyReanim->SetFramesForLayer(mBoard && mBoard->IsPoolSquare(mPlantCol, mRow)
                ? "anim_water" : "anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_CARROTILLERY:
        mPlantHealth = 750;
        mTargetZombieID = ZombieID::ZOMBIEID_NULL;
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 30.0f;
            aBodyReanim->SetFramesForLayer("anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_OAK_ARCHER:
        mPlantHealth = 900;
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 30.0f;
            aBodyReanim->SetFramesForLayer("anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_BONK_CHOY:
        mPlantHealth = 900;
        mLaunchCounter = 0;
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 30.0f;
            aBodyReanim->SetFramesForLayer("anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_BLOOMERANG:
        mPlantHealth = 900;
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 30.0f;
            aBodyReanim->SetFramesForLayer(mBoard && mBoard->IsPoolSquare(mPlantCol, mRow)
                ? "anim_water" : "anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_LIGHTNING_REED:
        mLightningReedChainAttack = false;
        mPlantHealth = 900;
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 30.0f;
            aBodyReanim->SetFramesForLayer(mBoard && mBoard->IsPoolSquare(mPlantCol, mRow)
                ? "anim_water" : "anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_LASER_BEAN:
        mPlantHealth = 900;
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 30.0f;
            aBodyReanim->SetFramesForLayer("anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_PEPPER_PULT:
        mPlantHealth = 750;
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = 30.0f;
            aBodyReanim->SetFramesForLayer(mBoard && mBoard->IsPoolSquare(mPlantCol, mRow)
                ? "anim_water" : "anim_idle");
        }
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_CELERY_STALKER:
        mPlantHealth = 3000;
        if (IsInPlay())
        {
            mState = PlantState::STATE_CELERY_LOWERING;
            mStateCountdown = 107; // 32 PAM frames at 30 FPS on a 100 Hz game clock.
            PlayBodyReanim("anim_down", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
        }
        else
        {
            mState = PlantState::STATE_READY;
            if (aBodyReanim)
            {
                aBodyReanim->mAnimRate = 30.0f;
                aBodyReanim->SetFramesForLayer("anim_idle");
            }
        }
        break;
    case SeedType::SEED_BLOVER:
    {
        mDoSpecialCountdown = 50;

        if (IsInPlay())
        {
            aBodyReanim->SetFramesForLayer("anim_blow");
            aBodyReanim->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;
            aBodyReanim->mAnimRate = 20.0f;
        }
        else
        {
            aBodyReanim->SetFramesForLayer("anim_idle");
            aBodyReanim->mAnimRate = 10.0f;
        }

        break;
    }
    case SeedType::SEED_PEASHOOTER:
    case SeedType::SEED_SNOWPEA:
    case SeedType::SEED_REPEATER:
    case SeedType::SEED_LEFTPEATER:
    case SeedType::SEED_GATLINGPEA:
    case SeedType::SEED_PEATER_1_5:
    case SeedType::SEED_ELECTRIC_GATLING_PEA:
    case SeedType::SEED_SNOW_GATLING_PEA:
    case SeedType::SEED_FIRE_PEASHOOTER:
    case SeedType::SEED_FIRE_GATLING_PEA:
    case SeedType::SEED_LASER_PEA:
    case SeedType::SEED_WIND_PEASHOOTER:
        if (aBodyReanim)
        {
            aBodyReanim->mAnimRate = RandRangeFloat(15.0f, 20.0f);
            Reanimation* aHeadReanim = mApp->AddReanimation(0.0f, 0.0f, mRenderOrder + 2, aReanimType);
            aHeadReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
            aHeadReanim->mAnimRate = aBodyReanim->mAnimRate;
            aHeadReanim->SetFramesForLayer("anim_head_idle");
            mHeadReanimID = mApp->ReanimationGetID(aHeadReanim);

            if (aBodyReanim->TrackExists("anim_stem"))
                aHeadReanim->AttachToAnotherReanimation(aBodyReanim, "anim_stem");
            else if (aBodyReanim->TrackExists("anim_idle"))
                aHeadReanim->AttachToAnotherReanimation(aBodyReanim, "anim_idle");

            // 火豌豆射手：脑袋后面那撮小叶子换成火焰
            // （FirePeaShooter_fire1/fire2 交替覆盖 idle_headleaf_2ndfarthest），
            // 并去掉原版才有的眉毛与那撮叶子里除锚点以外的几支。
            // 火焰挂在 **head 实例** 上：headleaves 只在这一层（帧 29..53）有数据。
            // 这里先按第 0 张铺一次，保证种下的第一帧就有火；之后每帧由 Plant::Update 切换。
            if (mSeedType == SeedType::SEED_FIRE_PEASHOOTER)
            {
                FirePeaShooterHideTracks(aBodyReanim);
                FirePeaShooterHideTracks(aHeadReanim);
                FirePeaShooterApplyFireOverride(aHeadReanim, 0);
            }

            // 究极电能机枪射手：贴图 = 机枪射手，但"主体 + 枪管变成电能白、底下（叶/茎）与头盔不变"。
            // body 实例只播 anim_idle（叶/茎），天然保持原色；着色只作用于 head 实例，由
            // Plant::UpdateReanimColor 每帧在 PropogateColorToAttachments() 之后施加（那里同时把
            // 头盔的两条豁免标志置位，因此这里不需要任何一次性初始化）。
            // 见 docs/superpowers/specs/2026-09-12-electric-gatling-pea-design.md

            if (mSeedType == SeedType::SEED_PEATER_1_5)
            {
                // 1.5 发射手：贴图 = 去掉眉毛的双发射手（眉毛是头部 reanim 的独立轨道）
                if (aBodyReanim->TrackExists("PeaShooter_eyebrow"))
                    aBodyReanim->AssignRenderGroupToTrack("PeaShooter_eyebrow", RENDER_GROUP_HIDDEN);
                if (aHeadReanim->TrackExists("PeaShooter_eyebrow"))
                    aHeadReanim->AssignRenderGroupToTrack("PeaShooter_eyebrow", RENDER_GROUP_HIDDEN);

                // 种下 15 秒后可以点击免费升级为双发射手
                mPeater15UpgradeCountdown = PEATER_1_5_UPGRADE_DELAY;
            }

            // 激光豌豆：身体/头部/头盔沿用机枪射手，但只画**一根枪管、一张嘴** ——
            // 隐藏机枪射手多出来的三条枪管轨道与枪口叠加层（贴图替换见 LaserPeaHasCustomArt），
            // 并把留下的那根枪管往前挪 LASER_PEA_BARREL_OFFSET_X（与光束起点同一个数）。
            if (mSeedType == SeedType::SEED_LASER_PEA)
            {
                LaserPeaHideExtraTracks(aBodyReanim);
                LaserPeaHideExtraTracks(aHeadReanim);
                LaserPeaShiftBarrel(aHeadReanim);
            }
        }
        break;
    case SeedType::SEED_SPLITPEA:
    {
        TOD_ASSERT(aBodyReanim);

        aBodyReanim->mAnimRate = RandRangeFloat(15.0f, 20.0f);
        Reanimation* aHeadReanim1 = mApp->AddReanimation(0.0f, 0.0f, mRenderOrder + 2, aPlantDef.mReanimationType);
        aHeadReanim1->mLoopType = ReanimLoopType::REANIM_LOOP;
        aHeadReanim1->mAnimRate = aBodyReanim->mAnimRate;
        aHeadReanim1->SetFramesForLayer("anim_head_idle");
        aHeadReanim1->AttachToAnotherReanimation(aBodyReanim, "anim_idle");
        mHeadReanimID = mApp->ReanimationGetID(aHeadReanim1);

        Reanimation* aHeadReanim2 = mApp->AddReanimation(0.0f, 0.0f, mRenderOrder + 2, aPlantDef.mReanimationType);
        aHeadReanim2->mLoopType = ReanimLoopType::REANIM_LOOP;
        aHeadReanim2->mAnimRate = aBodyReanim->mAnimRate;
        aHeadReanim2->SetFramesForLayer("anim_splitpea_idle");
        aHeadReanim2->AttachToAnotherReanimation(aBodyReanim, "anim_idle");
        mHeadReanimID2 = mApp->ReanimationGetID(aHeadReanim2);

        break;
    }
    case SeedType::SEED_THREEPEATER:
    case SeedType::SEED_THREE_GATLING_PEA:
    {
        TOD_ASSERT(aBodyReanim);

        aBodyReanim->mAnimRate = RandRangeFloat(15.0f, 20.0f);
        Reanimation* aHeadReanim1 = mApp->AddReanimation(0.0f, 0.0f, mRenderOrder + 2, aPlantDef.mReanimationType);
        aHeadReanim1->mLoopType = ReanimLoopType::REANIM_LOOP;
        aHeadReanim1->mAnimRate = aBodyReanim->mAnimRate;
        aHeadReanim1->SetFramesForLayer("anim_head_idle1");
        aHeadReanim1->AttachToAnotherReanimation(aBodyReanim, "anim_head1");
        mHeadReanimID = mApp->ReanimationGetID(aHeadReanim1);

        Reanimation* aHeadReanim2 = mApp->AddReanimation(0.0f, 0.0f, mRenderOrder + 2, aPlantDef.mReanimationType);
        aHeadReanim2->mLoopType = ReanimLoopType::REANIM_LOOP;
        aHeadReanim2->mAnimRate = aBodyReanim->mAnimRate;
        aHeadReanim2->SetFramesForLayer("anim_head_idle2");
        aHeadReanim2->AttachToAnotherReanimation(aBodyReanim, "anim_head2");
        mHeadReanimID2 = mApp->ReanimationGetID(aHeadReanim2);

        Reanimation* aHeadReanim3 = mApp->AddReanimation(0.0f, 0.0f, mRenderOrder + 2, aPlantDef.mReanimationType);
        aHeadReanim3->mLoopType = ReanimLoopType::REANIM_LOOP;
        aHeadReanim3->mAnimRate = aBodyReanim->mAnimRate;
        aHeadReanim3->SetFramesForLayer("anim_head_idle3");
        aHeadReanim3->AttachToAnotherReanimation(aBodyReanim, "anim_head3");
        mHeadReanimID3 = mApp->ReanimationGetID(aHeadReanim3);

        break;
    }
    case SeedType::SEED_FUMESHROOM_GROUP:
    {
        // 大喷菇群：中间大喷菇（body）+ 左右各一只原版大小的小喷菇（独立 reanim，世界坐标）
        // 图层：左小喷菇在大喷菇之上（renderOrder 高于植物本体），右小喷菇在大喷菇之下（低于本体）
        // 注意：植物 reanim 原点 = 格左上 (mX, mY) + 动画数据内部偏移，以下常量为视觉调参点
        mPlantHealth = 300;
        if (aBodyReanim)
        {
            Reanimation* aPuffL = mApp->AddReanimation(mX - FUME_GROUP_PUFF_OFFSET_X, mY + FUME_GROUP_PUFF_OFFSET_Y, mRenderOrder + 2, ReanimationType::REANIM_PUFFSHROOM);
            aPuffL->mLoopType = ReanimLoopType::REANIM_LOOP;
            aPuffL->mAnimRate = aBodyReanim->mAnimRate;
            if (aPuffL->TrackExists("anim_idle"))
                aPuffL->SetFramesForLayer("anim_idle");
            aPuffL->OverrideScale(1.0f, 1.0f);   // 原版大小
            mTravelPuffLReanimID = mApp->ReanimationGetID(aPuffL);

            Reanimation* aPuffR = mApp->AddReanimation(mX + FUME_GROUP_PUFF_OFFSET_X, mY + FUME_GROUP_PUFF_OFFSET_Y, mRenderOrder - 1, ReanimationType::REANIM_PUFFSHROOM);
            aPuffR->mLoopType = ReanimLoopType::REANIM_LOOP;
            aPuffR->mAnimRate = aBodyReanim->mAnimRate;
            if (aPuffR->TrackExists("anim_idle"))
                aPuffR->SetFramesForLayer("anim_idle");
            aPuffR->OverrideScale(1.0f, 1.0f);   // 原版大小
            mTravelPuffRReanimID = mApp->ReanimationGetID(aPuffR);
        }
        mPuffLShootCounter = 10;   // 与中间头错开相位
        mPuffRShootCounter = 20;
        break;
    }
    case SeedType::SEED_HYPNOSHROOM_FUME:
    {
        // 魅惑大喷菇：只有中间那个大喷菇头，**没有**左右两只小喷菇
        //（这正是它与大喷菇群的区别），所以这里不建任何子 reanim。
        mPlantHealth = 300;
        break;
    }
    case SeedType::SEED_WALLNUT:
        mPlantHealth = 4000;
        mBlinkCountdown = 1000 + Sexy::Rand(1000);
        break;
    case SeedType::SEED_EXPLODE_O_NUT:
        mPlantHealth = 4000;
        mBlinkCountdown = 1000 + Sexy::Rand(1000);
        aBodyReanim->mColorOverride = Color(255, 64, 64);
        break;
    case SeedType::SEED_GIANT_WALLNUT:
        mPlantHealth = 32000;   // 巨大坚果（旅行红卡）：32000 生命
        mBlinkCountdown = 1000 + Sexy::Rand(1000);
        break;
    case SeedType::SEED_TALLNUT:
        mPlantHealth = 8000;
        mHeight = 80;
        mBlinkCountdown = 1000 + Sexy::Rand(1000);
        break;
    case SeedType::SEED_GARLIC:
        TOD_ASSERT(aBodyReanim);
        mPlantHealth = 400;
        aBodyReanim->SetTruncateDisappearingFrames();
        break;
    case SeedType::SEED_GOLD_MAGNET:
        TOD_ASSERT(aBodyReanim);
        aBodyReanim->SetTruncateDisappearingFrames();
        break;
    case SeedType::SEED_IMITATER:
        TOD_ASSERT(aBodyReanim);
        aBodyReanim->mAnimRate = RandRangeFloat(25.0f, 30.0f);
        mStateCountdown = 200;
        break;
    case SeedType::SEED_CHERRYBOMB:
    case SeedType::SEED_JALAPENO:
    {
        TOD_ASSERT(aBodyReanim);

        if (IsInPlay())
        {
            mDoSpecialCountdown = 100;

            aBodyReanim->SetFramesForLayer("anim_explode");
            aBodyReanim->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;

            mApp->PlayFoley(FoleyType::FOLEY_REVERSE_EXPLOSION);
        }

        break;
    }
    case SeedType::SEED_POTATOMINE:
    {
        TOD_ASSERT(aBodyReanim);

        aBodyReanim->mAnimRate = 12.0f;

        if (IsInPlay())
        {
            aBodyReanim->AssignRenderGroupToTrack("anim_glow", RENDER_GROUP_HIDDEN);
            mStateCountdown = 150;
        }
        else
        {
            aBodyReanim->SetFramesForLayer("anim_armed");
            mState = PlantState::STATE_POTATO_ARMED;
        }

        break;
    }
    case SeedType::SEED_GRAVEBUSTER:
    {
        TOD_ASSERT(aBodyReanim);

        if (IsInPlay())
        {
            aBodyReanim->SetFramesForLayer("anim_land");
            aBodyReanim->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;

            mState = PlantState::STATE_GRAVEBUSTER_LANDING;
            mApp->PlayFoley(FoleyType::FOLEY_GRAVEBUSTERCHOMP);
        }

        break;
    }
    case SeedType::SEED_SUNSHROOM:
    {
        TOD_ASSERT(aBodyReanim);

        aBodyReanim->mFrameBasePose = 6;

        if (IsInPlay())
        {
            mX += Sexy::Rand(10) - 5;
            mY += Sexy::Rand(10) - 5;
        }
        else if (mIsAsleep)
            aBodyReanim->SetFramesForLayer("anim_bigsleep");
        else
            aBodyReanim->SetFramesForLayer("anim_bigidle");

        mState = PlantState::STATE_SUNSHROOM_SMALL;
        mStateCountdown = 12000;

        break;
    }
    case SeedType::SEED_PUFFSHROOM:
    case SeedType::SEED_SEASHROOM:
        if (IsInPlay())
        {
            mX += Sexy::Rand(10) - 5;
            mY += Sexy::Rand(6) - 3;
        }
        break;
    case SeedType::SEED_PUMPKINSHELL:
    {
        mPlantHealth = 4000;
        mWidth = 120;
        mPumpkinRegenCountdown = PUMPKIN_HEAL_COOLDOWN;

        TOD_ASSERT(aBodyReanim);
        aBodyReanim->AssignRenderGroupToTrack("Pumpkin_back", 1);
        break;
    }
    case SeedType::SEED_CHOMPER:
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_PLANTERN:
    {
        mStateCountdown = 50;

        if (!IsOnBoard() || mApp->mGameMode != GameMode::GAMEMODE_CHALLENGE_ZEN_GARDEN)
        {
            AddAttachedParticle(mX + 40, mY + 40, static_cast<int>(RenderLayer::RENDER_LAYER_FOG) + 1, ParticleEffect::PARTICLE_LANTERN_SHINE);
        }
        if (IsInPlay())
        {
            mApp->PlaySample(Sexy::SOUND_PLANTERN);
        }
        
        break;
    }
    case SeedType::SEED_TORCHWOOD:
        break;
    case SeedType::SEED_MARIGOLD:
        TOD_ASSERT(aBodyReanim);
        aBodyReanim->mAnimRate = RandRangeFloat(15.0f, 20.0f);
        break;
    case SeedType::SEED_CACTUS:
    case SeedType::SEED_GATLING_CACTUS:
        mState = PlantState::STATE_CACTUS_LOW;
        break;
    case SeedType::SEED_INSTANT_COFFEE:
        mDoSpecialCountdown = 100;
        break;
    case SeedType::SEED_SCAREDYSHROOM:
        mState = PlantState::STATE_READY;
        break;
    case SeedType::SEED_COBCANNON:
        if (IsInPlay())
        {
            mState = PlantState::STATE_COBCANNON_ARMING;
            mStateCountdown = 500;

            TOD_ASSERT(aBodyReanim);
            aBodyReanim->SetFramesForLayer("anim_unarmed_idle");
        }
        break;
    case SeedType::SEED_KERNELPULT:
        TOD_ASSERT(aBodyReanim);
        aBodyReanim->AssignRenderGroupToPrefix("Cornpult_butter", RENDER_GROUP_HIDDEN);
        break;
    case SeedType::SEED_MAGNETSHROOM:
        TOD_ASSERT(aBodyReanim);
        aBodyReanim->SetTruncateDisappearingFrames();
        break;
    case SeedType::SEED_SPIKEROCK:
        mPlantHealth = 450;
        TOD_ASSERT(aBodyReanim);
        break;
    case SeedType::SEED_SPROUT:
        break;
    case SeedType::SEED_FLOWERPOT:
        if (IsInPlay())
        {
            mState = PlantState::STATE_FLOWERPOT_INVULNERABLE;
            mStateCountdown = 100;
        }
        break;
    case SeedType::SEED_LILYPAD:
        if (IsInPlay())
        {
            mState = PlantState::STATE_LILYPAD_INVULNERABLE;
            mStateCountdown = 100;
        }
        break;
    case SeedType::SEED_TANGLEKELP:
        TOD_ASSERT(aBodyReanim);
        aBodyReanim->SetTruncateDisappearingFrames();
    default:
        break;
    }
    
    if ((mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_BIG_TIME) &&
        (theSeedType == SeedType::SEED_WALLNUT || theSeedType == SeedType::SEED_SUNFLOWER || theSeedType == SeedType::SEED_MARIGOLD))
    {
        mPlantHealth *= 2;
    }
    mPlantMaxHealth = mPlantHealth;

    if (mSeedType != SeedType::SEED_FLOWERPOT && IsOnBoard())
    {
        TOD_ASSERT(mBoard);
        Plant* aFlowerPot = mBoard->GetFlowerPotAt(mPlantCol, mRow);
        if (aFlowerPot)
            mApp->ReanimationGet(aFlowerPot->mBodyReanimID)->mAnimRate = 0.0f;
    }

    if (mIsElite)
    {
        Reanimation* aSunReanim = mApp->AddReanimation(mX + 56.0f, mY + 48.0f, mRenderOrder + 2, ReanimationType::REANIM_SUN);
        aSunReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
        aSunReanim->mAnimRate = 6.0f;
        aSunReanim->OverrideScale(0.5f, 0.5f);
        mEliteSunReanimID = mApp->ReanimationGetID(aSunReanim);
    }
}

int Plant::CalcRenderOrder()
{
    PLANT_ORDER anOrder = PLANT_ORDER::PLANT_ORDER_NORMAL;
    RenderLayer aLayer = RenderLayer::RENDER_LAYER_PLANT;

    SeedType aSeedType = mSeedType;
    if (mSeedType == SeedType::SEED_IMITATER && mImitaterType != SeedType::SEED_NONE)
        aSeedType = mImitaterType;

    if (mApp->IsWallnutBowlingLevel())
    {
        aLayer = RenderLayer::RENDER_LAYER_PROJECTILE;
    }
    else if (aSeedType == SeedType::SEED_PUMPKINSHELL)
    {
        anOrder = PLANT_ORDER::PLANT_ORDER_PUMPKIN;
    }
    else if (IsFlying(aSeedType))
    {
        anOrder = PLANT_ORDER::PLANT_ORDER_FLYER;
    }
    else if (aSeedType == SeedType::SEED_FLOWERPOT || (aSeedType == SeedType::SEED_LILYPAD && mApp->mGameMode != GameMode::GAMEMODE_CHALLENGE_ZEN_GARDEN))
    {
        anOrder = PLANT_ORDER::PLANT_ORDER_LILYPAD;
    }

    return Board::MakeRenderOrder(aLayer, mRow, anOrder * 5 - mX + 800);
}

void Plant::SetSleeping(bool theIsAsleep)
{
    if (mIsAsleep == theIsAsleep || NotOnGround())
        return;

    mIsAsleep = theIsAsleep;
    if (theIsAsleep)
    {
        float aPosX = mX + 50.0f;
        float aPosY = mY + 40.0f;
        if (mSeedType == SeedType::SEED_FUMESHROOM || mSeedType == SeedType::SEED_HYPNOSHROOM_FUME)
            aPosX += 12.0f;
        else if (mSeedType == SeedType::SEED_SCAREDYSHROOM)
            aPosY -= 20.0f;
        else if (mSeedType == SeedType::SEED_GLOOMSHROOM)
            aPosY -= 12.0f;

        Reanimation* aSleepReanim = mApp->AddReanimation(aPosX, aPosY, mRenderOrder + 2, ReanimationType::REANIM_SLEEPING);
        aSleepReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
        aSleepReanim->mAnimRate = RandRangeFloat(6.0f, 8.0f);
        aSleepReanim->mAnimTime = RandRangeFloat(0.0f, 0.9f);
        mSleepingReanimID = mApp->ReanimationGetID(aSleepReanim);
    }
    else
    {
        mApp->RemoveReanimation(mSleepingReanimID);
        mSleepingReanimID = ReanimationID::REANIMATIONID_NULL;
    }

    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    if (theIsAsleep)
    {
        if (!IsInPlay() && mSeedType == SeedType::SEED_SUNSHROOM)
        {
            aBodyReanim->SetFramesForLayer("anim_bigsleep");
        }
        else if (aBodyReanim->TrackExists("anim_sleep"))
        {
            float aAnimTime = aBodyReanim->mAnimTime;
            aBodyReanim->StartBlend(20);
            aBodyReanim->SetFramesForLayer("anim_sleep");
            aBodyReanim->mAnimTime = aAnimTime;
        }
        else
        {
            aBodyReanim->mAnimRate = 1.0f;
        }

        EndBlink();
    }
    else
    {
        if (!IsInPlay() && mSeedType == SeedType::SEED_SUNSHROOM)
        {
            aBodyReanim->SetFramesForLayer("anim_bigidle");
        }
        else if (aBodyReanim->TrackExists("anim_idle"))
        {
            float aAnimTime = aBodyReanim->mAnimTime;
            aBodyReanim->StartBlend(20);
            aBodyReanim->SetFramesForLayer("anim_idle");
            aBodyReanim->mAnimTime = aAnimTime;
        }

        if (aBodyReanim->mAnimRate < 2.0f && IsInPlay())
            aBodyReanim->mAnimRate = RandRangeFloat(10.0f, 15.0f);
    }
}

int Plant::GetDamageRangeFlags(PlantWeapon thePlantWeapon)
{
    switch (mSeedType)
    {
    case SeedType::SEED_BLOOMERANG:
        return 3; // The returning blade can strike ground and flying zombies.
    case SeedType::SEED_LIGHTNING_REED:
    case SeedType::SEED_LASER_BEAN:
        return 3;
    case SeedType::SEED_CACTUS:
        return thePlantWeapon == PlantWeapon::WEAPON_SECONDARY ? 1 : 2;
    case SeedType::SEED_GATLING_CACTUS:
        // 主武器只负责"发现空中目标"：UpdateCactus 用 FindTargetZombie(WEAPON_PRIMARY)
        // 决定要不要长高，所以它只认飞行单位，本身不参与伤害。
        if (thePlantWeapon == PlantWeapon::WEAPON_PRIMARY)
        {
            return 2;  // DAMAGES_FLYING
        }
        // 真正打出去的尖刺（普攻四连发与大招散射都走 WEAPON_SECONDARY）：
        // 没长高之前只能打地面 —— 空中目标要等它长到 STATE_CACTUS_HIGH 才够得着；
        // 长高之后地面/空中通吃。
        return mState == PlantState::STATE_CACTUS_HIGH ? 3 : 1;
    case SeedType::SEED_CHERRYBOMB:
    case SeedType::SEED_JALAPENO:
    case SeedType::SEED_COBCANNON:
    case SeedType::SEED_COCONUT_CANNON:
    case SeedType::SEED_DOOMSHROOM:
        return 127;
    case SeedType::SEED_MELONPULT:
    case SeedType::SEED_CABBAGEPULT:
    case SeedType::SEED_KERNELPULT:
    case SeedType::SEED_WINTERMELON:
    case SeedType::SEED_CARROTILLERY:
    case SeedType::SEED_PEPPER_PULT:
        return 13;
    case SeedType::SEED_POTATOMINE:
        return 77;
    case SeedType::SEED_SQUASH:
        return 13;
    case SeedType::SEED_PUFFSHROOM:
    case SeedType::SEED_SEASHROOM:
    case SeedType::SEED_FUMESHROOM:
    case SeedType::SEED_FUMESHROOM_GROUP:
    case SeedType::SEED_HYPNOSHROOM_FUME:
    case SeedType::SEED_GLOOMSHROOM:
    case SeedType::SEED_CHOMPER:
        return 9;
    case SeedType::SEED_CATTAIL:
        return 11;
    case SeedType::SEED_TANGLEKELP:
        return 5;
    case SeedType::SEED_GIANT_WALLNUT:
        return 17;
    default:
        return 1;
    }
}

bool Plant::IsOnHighGround()
{
    return mBoard && mBoard->mGridSquareType[mPlantCol][mRow] == GridSquareType::GRIDSQUARE_HIGH_GROUND;
}

void Plant::SpikeRockTakeDamage()
{
    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);

    SpikeweedAttack();

    mPlantHealth -= 50;
    if (mPlantHealth <= 300)
    {
        aBodyReanim->AssignRenderGroupToTrack("bigspike3", RENDER_GROUP_HIDDEN);
    }
    if (mPlantHealth <= 150)
    {
        aBodyReanim->AssignRenderGroupToTrack("bigspike2", RENDER_GROUP_HIDDEN);
    }
    if (mPlantHealth <= 0)
    {
        mApp->PlayFoley(FoleyType::FOLEY_SQUISH);
        Die();
    }
}

bool Plant::IsSpiky()
{
    return mSeedType == SeedType::SEED_SPIKEWEED || mSeedType == SeedType::SEED_SPIKEROCK;
}

void Plant::DoRowAreaDamage(int theDamage, unsigned int theDamageFlags)
{
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    Rect aAttackRect = GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);

    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        int aDiffY = (aZombie->mZombieType == ZombieType::ZOMBIE_BOSS) ? 0 : (aZombie->mRow - mRow);
        if (mSeedType == SeedType::SEED_GLOOMSHROOM)
        {
            if (aDiffY < -1 || aDiffY > 1)
                continue;
        }
        else if (aDiffY)
            continue;

        if (aZombie->mOnHighGround == IsOnHighGround() && aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            Rect aZombieRect = aZombie->GetZombieRect();
            if (GetRectOverlap(aAttackRect, aZombieRect) > 0)
            {
                int aDamage = theDamage;
                if ((aZombie->mZombieType == ZombieType::ZOMBIE_ZAMBONI || aZombie->mZombieType == ZombieType::ZOMBIE_CATAPULT) &&
                    (TestBit(theDamageFlags, DamageFlags::DAMAGE_SPIKE)))
                {
                    aDamage = 1800;

                    if (mSeedType == SeedType::SEED_SPIKEROCK)
                    {
                        SpikeRockTakeDamage();
                    }
                    else
                    {
                        Die();
                    }
                }

                aZombie->TakeDamage(aDamage, theDamageFlags);
                mApp->PlayFoley(FoleyType::FOLEY_SPLAT);

                if (mSeedType == SeedType::SEED_GLOOMSHROOM)
                {
                    int aZombieCol = mBoard->PixelToGridX(aZombie->mX, aZombie->mY);
                    if ((aZombieCol == mPlantCol || aZombieCol == mPlantCol + 1) && Sexy::Rand(2) == 0)
                        aZombie->KnockBack(GLOOM_KNOCKBACK);
                }
            }
        }
    }
}

// 魅惑大喷菇的魅惑判定（由 Fire() 在"这一团烟刚打完"之后调用）。
//
// 判定口径与 DoRowAreaDamage 完全一致（本行 / 攻击矩形重叠 / 高地一致 / EffectedByDamage），
// 只是把"造成伤害"换成"掷一次骰后集体魅惑"：
//   - 骰子**每轮攻击只掷一次**（"每次攻击有 15% 的概率"）。中了就把这一团烟里
//     **所有**血量低于一半的僵尸一起魅惑。想改成"每只僵尸各掷一次"，把这一次
//     Rand(100) 的判断挪进循环体、并把这里的 return 换成 continue 即可。
//   - 例外：BOSS 路障射手僵尸与僵王博士不吃魅惑。
//   - "血量低于一半"按本体血量算（mBodyHealth / mBodyMaxHealth，护盾与头盔不计入），
//     与游戏里"巨人僵尸半血扔小鬼"用的是同一个口径。
void Plant::TryHypnotizeFumeTargets()
{
    if (Sexy::Rand(100) >= HYPNOSHROOM_FUME_CHARM_PERCENT)
        return;

    Rect aAttackRect = GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);
    unsigned int aDamageRangeFlags = static_cast<unsigned int>(GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY));

    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (aZombie->mMindControlled || aZombie->IsDeadOrDying())
            continue;

        // 僵王博士（BOSS）与 BOSS 路障射手僵尸免疫魅惑
        if (aZombie->mZombieType == ZombieType::ZOMBIE_BOSS ||
            aZombie->mZombieType == ZombieType::ZOMBIE_BOSS_CONHEAD_PEA)
            continue;

        if (aZombie->mRow != mRow)
            continue;

        // 只有本体血量低于一半的僵尸会被魅惑（整数比较，避免整除截断）
        if (aZombie->mBodyHealth * 100 >= aZombie->mBodyMaxHealth * HYPNOSHROOM_FUME_CHARM_HP_PERCENT)
            continue;

        if (aZombie->mOnHighGround != IsOnHighGround() || !aZombie->EffectedByDamage(aDamageRangeFlags))
            continue;

        if (GetRectOverlap(aAttackRect, aZombie->GetZombieRect()) <= 0)
            continue;

        // 魅惑流程与大喷菇群/魅惑菇完全共用一套（见 Zombie::ApplyCharmedByPlant）
        aZombie->ApplyCharmedByPlant();
    }
}

TodParticleSystem* Plant::AddAttachedParticle(int thePosX, int thePosY, int theRenderPosition, ParticleEffect theEffect)
{
    TodParticleSystem* aParticle = mApp->ParticleTryToGet(mParticleID);
    if (aParticle)
        aParticle->ParticleSystemDie();

    TodParticleSystem* aNewParticle = mApp->AddTodParticle(thePosX, thePosY, theRenderPosition, theEffect);
    if (aNewParticle)
        mParticleID = mApp->ParticleGetID(aNewParticle);

    return aNewParticle;
}

// 激光豌豆：真正出弹的那一步（由 UpdateShooting 在开火动画末尾调用）。
//
// 为什么需要单独一支、而不能直接在 UpdateShooting 里写 Fire(nullptr, ...)
// 以及为什么不能复用 FindTargetAndFire：
//   1) 激光豌豆的光束是一条**有角度的直线**，方向 = "枪口 → 目标身体中心"。要斜着打，
//      就必须把目标僵尸传进 Fire()；传 nullptr 会走 Fire 里的兜底分支（水平向右）。
//   2) FindTargetAndFire 是"起手"——它决定开不开火、播开火动画、把 mShootingCounter 置成 33；
//      真正出弹要等这个计数走到 1（几十帧之后）。所以这里必须**重新索敌**：
//      起手时瞄的那只僵尸可能已经死了或者被别的植物打掉了，用一个过期目标算方向没有意义。
//      重新查还有一个好处：这几十帧里如果有气球僵尸进场，空中优先规则会立刻改瞄它。
//
// 找不到目标时退化成"从枪口水平向右"（Fire 里的 nullptr 分支），至少不会打不出东西。
void Plant::FireLaserPea()
{
    Zombie* aZombie = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
    Fire(aZombie, mRow, PlantWeapon::WEAPON_PRIMARY);
}


// Both acquisition and arcing use physical body centers, including roof/pool offsets.
static bool LightningReedCanTarget(Zombie* theZombie)
{
    if (!theZombie->IsOnBoard() || !theZombie->EffectedByDamage(3U))
        return false;
    const Rect aRect = theZombie->GetZombieRect();
    return aRect.mX < BOARD_WIDTH && aRect.mX + aRect.mWidth > 0;
}

static SexyVector2 LightningReedZombieCenter(Zombie* theZombie)
{
    const Rect aRect = theZombie->GetZombieRect();
    return SexyVector2(aRect.mX + aRect.mWidth * 0.5f, aRect.mY + aRect.mHeight * 0.5f);
}

Zombie* Plant::FindLightningReedTarget()
{
    const SexyVector2 aMuzzle(mX + 40.0f, mY + 20.0f + PlantDrawHeightOffset(mBoard, this, mSeedType, mPlantCol, mRow));
    Zombie* aBest = nullptr;
    float aBestDistance = 0.0f;
    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (!LightningReedCanTarget(aZombie) || abs(aZombie->mRow - mRow) > 1)
            continue;
        const SexyVector2 aCenter = LightningReedZombieCenter(aZombie);
        if (aCenter.x <= aMuzzle.x)
            continue;
        const float aDistance = Distance2D(aMuzzle.x, aMuzzle.y, aCenter.x, aCenter.y);
        if (!aBest || aDistance < aBestDistance ||
            (aDistance == aBestDistance && mBoard->ZombieGetID(aZombie) < mBoard->ZombieGetID(aBest)))
        {
            aBest = aZombie;
            aBestDistance = aDistance;
        }
    }
    return aBest;
}

void Plant::FireLightningReed()
{
    Zombie* aPrimary = FindLightningReedTarget();
    if (!aPrimary)
        return;
    ZombieID aTargets[3] = { mBoard->ZombieGetID(aPrimary), ZombieID::ZOMBIEID_NULL, ZombieID::ZOMBIEID_NULL };
    SexyVector2 aCenters[3] = { LightningReedZombieCenter(aPrimary) };
    int aCount = 1;
    while (aCount < 3)
    {
        Zombie* aBest = nullptr;
        float aBestDistance = 160.0f;
        Zombie* aZombie = nullptr;
        while (mBoard->IterateZombies(aZombie))
        {
            if (!LightningReedCanTarget(aZombie))
                continue;
            const ZombieID aID = mBoard->ZombieGetID(aZombie);
            bool aAlreadyHit = false;
            for (int i = 0; i < aCount; ++i)
                aAlreadyHit |= aTargets[i] == aID;
            if (aAlreadyHit)
                continue;
            const SexyVector2 aCenter = LightningReedZombieCenter(aZombie);
            const float aDistance = Distance2D(aCenters[aCount - 1].x, aCenters[aCount - 1].y, aCenter.x, aCenter.y);
            if (aDistance <= 160.0f && (!aBest || aDistance < aBestDistance ||
                (aDistance == aBestDistance && aID < mBoard->ZombieGetID(aBest))))
            {
                aBest = aZombie;
                aBestDistance = aDistance;
            }
        }
        if (!aBest)
            break;
        aTargets[aCount] = mBoard->ZombieGetID(aBest);
        aCenters[aCount++] = LightningReedZombieCenter(aBest);
    }
    if (mLightningReedChainAttack && aPrimary->CanReceiveLightningReedControl())
    {
        std::vector<Zombie*> aBehind;
        Zombie* aZombie = nullptr;
        while (mBoard->IterateZombies(aZombie))
        {
            if (aZombie != aPrimary && aZombie->mRow == aPrimary->mRow &&
                aZombie->CanReceiveLightningReedControl() && LightningReedZombieCenter(aZombie).x > aCenters[0].x)
                aBehind.push_back(aZombie);
        }
        std::sort(aBehind.begin(), aBehind.end(), [&](Zombie* a, Zombie* b) {
            const float ax = LightningReedZombieCenter(a).x, bx = LightningReedZombieCenter(b).x;
            return ax == bx ? mBoard->ZombieGetID(a) < mBoard->ZombieGetID(b) : ax < bx;
        });
        ZombieID aMembers[3] = { aTargets[0], ZombieID::ZOMBIEID_NULL, ZombieID::ZOMBIEID_NULL };
        for (size_t i = 0; i < aBehind.size() && i < 2; ++i)
            aMembers[i + 1] = mBoard->ZombieGetID(aBehind[i]);
        // Remove whole overlapping groups before assigning the new symmetric membership.
        for (ZombieID aID : aMembers)
            if (Zombie* aMember = mBoard->ZombieTryToGet(aID))
                aMember->ClearLightningReedChain(true);
        for (ZombieID aID : aMembers)
            if (Zombie* aMember = mBoard->ZombieTryToGet(aID))
            {
                std::copy(std::begin(aMembers), std::end(aMembers), std::begin(aMember->mLightningReedMembers));
                aMember->mLightningReedChainTicks = 500;
            }
    }
    const unsigned int aDamageFlags = (1U << DamageFlags::DAMAGE_BYPASSES_SHIELD) | (1U << DamageFlags::DAMAGE_ELECTRIC);
    SexyVector2 aFrom(mX + 40.0f, mY + 20.0f + PlantDrawHeightOffset(mBoard, this, mSeedType, mPlantCol, mRow));
    for (int i = 0; i < aCount; ++i)
    {
        Projectile* aBolt = mBoard->AddProjectile(aFrom.x, aFrom.y,
            Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PROJECTILE, mRow, 0), mRow,
            mLightningReedChainAttack ? ProjectileType::PROJECTILE_LIGHTNING_REED_CHAIN : ProjectileType::PROJECTILE_LIGHTNING_REED);
        // These visual-only projectiles store their fixed endpoint in the existing velocity fields.
        aBolt->mVelX = aCenters[i].x;
        aBolt->mVelY = aCenters[i].y;
        aFrom = aCenters[i];
        Zombie* aTarget = mBoard->ZombieTryToGet(aTargets[i]);
        if (!aTarget || !LightningReedCanTarget(aTarget))
            continue;
        aTarget->TakeDamage(30, aDamageFlags);
        if (Rand(100) < 15)
            aTarget->ApplyLightningReedStun();
        Reanimation* aHit = mApp->AddReanimation(aCenters[i].x, aCenters[i].y,
            Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PARTICLE, aTarget->mRow, 0),
            mLightningReedChainAttack ? ReanimationType::REANIM_LIGHTNING_REED_CHAIN_HIT : ReanimationType::REANIM_LIGHTNING_REED_HIT);
        aHit->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE;
        aHit->mAnimRate = 30.0f;
        aHit->SetFramesForLayer("anim_hit");
    }
    mApp->PlayFoley(FoleyType::FOLEY_THUNDER);
}

void Plant::FireLaserBean()
{
    const int aMuzzleX = mX + 55;
    const int aDamage = mLaserBeanBoostTicks > 0 ? 240 : 120;
    const unsigned int aRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    const unsigned int aDamageFlags = 1U << static_cast<int>(DamageFlags::DAMAGE_BYPASSES_SHIELD);
    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (aZombie->mRow != mRow || !aZombie->EffectedByDamage(aRangeFlags))
            continue;
        const Rect aRect = aZombie->GetZombieRect();
        if (aRect.mX + aRect.mWidth <= aMuzzleX)
            continue;
        aZombie->TakeDamage(aDamage, aDamageFlags);
        Reanimation* aHit = mApp->AddReanimation(aRect.mX + aRect.mWidth / 2,
            aRect.mY + aRect.mHeight / 2,
            Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PARTICLE, mRow, 0),
            ReanimationType::REANIM_LASER_BEAN_HIT);
        aHit->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE;
        aHit->mAnimRate = 30.0f;
        aHit->SetFramesForLayer("anim_hit");
    }
    // Damage is fully settled here. The projectile is visual only, so loading
    // a save during the beam cannot apply the same hit again.
    mBoard->AddProjectile(mX, mY,
        Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PROJECTILE, mRow, 0),
        mRow, ProjectileType::PROJECTILE_LASER_BEAN);
}

bool Plant::FindTargetAndFire(int theRow, PlantWeapon thePlantWeapon)
{
    Zombie* aZombie = mSeedType == SeedType::SEED_LIGHTNING_REED
        ? FindLightningReedTarget() : FindTargetZombie(theRow, thePlantWeapon);
    if (aZombie == nullptr)
        return false;

    EndBlink();
    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    Reanimation* aHeadReanim = mApp->ReanimationTryToGet(mHeadReanimID);

    if (mSeedType == SeedType::SEED_LIGHTNING_REED)
    {
        mLightningReedChainAttack = Rand(100) < 30;
        PlayBodyReanim(mLightningReedChainAttack ? "anim_chain" : "anim_shooting",
            ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
        mShootingCounter = mLightningReedChainAttack ? 104 : 100;
    }
    else if (mSeedType == SeedType::SEED_POISON_PEASHOOTER)
    {
        PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 10, 35.0f);
        // 48 帧攻击段在 35 FPS 下约 137 tick；第 155 帧的 use_action
        // 位于段内第 11 帧，31 tick 后出弹（见 UpdateShooting 的 106）。
        mShootingCounter = 137;
    }
    else if (mSeedType == SeedType::SEED_OAK_ARCHER)
    {
        PlayBodyReanim(Rand(2) == 0 ? "anim_shooting" : "anim_shooting2",
            ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 10, 30.0f);
        // Both 104-frame attacks release at frame 72 (240 ticks at 30 FPS).
        mShootingCounter = 347;
    }
    else if (mSeedType == SeedType::SEED_BLOOMERANG)
    {
        PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 10, 30.0f);
        // The 40-frame attack begins at PAM frame 52; use_action is frame 72.
        mShootingCounter = 133;
    }
    else if (mSeedType == SeedType::SEED_LASER_BEAN)
    {
        PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
        // The third-tier continuous attack is 20 frames, with use_action at +5.
        mShootingCounter = 67;
    }
    else if (mSeedType == SeedType::SEED_PEPPER_PULT)
    {
        PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 10, 30.0f);
        // The 60-frame attack starts at PAM frame 268; the sole normal use_action is frame 281.
        mShootingCounter = 200;
    }
    else if (mSeedType == SeedType::SEED_LOTUS_POD)
    {
        // PAM frame 159 is the action point, 11 frames into the 83-frame attack.
        PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 10, 35.0f);
        mShootingCounter = 237;
    }
    else if (mSeedType == SeedType::SEED_SPORESHROOM)
    {
        PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 10, 30.0f);
        // PAM 的 use_action 位于攻击段第 29 帧；30 FPS 动画在 100 Hz 逻辑下约 97 刻到达。
        mShootingCounter = 97;
    }
    else if (mSeedType == SeedType::SEED_SPLITPEA && thePlantWeapon == PlantWeapon::WEAPON_SECONDARY)
    {
        Reanimation* aHeadReanim2 = mApp->ReanimationGet(mHeadReanimID2);
        aHeadReanim2->StartBlend(20);
        aHeadReanim2->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;
        aHeadReanim2->mAnimRate = 35.0f;
        aHeadReanim2->SetFramesForLayer("anim_splitpea_shooting");
        mShootingCounter = 26;
    }
    else if (aHeadReanim && aHeadReanim->TrackExists("anim_shooting"))
    {
        aHeadReanim->StartBlend(20);
        aHeadReanim->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;
        aHeadReanim->mAnimRate = 35.0f;
        aHeadReanim->SetFramesForLayer("anim_shooting");

        mShootingCounter = 33;
        if (mSeedType == SeedType::SEED_REPEATER || mSeedType == SeedType::SEED_SPLITPEA || mSeedType == SeedType::SEED_LEFTPEATER ||
            mSeedType == SeedType::SEED_PEATER_1_5)
        {
            aHeadReanim->mAnimRate = 45.0f;
            mShootingCounter = 26;
        }
        else if (mSeedType == SeedType::SEED_GATLINGPEA || mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA ||
                 mSeedType == SeedType::SEED_SNOW_GATLING_PEA || mSeedType == SeedType::SEED_FIRE_GATLING_PEA)
        {
            aHeadReanim->mAnimRate = 38.0f;
            mShootingCounter = 100;
            if (mGatlingScatterCountdown == 0 && Rand(100) < mGatlingScatterChance)
            {
                mGatlingScatterCountdown = 300;  // 每轮开始判定开大（3 s）
            }
        }
    }
    else if (mSeedType == SeedType::SEED_GATLING_CACTUS)
    {
        const char* aShootAnim = mState == PlantState::STATE_CACTUS_HIGH ? "anim_shootinghigh" : "anim_shooting";
        PlayBodyReanim(aShootAnim, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 35.0f);
        mShootingCounter = 100;
        if (mGatlingScatterCountdown == 0 && Rand(100) < mGatlingScatterChance)
            mGatlingScatterCountdown = 300;
    }
    else if (mState == PlantState::STATE_CACTUS_HIGH)
    {
        PlayBodyReanim("anim_shootinghigh", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 35.0f);
        mShootingCounter = 23;
    }
    else if (mSeedType == SeedType::SEED_GLOOMSHROOM)
    {
        PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 14.0f);
        mShootingCounter = 200;
    }
    else if (mSeedType == SeedType::SEED_CATTAIL)
    {
        PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 30.0f);
        mShootingCounter = 50;
    }
    else if (mSeedType == SeedType::SEED_LASER_PEA)
    {
        // 激光豌豆：**不播开火动画**。
        // 机枪射手的 anim_shooting 在 reanim 里长 39 帧、按 35 的速率要 1.1 秒，而这只植物的攻击
        // 间隔只有 0.2 秒（LASER_PEA_LAUNCH_RATE = 20）—— 硬播会被下一发不停打断，看起来像头部抽搐。
        // 所以头一直保持 anim_head_idle，视觉交给光束（每 20 帧亮 6 帧）。
        // mShootingCounter 保持 0：它在这只植物上不再承担计时职责（节奏走 mLaunchCounter），
        // UpdateShooting 里的激光分支会在自减之前就 return。
    }
    else if (aBodyReanim && aBodyReanim->TrackExists("anim_shooting"))
    {
        PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 35.0f);

        switch (mSeedType)
        {
        case SeedType::SEED_FUMESHROOM:
        case SeedType::SEED_FUMESHROOM_GROUP:
        case SeedType::SEED_HYPNOSHROOM_FUME: mShootingCounter = 50;  break;
        case SeedType::SEED_PUFFSHROOM:     mShootingCounter = 29;  break;
        case SeedType::SEED_SCAREDYSHROOM:  mShootingCounter = 25;  break;
        case SeedType::SEED_CABBAGEPULT:    mShootingCounter = 32;  break;
        case SeedType::SEED_MELONPULT:
        case SeedType::SEED_WINTERMELON:    mShootingCounter = 36;  break;
        case SeedType::SEED_KERNELPULT:
        {
            if (Sexy::Rand(4) == 0)
            {
                aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
                aBodyReanim->AssignRenderGroupToPrefix("Cornpult_butter", RENDER_GROUP_NORMAL);
                aBodyReanim->AssignRenderGroupToPrefix("Cornpult_kernal", RENDER_GROUP_HIDDEN);
                mState = PlantState::STATE_KERNELPULT_BUTTER;
            }

            mShootingCounter = 30;
            break;
        }
        case SeedType::SEED_CACTUS:         mShootingCounter = 35;  break;
        default:                            mShootingCounter = 29;  break;
        }
    }
    else
        Fire(aZombie, theRow, thePlantWeapon);

    return true;
}

void Plant::LaunchThreepeater()
{
    bool aHasTarget = false;
    for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
    {
        if (mBoard->RowCanHaveZombies(aRow) && FindTargetZombie(aRow, PlantWeapon::WEAPON_PRIMARY))
        {
            aHasTarget = true;
            break;
        }
    }

    if (aHasTarget)
    {
        Reanimation* aHeadReanim1 = mApp->ReanimationGet(mHeadReanimID);
        Reanimation* aHeadReanim2 = mApp->ReanimationGet(mHeadReanimID2);
        Reanimation* aHeadReanim3 = mApp->ReanimationGet(mHeadReanimID3);

        aHeadReanim1->StartBlend(10);
        aHeadReanim1->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;
        aHeadReanim1->mAnimRate = 20.0f;
        aHeadReanim1->SetFramesForLayer("anim_shooting1");

        aHeadReanim2->StartBlend(10);
        aHeadReanim2->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;
        aHeadReanim2->mAnimRate = 20.0f;
        aHeadReanim2->SetFramesForLayer("anim_shooting2");

        aHeadReanim3->StartBlend(10);
        aHeadReanim3->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;
        aHeadReanim3->mAnimRate = 20.0f;
        aHeadReanim3->SetFramesForLayer("anim_shooting3");

        mShootingCounter = 35;
    }
}

// 三线机枪射手：三个头的开火动画（anim_shooting1/2/3）。
// theLoop = false → 每轮起手播一遍（与三线射手一致，动作播完停住，由 UpdateShooting 尾部收回 idle）；
// theLoop = true  → 大招期间改成循环播放（3 秒里三个头持续开火，收招同样交给 UpdateShooting 尾部）。
void Plant::PlayThreeGatlingShootAnim(bool theLoop)
{
    Reanimation* aHeadReanim1 = mApp->ReanimationTryToGet(mHeadReanimID);
    Reanimation* aHeadReanim2 = mApp->ReanimationTryToGet(mHeadReanimID2);
    Reanimation* aHeadReanim3 = mApp->ReanimationTryToGet(mHeadReanimID3);
    if (aHeadReanim1 == nullptr || aHeadReanim2 == nullptr || aHeadReanim3 == nullptr)
        return;

    const ReanimLoopType aLoopType = theLoop ? ReanimLoopType::REANIM_LOOP : ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;
    const char* aLayers[3] = { "anim_shooting1", "anim_shooting2", "anim_shooting3" };
    Reanimation* aHeads[3] = { aHeadReanim1, aHeadReanim2, aHeadReanim3 };

    for (int i = 0; i < 3; i++)
    {
        aHeads[i]->StartBlend(10);
        aHeads[i]->mLoopType = aLoopType;
        aHeads[i]->mAnimRate = 20.0f;
        aHeads[i]->SetFramesForLayer(aLayers[i]);
    }
}

// 三线机枪射手：向"每一行"各发一轮（普攻 1 颗；大招按 THREE_GATLING_BULLETS_PER_ROW）。
// 与三线射手同一套行判定（RowCanHaveZombies）；theJitterY 只在大招里为真，
// 给每一颗**各自**一个高度浮动 —— 浮动量取 ±THREE_GATLING_HEIGHT_JITTER，
// 由 Plant::Fire 直接加在出膛高度上。注意这个幅度必须留在"弹丸影子间距"的
// (28, 90) 判定窗口里（本行间距 57 ∓ 15 = 42..72），否则弹丸会被引擎判成"还没落到这一行"
// 而整帧跳过碰撞、或"已经贴地"而当场消散（详见 scripts/check-threepeater-lanes.ps1）。
void Plant::FireThreeGatlingVolley(bool theJitterY)
{
    // 弹丸池（Board::mProjectiles，上限 4096）必须自己兜住：池子满了**不会**报错，
    // 而是 DataArrayAlloc 越界写内存（Release 下 TOD_ASSERT 是空宏）→ 卡死闪退。
    // 这里按"这一波还要占几个槽位"提前判断，池子接近上限时整波不发。
    const int aBulletsPerRow = theJitterY ? THREE_GATLING_BULLETS_PER_ROW : 1;
    const int aVolleySlots = aBulletsPerRow * MAX_GRID_SIZE_Y;
    if (mBoard->mProjectiles.mSize + aVolleySlots > THREE_GATLING_PROJECTILE_POOL_GUARD)
        return;

    for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
    {
        if (!mBoard->RowCanHaveZombies(aRow))
            continue;

        for (int aShot = 0; aShot < aBulletsPerRow; aShot++)
        {
            int aYOffset = theJitterY ? RandRangeInt(-THREE_GATLING_HEIGHT_JITTER, THREE_GATLING_HEIGHT_JITTER) : 0;
            Fire(nullptr, aRow, PlantWeapon::WEAPON_PRIMARY, aYOffset);
        }
    }
}

// 三线机枪射手：每轮起手（UpdateShooter 里 mLaunchCounter 归零时调用）。
// 与 LaunchThreepeater 的区别：
//   1) 开火周期用机枪射手的 100 帧（4 连发：18/35/51/68），而不是三线射手的 35；
//   2) 起手时掷一次"开大"骰（与机枪射手完全同一套 mGatlingScatterChance / 3 秒大招）。
// 大招期间直接返回：那 3 秒的节奏由 UpdateShooting 的大招分支统一驱动，不允许新一轮插进来。
void Plant::LaunchThreeGatling()
{
    if (mGatlingScatterCountdown > 0)
        return;

    bool aHasTarget = false;
    for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
    {
        if (mBoard->RowCanHaveZombies(aRow) && FindTargetZombie(aRow, PlantWeapon::WEAPON_PRIMARY))
        {
            aHasTarget = true;
            break;
        }
    }

    if (!aHasTarget)
        return;

    PlayThreeGatlingShootAnim(false);
    mShootingCounter = 100;

    if (Rand(100) < mGatlingScatterChance)
    {
        mGatlingScatterCountdown = THREE_GATLING_ULTIMATE_TICKS;
    }
}

bool Plant::FindStarFruitTarget()
{
    if (mRecentlyEatenCountdown > 0)
        return true;

    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);

    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (aZombie->EffectedByDamage(aDamageRangeFlags))
            return true;
    }

    return false;
}

void Plant::LaunchStarFruit()
{
    if (FindStarFruitTarget())
    {
        PlayBodyReanim("anim_shoot", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 28.0f);
        mShootingCounter = 40;
    }
}

void Plant::StarFruitFire()
{
    mApp->PlayFoley(FoleyType::FOLEY_THROW);

    float aShootAngleX = cos(DEG_TO_RAD(30.0f)) * 3.33f;
    float aShootAngleY = sin(DEG_TO_RAD(30.0f)) * 3.33f;
    for (int i = 0; i < 5; i++)
    {
        Projectile* aProjectile = mBoard->AddProjectile(mX + 25, mY + 25, mRenderOrder - 1, mRow, ProjectileType::PROJECTILE_STAR);
        aProjectile->mDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
        aProjectile->mMotionType = ProjectileMotion::MOTION_STAR;

        switch (i)
        {
        case 0:     aProjectile->mVelX = -3.33f;         aProjectile->mVelY = 0.0f;             break;
        case 1:     aProjectile->mVelX = 0.0f;          aProjectile->mVelY = 3.33f;             break;
        case 2:     aProjectile->mVelX = 0.0f;          aProjectile->mVelY = -3.33f;            break;
        case 3:     aProjectile->mVelX = aShootAngleX;  aProjectile->mVelY = aShootAngleY;      break;
        case 4:     aProjectile->mVelX = aShootAngleX;  aProjectile->mVelY = -aShootAngleY;     break;
        default:    TOD_ASSERT(false);                                                               break;
        }
    }
}

// 究极电能星星果：与杨桃完全相同的 5 颗米字星，但弹丸换成"电能星星"
// （追踪 + 命中后钉住 2.5 秒、期间每 0.15 秒 30 点伤害，见 Projectile::StartElectricStarLinger）。
void Plant::ElectricStarFruitFire()
{
    mApp->PlayFoley(FoleyType::FOLEY_THROW);

    float aShootAngleX = cos(DEG_TO_RAD(30.0f)) * 3.33f;
    float aShootAngleY = sin(DEG_TO_RAD(30.0f)) * 3.33f;
    for (int i = 0; i < 5; i++)
    {
        Projectile* aProjectile = mBoard->AddProjectile(mX + 25, mY + 25, mRenderOrder - 1, mRow, ProjectileType::PROJECTILE_ELECTRIC_STAR);
        aProjectile->mDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
        aProjectile->mMotionType = ProjectileMotion::MOTION_STAR;
        // 链式闪电只认"这颗弹丸是哪只植物射的"，所以电能弹丸一律记下来源（见 Projectile::IsElectricChainSource）
        aProjectile->mSourcePlantID = static_cast<PlantID>(mBoard->mPlants.DataArrayGetID(this));
        aProjectile->mElectricChainSource = true;

        switch (i)
        {
        case 0:     aProjectile->mVelX = -3.33f;         aProjectile->mVelY = 0.0f;             break;
        case 1:     aProjectile->mVelX = 0.0f;          aProjectile->mVelY = 3.33f;             break;
        case 2:     aProjectile->mVelX = 0.0f;          aProjectile->mVelY = -3.33f;            break;
        case 3:     aProjectile->mVelX = aShootAngleX;  aProjectile->mVelY = aShootAngleY;      break;
        case 4:     aProjectile->mVelX = aShootAngleX;  aProjectile->mVelY = -aShootAngleY;     break;
        default:    TOD_ASSERT(false);                                                               break;
        }
    }
}

void Plant::UpdateShooter()
{
    mLaunchCounter--;
    if (mLaunchCounter <= 0)
    {
        if (mSeedType == SeedType::SEED_SCAREDYSHROOM)
        {
            mLaunchCounter = mScaredyShroomLaunchRate - Sexy::Rand(15);
            if (mScaredyShroomLaunchRate > 60)
            {
                mScaredyShroomLaunchRate -= 10;
                if (mScaredyShroomLaunchRate < 60)
                    mScaredyShroomLaunchRate = 60;
            }
        }
        else
        {
            // 激光豌豆：节奏是这只植物的定义特征（"每 0.2 秒一道激光"），所以**不掺** Rand(15) 抖动。
            mLaunchCounter = (mSeedType == SeedType::SEED_LASER_PEA ||
                mSeedType == SeedType::SEED_LASER_BEAN) ? mLaunchRate :
                mSeedType == SeedType::SEED_LIGHTNING_REED ? 135 + Sexy::Rand(16) :
                mSeedType == SeedType::SEED_LOTUS_POD ? 290 + Sexy::Rand(21) :
                mLaunchRate - Sexy::Rand(15);
        }

        // 1.5 发射手：每轮攻击开始时掷骰，50% 本轮一发 / 50% 本轮两发。
        // 第二发与双发射手共用一个补射点：mLaunchCounter == 25 时补射（首发后约 35~50 帧）。
        if (mSeedType == SeedType::SEED_PEATER_1_5)
        {
            mPeater15DoubleShot = (Sexy::Rand(2) == 0);
        }

        if (mSeedType == SeedType::SEED_THREEPEATER)
        {
            LaunchThreepeater();
        }
        else if (mSeedType == SeedType::SEED_THREE_GATLING_PEA)
        {
            // 三线机枪射手：每行 4 连发（周期与开大判定都在这个函数里）
            LaunchThreeGatling();
        }
        else if (mSeedType == SeedType::SEED_STARFRUIT || mSeedType == SeedType::SEED_ELECTRIC_STARFRUIT)
        {
            LaunchStarFruit();
        }
        else if (mSeedType == SeedType::SEED_LASER_PEA)
        {
            // 激光豌豆：这一轮只是"确认有目标"（决定要不要进入攻击节奏），并不在这里出弹 ——
            // 出弹时刻在 UpdateShooting 里按 mLaunchCounter == 1 触发，见那里的说明。
            // 保留这次索敌是为了让"没目标就不打"的既有逻辑继续成立。
            FindTargetAndFire(mRow, PlantWeapon::WEAPON_PRIMARY);
        }
        else if (mSeedType == SeedType::SEED_SPLITPEA)
        {
            FindTargetAndFire(mRow, PlantWeapon::WEAPON_PRIMARY);
            FindTargetAndFire(mRow, PlantWeapon::WEAPON_SECONDARY);
        }
        else if (mSeedType == SeedType::SEED_GATLING_CACTUS)
        {
            if (mState == PlantState::STATE_CACTUS_LOW || mState == PlantState::STATE_CACTUS_HIGH)
                FindTargetAndFire(mRow, PlantWeapon::WEAPON_SECONDARY);
        }
        else if (mSeedType == SeedType::SEED_CACTUS)
        {
            if (mState == PlantState::STATE_CACTUS_HIGH)
            {
                FindTargetAndFire(mRow, PlantWeapon::WEAPON_PRIMARY);
            }
            else if (mState == PlantState::STATE_CACTUS_LOW)
            {
                FindTargetAndFire(mRow, PlantWeapon::WEAPON_SECONDARY);
            }
        }
        else
        {
            FindTargetAndFire(mRow, PlantWeapon::WEAPON_PRIMARY);
        }
    }

    if (mLaunchCounter == 50 && mSeedType == SeedType::SEED_CATTAIL)
    {
        FindTargetAndFire(mRow, PlantWeapon::WEAPON_PRIMARY);
    }
    if (mLaunchCounter == 25)
    {
        if (mSeedType == SeedType::SEED_REPEATER || mSeedType == SeedType::SEED_LEFTPEATER)
        {
            FindTargetAndFire(mRow, PlantWeapon::WEAPON_PRIMARY);
        }
        else if (mSeedType == SeedType::SEED_PEATER_1_5)
        {
            if (mPeater15DoubleShot)
            {
                FindTargetAndFire(mRow, PlantWeapon::WEAPON_PRIMARY);
            }
        }
        else if (mSeedType == SeedType::SEED_SPLITPEA)
        {
            FindTargetAndFire(mRow, PlantWeapon::WEAPON_SECONDARY);
        }
    }
    // Sea Shroom: 75% chance per attack to fire a second shot, like the Repeater.
    // Triggered at counter == 29 (matching its shooting animation length) so the extra
    // pea fires before the main attack at counter == 0 resets mShootingCounter.
    if (mLaunchCounter == 29 && mSeedType == SeedType::SEED_SEASHROOM && Sexy::Rand(100) < 75)
    {
        FindTargetAndFire(mRow, PlantWeapon::WEAPON_PRIMARY);
    }
}

void Plant::UpdateCarrotillery()
{
    if (NotOnGround())
        return;

    if (mShootingCounter > 0)
    {
        --mShootingCounter;
        const int aVolleyAge = CARROT_VOLLEY_TICKS - mShootingCounter;
        if (mCarrotVolleyShotsFired < 4 && aVolleyAge == CARROT_ACTION_TICKS[mCarrotVolleyShotsFired])
        {
            Zombie* aLockedTarget = mBoard->ZombieTryToGet(mTargetZombieID);
            if (aLockedTarget && aLockedTarget->mRow == mRow &&
                aLockedTarget->EffectedByDamage(static_cast<unsigned int>(GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY))))
            {
                mTargetX = static_cast<int>(aLockedTarget->ZombieTargetLeadX(50.0f)) - 30;
                mTargetY = aLockedTarget->GetZombieRect().mY;
            }
            Fire(nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
            ++mCarrotVolleyShotsFired;
            if (mCarrotVolleyShotsFired == 4)
            {
                mState = PlantState::STATE_NOTREADY;
                mStateCountdown = 1100;
            }
        }
        if (mShootingCounter == 0)
            PlayBodyReanim("anim_recover", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
        return;
    }

    if (mState == PlantState::STATE_NOTREADY)
    {
        if (mStateCountdown == 100)
            PlayBodyReanim("anim_recover2", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
        if (mStateCountdown == 0)
        {
            mState = PlantState::STATE_READY;
            mCarrotVolleyShotsFired = 0;
            mTargetZombieID = ZombieID::ZOMBIEID_NULL;
            PlayIdleAnim(30.0f);
        }
        return;
    }

    Zombie* aTarget = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
    if (!aTarget)
        return;
    mTargetZombieID = mBoard->ZombieGetID(aTarget);
    mTargetX = static_cast<int>(aTarget->ZombieTargetLeadX(50.0f)) - 30;
    mTargetY = aTarget->GetZombieRect().mY;
    mCarrotVolleyShotsFired = 0;
    mShootingCounter = CARROT_VOLLEY_TICKS;
    PlayBodyReanim("anim_volley", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 120.0f);
}

Zombie* Plant::FindBonkChoyTarget(bool theRightOnly)
{
    const Rect aRange = theRightOnly
        ? Rect(mX + 80, mY, 80, mHeight)
        : Rect(mX - 80, mY, 240, mHeight);
    Zombie* aBest = nullptr;
    int aBestDistance = 100000;
    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (aZombie->mRow != mRow || aZombie->mMindControlled || aZombie->IsDeadOrDying() ||
            aZombie->mOnHighGround != IsOnHighGround() || !aZombie->EffectedByDamage(1U))
            continue;
        const Rect aRect = aZombie->GetZombieRect();
        if (GetRectOverlap(aRange, aRect) <= 0)
            continue;
        const int aDistance = std::abs(aRect.mX + aRect.mWidth / 2 - (mX + 40));
        if (aDistance < aBestDistance)
        {
            aBestDistance = aDistance;
            aBest = aZombie;
        }
    }
    return aBest;
}

void Plant::BonkChoyHit()
{
    Zombie* aTarget = mState == PlantState::STATE_BONK_QUAKE
        ? FindBonkChoyTarget(true) : mBoard->ZombieTryToGet(mTargetZombieID);
    if (!aTarget)
        return;

    if (mState != PlantState::STATE_BONK_QUAKE)
    {
        const bool aLeftAttack = mTargetX < mX + 40;
        const Rect aRange = aLeftAttack ? Rect(mX - 80, mY, 120, mHeight)
                                       : Rect(mX + 40, mY, 120, mHeight);
        if (aTarget->mRow != mRow || aTarget->mMindControlled || aTarget->IsDeadOrDying() ||
            aTarget->mOnHighGround != IsOnHighGround() || !aTarget->EffectedByDamage(1U) ||
            GetRectOverlap(aRange, aTarget->GetZombieRect()) <= 0)
            return;
    }

    mApp->PlayFoley(FoleyType::FOLEY_BONK);
    if (mState == PlantState::STATE_BONK_QUAKE)
    {
        // Only the right-hand tile receives the earth-shaking fist. The
        // selected zombie takes the direct hit; each other zombie there takes
        // one splash hit, even if the direct hit kills its target.
        const Rect aTile(mX + 80, mY, 80, mHeight);
        aTarget->TakeDamage(145, 1U);
        Zombie* aZombie = nullptr;
        while (mBoard->IterateZombies(aZombie))
        {
            if (aZombie == aTarget || aZombie->mRow != mRow || aZombie->mMindControlled ||
                aZombie->IsDeadOrDying() || aZombie->mOnHighGround != IsOnHighGround() ||
                !aZombie->EffectedByDamage(1U) ||
                GetRectOverlap(aTile, aZombie->GetZombieRect()) <= 0)
                continue;
            aZombie->TakeDamage(45, 1U);
        }
        return;
    }

    const bool anUppercut = mState == PlantState::STATE_BONK_UPPERCUT;
    aTarget->TakeDamage(anUppercut ? 120 : 45, 1U);
    if (anUppercut && !aTarget->IsDeadOrDying())
        aTarget->ApplyBonkFloat();
}

void Plant::UpdateBonkChoy()
{
    if (NotOnGround())
        return;
    if (mLaunchCounter > 0)
        --mLaunchCounter;
    if (mShootingCounter > 0)
        return;

    if (mState == PlantState::STATE_BONK_UPPERCUT && mBonkUppercutCount == 2)
    {
        mState = PlantState::STATE_BONK_QUAKE;
        mShootingCounter = BONK_QUAKE_TICKS;
        mLaunchCounter = BONK_ATTACK_INTERVAL;
        PlayBodyReanim("anim_quake", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 120.0f);
        return;
    }
    if (mState == PlantState::STATE_BONK_PUNCH || mState == PlantState::STATE_BONK_UPPERCUT ||
        mState == PlantState::STATE_BONK_QUAKE)
    {
        if (mState == PlantState::STATE_BONK_QUAKE)
            mBonkUppercutCount = 0;
        mState = PlantState::STATE_READY;
        PlayIdleAnim(30.0f);
    }
    if (mLaunchCounter > 0)
        return;

    Zombie* aTarget = FindBonkChoyTarget(false);
    if (!aTarget)
        return;
    mTargetZombieID = mBoard->ZombieGetID(aTarget);
    const Rect aTargetRect = aTarget->GetZombieRect();
    mTargetX = aTargetRect.mX + aTargetRect.mWidth / 2;
    const bool aLeftAttack = mTargetX < mX + 40;

    mLaunchCounter = BONK_ATTACK_INTERVAL;
    if (++mBonkPunchCount == 7)
    {
        mBonkPunchCount = 0;
        ++mBonkUppercutCount;
        mState = PlantState::STATE_BONK_UPPERCUT;
        mShootingCounter = BONK_UPPERCUT_TICKS;
        PlayBodyReanim(aLeftAttack ? "anim_uppercut_left" : "anim_uppercut",
            ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 45.0f);
    }
    else
    {
        mState = PlantState::STATE_BONK_PUNCH;
        mShootingCounter = BONK_PUNCH_TICKS;
        PlayBodyReanim(aLeftAttack ? "anim_punch_left" : "anim_punch",
            ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
    }
}

Zombie* Plant::FindCeleryStalkerTarget()
{
    // The victim must have passed the plant's centre and still overlap the
    // tile immediately to its left. Choose the closest eligible zombie.
    const Rect aRange(mX - 80, mY, 120, mHeight);
    Zombie* aBest = nullptr;
    int aBestX = -100000;
    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (aZombie->mRow != mRow || aZombie->mMindControlled || aZombie->IsDeadOrDying() ||
            aZombie->mOnHighGround != IsOnHighGround() || !aZombie->EffectedByDamage(1U))
            continue;
        const Rect aRect = aZombie->GetZombieRect();
        if (aRect.mX + aRect.mWidth > mX + 40 || GetRectOverlap(aRange, aRect) <= 0)
            continue;
        const int aCentreX = aRect.mX + aRect.mWidth / 2;
        if (aCentreX > aBestX)
        {
            aBestX = aCentreX;
            aBest = aZombie;
        }
    }
    return aBest;
}

void Plant::CeleryStalkerHit()
{
    Zombie* aTarget = FindCeleryStalkerTarget();
    if (aTarget)
    {
        mApp->PlayFoley(FoleyType::FOLEY_BONK);
        aTarget->TakeDamage(250, 1U);
    }
}

void Plant::UpdateCeleryStalker()
{
    if (NotOnGround())
        return;

    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    if (mState == PlantState::STATE_CELERY_LOWERING)
    {
        if (mStateCountdown == 0)
        {
            mState = PlantState::STATE_CELERY_HIDDEN;
            PlayBodyReanim("anim_idle_down", ReanimLoopType::REANIM_LOOP, 0, 30.0f);
        }
        return;
    }
    if (mState == PlantState::STATE_CELERY_HIDDEN)
    {
        if (FindCeleryStalkerTarget())
        {
            mState = PlantState::STATE_CELERY_RISING;
            mStateCountdown = 107;
            PlayBodyReanim("anim_up", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
        }
        return;
    }
    if (mState == PlantState::STATE_CELERY_RISING)
    {
        if (mStateCountdown == 0)
        {
            if (FindCeleryStalkerTarget() && Rand(100) < 50)
            {
                mState = PlantState::STATE_CELERY_PALM;
                mStateCountdown = 80;
                PlayBodyReanim("anim_attack_special", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
            }
            else
            {
                mState = PlantState::STATE_CELERY_EXPOSED;
                mStateCountdown = CELERY_HIDE_TICKS;
                PlayBodyReanim("anim_idle", ReanimLoopType::REANIM_LOOP, 0, 30.0f);
            }
        }
        return;
    }
    if (mState == PlantState::STATE_CELERY_PALM)
    {
        // The sole use_action is source frame 558, nine frames into this span.
        if (mStateCountdown == 50)
        {
            Zombie* aTarget = FindCeleryStalkerTarget();
            if (aTarget)
            {
                // A full-tile shove can send a just-passed zombie back in
                // front of Celery Stalker, where its left-only attacks cannot
                // reach it. Stop one pixel short of the targeting boundary.
                const Rect aTargetRect = aTarget->GetZombieRect();
                const float aRoomBehindPlant = static_cast<float>(
                    mX + 39 - (aTargetRect.mX + aTargetRect.mWidth));
                const float aKnockback = std::min(80.0f, std::max(0.0f, aRoomBehindPlant));
                if (aKnockback > 0.0f)
                    aTarget->KnockBack(aKnockback);
                Reanimation* anEffect = mApp->AddReanimation(mX + 40.0f, mY + 50.0f,
                    mRenderOrder + 2, ReanimationType::REANIM_CELERY_STALKER_EFFECT);
                anEffect->mAnimRate = 30.0f;
                anEffect->mColorOverride = Color(255, 255, 80);
                anEffect->SetFramesForLayer("anim_re");
            }
        }
        if (mStateCountdown == 0)
        {
            mState = PlantState::STATE_CELERY_EXPOSED;
            mStateCountdown = CELERY_HIDE_TICKS;
            PlayBodyReanim("anim_idle", ReanimLoopType::REANIM_LOOP, 0, 30.0f);
        }
        return;
    }
    if (mState == PlantState::STATE_CELERY_ATTACK_START)
    {
        if (mStateCountdown == 0)
        {
            mState = PlantState::STATE_CELERY_ATTACKING;
            mShootingCounter = 17; // First use_special is one frame into the 6-FPS loop.
            PlayBodyReanim("anim_attack_loop", ReanimLoopType::REANIM_LOOP, 0, 6.0f);
        }
        return;
    }
    if (mState == PlantState::STATE_CELERY_ATTACKING)
    {
        if (!FindCeleryStalkerTarget())
        {
            mState = PlantState::STATE_CELERY_EXPOSED;
            mStateCountdown = CELERY_HIDE_TICKS;
            mShootingCounter = 0;
            PlayBodyReanim("anim_attack_end", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
        }
        else if (--mShootingCounter <= 0)
        {
            CeleryStalkerHit();
            mShootingCounter = CELERY_HIT_INTERVAL;
        }
        return;
    }
    if (mState == PlantState::STATE_CELERY_EXPOSED)
    {
        if (FindCeleryStalkerTarget())
        {
            mState = PlantState::STATE_CELERY_ATTACK_START;
            mStateCountdown = 27;
            PlayBodyReanim("anim_attack_start", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
        }
        else if (mStateCountdown == 0)
        {
            mState = PlantState::STATE_CELERY_LOWERING;
            mStateCountdown = 107;
            PlayBodyReanim("anim_down", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
        }
        else if (aBodyReanim && aBodyReanim->mLoopCount > 0 &&
                 aBodyReanim->mLoopType != ReanimLoopType::REANIM_LOOP)
        {
            PlayBodyReanim("anim_idle", ReanimLoopType::REANIM_LOOP, 0, 30.0f);
        }
    }
}

bool Plant::MakesSun()
{
    return mSeedType == SeedType::SEED_SUNFLOWER || mSeedType == SeedType::SEED_TWINSUNFLOWER || mSeedType == SeedType::SEED_SUNSHROOM;
}

void Plant::UpdateProductionPlant()
{
    if (!IsInPlay() || mApp->IsIZombieLevel() || mApp->mGameMode == GameMode::GAMEMODE_UPSELL || mApp->mGameMode == GameMode::GAMEMODE_INTRO)
        return;

    if (mBoard->HasLevelAwardDropped())
        return;

    if (mSeedType == SeedType::SEED_MARIGOLD && mBoard->mCurrentWave == mBoard->mNumWaves)
    {
        if (mState != PlantState::STATE_MARIGOLD_ENDING)
        {
            mState = PlantState::STATE_MARIGOLD_ENDING;
            mStateCountdown = 6000;
        }
        else if (mStateCountdown <= 0)
            return;
    }

    if (mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_LAST_STAND && mBoard->mChallenge->mChallengeState != ChallengeState::STATECHALLENGE_LAST_STAND_ONSLAUGHT)
        return;

    mLaunchCounter--;
    if (mLaunchCounter <= 100)
    {
        int aFlashCountdown = TodAnimateCurve(100, 0, mLaunchCounter, 0, 100, TodCurves::CURVE_LINEAR);
        mEatenFlashCountdown = std::max(mEatenFlashCountdown, aFlashCountdown);
    }
    if (mLaunchCounter <= 0)
    {
        mLaunchCounter = RandRangeInt(mLaunchRate - 150, mLaunchRate);
        mApp->PlayFoley(FoleyType::FOLEY_SPAWN_SUN);

        if (MakesSun())
        {
            if (mSeedType == SeedType::SEED_TWINSUNFLOWER)
            {
                std::set<Plant*> aVisited;
                ChainProduceSun(aVisited);
            }
            else
            {
                ProduceSunCoins();
            }
        }
        else if (mSeedType == SeedType::SEED_MARIGOLD)
        {
            mBoard->AddCoin(mX, mY, (Sexy::Rand(100) < 10) ? CoinType::COIN_GOLD : CoinType::COIN_SILVER, CoinMotion::COIN_MOTION_COIN);
        }

        if (mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_BIG_TIME)
        {
            if (mSeedType == SeedType::SEED_SUNFLOWER)
            {
                mBoard->AddCoin(mX, mY, CoinType::COIN_SUN, CoinMotion::COIN_MOTION_FROM_PLANT);
            }
            else if (mSeedType == SeedType::SEED_MARIGOLD)
            {
                mBoard->AddCoin(mX, mY, CoinType::COIN_SILVER, CoinMotion::COIN_MOTION_COIN);
            }
        }
    }
}

void Plant::ProduceSunCoins()
{
    if (mSeedType == SeedType::SEED_SUNSHROOM)
    {
        if (mState == PlantState::STATE_SUNSHROOM_SMALL)
        {
            mBoard->AddCoin(mX, mY, CoinType::COIN_SMALLSUN, CoinMotion::COIN_MOTION_FROM_PLANT);
        }
        else
        {
            mBoard->AddCoin(mX, mY, CoinType::COIN_SUN, CoinMotion::COIN_MOTION_FROM_PLANT);
        }
    }
    else if (mSeedType == SeedType::SEED_SUNFLOWER)
    {
        mBoard->AddCoin(mX, mY, CoinType::COIN_SUN, CoinMotion::COIN_MOTION_FROM_PLANT);
    }
    else if (mSeedType == SeedType::SEED_TWINSUNFLOWER)
    {
        mBoard->AddCoin(mX, mY, CoinType::COIN_SUN, CoinMotion::COIN_MOTION_FROM_PLANT);
        mBoard->AddCoin(mX, mY, CoinType::COIN_SUN, CoinMotion::COIN_MOTION_FROM_PLANT);
    }
}

void Plant::ChainProduceSun(std::set<Plant*>& theVisited)
{
    if (theVisited.find(this) != theVisited.end())
        return;
    theVisited.insert(this);

    ProduceSunCoins();

    if (mSeedType == SeedType::SEED_TWINSUNFLOWER && Sexy::Rand(100) < 60)
    {
        for (int aRow = mRow - 1; aRow <= mRow + 1; aRow++)
        {
            for (int aCol = mPlantCol - 1; aCol <= mPlantCol + 1; aCol++)
            {
                if (aRow == mRow && aCol == mPlantCol)
                    continue;

                Plant* aPlant = mBoard->GetTopPlantAt(aCol, aRow, PlantPriority::TOPPLANT_ANY);
                if (aPlant && aPlant->MakesSun())
                {
                    aPlant->ChainProduceSun(theVisited);
                }
            }
        }
    }
}

void Plant::UpdateSunShroom()
{
    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
    if (mState == PlantState::STATE_SUNSHROOM_SMALL)
    {
        if (mStateCountdown == 0)
        {
            PlayBodyReanim("anim_grow", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 10, 12.0f);
            mState = PlantState::STATE_SUNSHROOM_GROWING;
            mApp->PlayFoley(FoleyType::FOLEY_PLANTGROW);
        }

        UpdateProductionPlant();
    }
    else if (mState == PlantState::STATE_SUNSHROOM_GROWING)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            PlayBodyReanim("anim_bigidle", ReanimLoopType::REANIM_LOOP, 10, RandRangeFloat(12.0f, 15.0f));
            mState = PlantState::STATE_SUNSHROOM_BIG;
        }
    }
    else
    {
        UpdateProductionPlant();
    }
}

void Plant::UpdateGraveBuster()
{
    if (mState == PlantState::STATE_GRAVEBUSTER_LANDING)
    {
        if (mApp->ReanimationGet(mBodyReanimID)->mLoopCount > 0)
        {
            PlayBodyReanim("anim_idle", ReanimLoopType::REANIM_LOOP, 10, 12.0f);
            mStateCountdown = 400;
            mState = PlantState::STATE_GRAVEBUSTER_EATING;
            AddAttachedParticle(mX + 40, mY + 40, mRenderOrder + 4, ParticleEffect::PARTICLE_GRAVE_BUSTER);
        }
    }
    else if (mState == PlantState::STATE_GRAVEBUSTER_EATING && mStateCountdown == 0)
    {
        GridItem* aGraveStone = mBoard->GetGraveStoneAt(mPlantCol, mRow);
        if (aGraveStone)
        {
            aGraveStone->GridItemDie();
            mBoard->mGravesCleared++;
        }

        mApp->AddTodParticle(mX + 40, mY + 40, mRenderOrder + 4, ParticleEffect::PARTICLE_GRAVE_BUSTER_DIE);
        Die();
        mBoard->DropLootPiece(mX + 40, mY, 12);
    }
}

// GOTY @Patoke: 0x463760
void Plant::PlayBodyReanim(const char* theTrackName, ReanimLoopType theLoopType, int theBlendTime, float theAnimRate)
{
    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);

    if (theBlendTime > 0)
        aBodyReanim->StartBlend(theBlendTime);
    if (theAnimRate > 0.0f)
        aBodyReanim->mAnimRate = theAnimRate;

    aBodyReanim->mLoopType = theLoopType;
    aBodyReanim->mLoopCount = 0;
    aBodyReanim->SetFramesForLayer(theTrackName);
}

void Plant::UpdatePotato()
{
    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);

    if (mState == PlantState::STATE_NOTREADY)
    {
        if (mStateCountdown == 0)
        {
            mApp->AddTodParticle(mX + mWidth / 2, mY + mHeight / 2, mRenderOrder, ParticleEffect::PARTICLE_POTATO_MINE_RISE);
            PlayBodyReanim("anim_rise", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 18.0f);
            mState = PlantState::STATE_POTATO_RISING;
            mApp->PlayFoley(FoleyType::FOLEY_DIRT_RISE);
        }
    }
    else if (mState == PlantState::STATE_POTATO_RISING)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            float aRate = RandRangeFloat(12.0f, 15.0f);
            PlayBodyReanim("anim_armed", ReanimLoopType::REANIM_LOOP, 0, aRate);

            Reanimation* aLightReanim = mApp->AddReanimation(0.0f, 0.0f, mRenderOrder + 2, GetPlantDefinition(mSeedType).mReanimationType);
            aLightReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
            aLightReanim->mAnimRate = aRate - 2.0f;
            aLightReanim->SetFramesForLayer("anim_glow");
            aLightReanim->mFrameCount = 10;
            aLightReanim->ShowOnlyTrack("anim_glow");
            aLightReanim->SetTruncateDisappearingFrames("anim_glow", false);
            mLightReanimID = mApp->ReanimationGetID(aLightReanim);
            aLightReanim->AttachToAnotherReanimation(aBodyReanim, "anim_light");

            mState = PlantState::STATE_POTATO_ARMED;
            mBlinkCountdown = 400 + Sexy::Rand(4000);
        }
    }
    else if (mState == PlantState::STATE_POTATO_ARMED)
    {
        if (FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY))
        {
            DoSpecial();
        }
        else
        {
            Reanimation* aLightReanim = mApp->ReanimationTryToGet(mLightReanimID);
            if (aLightReanim)
            {
                aLightReanim->mFrameCount = TodAnimateCurve(200, 50, DistanceToClosestZombie(), 10, 3, TodCurves::CURVE_LINEAR);
            }
        }
    }
}

void Plant::UpdateTanglekelp()
{
    if (mState != PlantState::STATE_TANGLEKELP_GRABBING)
    {
        Zombie* aZombie = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
        // 路障射手僵尸免疫吞噬：巨型 BOSS 不会被水草拖入水下
        if (aZombie && aZombie->mZombieType == ZombieType::ZOMBIE_BOSS_CONHEAD_PEA)
        {
            return;
        }
        if (aZombie)
        {
            mApp->PlayFoley(FoleyType::FOLEY_FLOOP);
            mState = PlantState::STATE_TANGLEKELP_GRABBING;
            mStateCountdown = 100;
            aZombie->PoolSplash(false);

            float aVinesPosX = -13.0f;
            float aVinesPosY = 15.0f;
            if (aZombie->mZombieType == ZombieType::ZOMBIE_SNORKEL)
            {
                aVinesPosX = -43.0f;
                aVinesPosY = 55.0f;
            }
            if (aZombie->mZombiePhase == ZombiePhase::PHASE_DOLPHIN_RIDING)
            {
                aVinesPosX = -20.0f;
                aVinesPosY = 37.0f;
            }
            Reanimation* aGrabReanim = aZombie->AddAttachedReanim(aVinesPosX, aVinesPosY, ReanimationType::REANIM_TANGLEKELP);
            if (aGrabReanim)
            {
                aGrabReanim->SetFramesForLayer("anim_grab");
                aGrabReanim->mAnimRate = 24.0f;
                aGrabReanim->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;
            }

            mTargetZombieID = mBoard->ZombieGetID(aZombie);
        }
    }
    else
    {
        if (mStateCountdown == 50)
        {
            Zombie* aZombie = mBoard->ZombieTryToGet(mTargetZombieID);
            if (aZombie)
            {
                aZombie->DragUnder();
                aZombie->PoolSplash(false);
            }
        }

        if (mStateCountdown == 20)
        {
            int aRenderPosition = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PARTICLE, mRow, 0);
            Reanimation* aSplashReanim = mApp->AddReanimation(mX - 23, mY + 7, aRenderPosition, ReanimationType::REANIM_SPLASH);
            aSplashReanim->OverrideScale(1.3f, 1.3f);

            mApp->AddTodParticle(mX + 31, mY + 64, aRenderPosition, ParticleEffect::PARTICLE_PLANTING_POOL);
            mApp->PlayFoley(FoleyType::FOLEY_ZOMBIE_ENTERING_WATER);
        }

        if (mStateCountdown == 0)
        {
            Die();

            Zombie* aZombie = mBoard->ZombieTryToGet(mTargetZombieID);
            if (aZombie)
            {
                aZombie->DieWithLoot();
            }
        }
    }
}

void Plant::SpikeweedAttack()
{
    TOD_ASSERT(IsSpiky());

    if (mState != PlantState::STATE_SPIKEWEED_ATTACKING)
    {
        PlayBodyReanim("anim_attack", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 18.0f);
        mApp->PlaySample(SOUND_THROW);
        
        mState = PlantState::STATE_SPIKEWEED_ATTACKING;
        mStateCountdown = 100;
    }
}

void Plant::UpdateSpikeweed()
{
    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
    if (mState == PlantState::STATE_SPIKEWEED_ATTACKING)
    {
        if (mStateCountdown == 0)
        {
            mState = PlantState::STATE_NOTREADY;
        }
        else if (mSeedType == SeedType::SEED_SPIKEROCK)
        {
            if (mStateCountdown == 69 || mStateCountdown == 33)
            {
                DoRowAreaDamage(20, 33U);
            }
        }
        else if (mStateCountdown == 75)
        {
            DoRowAreaDamage(20, 33U);
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            PlayIdleAnim(RandRangeFloat(12.0f, 15.0f));
        }
    }
    else if (FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY))
    {
        SpikeweedAttack();
    }
}

void Plant::UpdateScaredyShroom()
{
    if (mShootingCounter > 0)
        return;

    bool aHasZombieNearby = false;

    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        Rect aZombieRect = aZombie->GetZombieRect();
        int aDiffY = (aZombie->mZombieType == ZombieType::ZOMBIE_BOSS) ? 0 : (aZombie->mRow - mRow);
        if (!aZombie->mMindControlled && !aZombie->IsDeadOrDying() && aDiffY <= 1 && aDiffY >= -1 && GetCircleRectOverlap(mX, mY + 20.0f, 120, aZombieRect))
        {
            aHasZombieNearby = true;
            break;
        }
    }

    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
    if (mState == PlantState::STATE_READY)
    {
        if (aHasZombieNearby)
        {
            mState = PlantState::STATE_SCAREDYSHROOM_LOWERING;
            PlayBodyReanim("anim_scared", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 10, 10.0f);
        }
    }
    else if (mState == PlantState::STATE_SCAREDYSHROOM_LOWERING)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_SCAREDYSHROOM_SCARED;
            mScaredyShroomLaunchRate = 150;
            mBoard->AddCoin(mX, mY, CoinType::COIN_SUN, CoinMotion::COIN_MOTION_FROM_PLANT);
            mBoard->AddCoin(mX, mY, CoinType::COIN_SUN, CoinMotion::COIN_MOTION_FROM_PLANT);
            PlayBodyReanim("anim_scaredidle", ReanimLoopType::REANIM_LOOP, 10, 0.0f);
        }
    }
    else if (mState == PlantState::STATE_SCAREDYSHROOM_SCARED)
    {
        if (!aHasZombieNearby)
        {
            mState = PlantState::STATE_SCAREDYSHROOM_RAISING;

            float aAnimRate = RandRangeFloat(7.0f, 12.0f);
            PlayBodyReanim("anim_grow", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 10, aAnimRate);
        }
    }
    else if (mState == PlantState::STATE_SCAREDYSHROOM_RAISING)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_READY;

            float aAnimRate = RandRangeFloat(10.0f, 15.0f);
            PlayIdleAnim(aAnimRate);
        }
    }

    if (mState != PlantState::STATE_READY)
    {
        mLaunchCounter = mLaunchRate;
    }
}

void Plant::UpdateTorchwood()
{
    Rect aAttackRect = GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);

    Projectile* aProjectile = nullptr;
    while (mBoard->IterateProjectiles(aProjectile))
    {
        if (aProjectile->mRow != mRow)
            continue;

        if (aProjectile->mProjectileType == ProjectileType::PROJECTILE_PEA || aProjectile->mProjectileType == ProjectileType::PROJECTILE_SNOWPEA)
        {
            Rect aProjectileRect = aProjectile->GetProjectileRect();
            if (GetRectOverlap(aAttackRect, aProjectileRect) >= 10)
            {
                bool aAlreadyCounted = (aProjectile->mHitTorchwoodGridX == mPlantCol);
                if (aProjectile->mProjectileType == ProjectileType::PROJECTILE_PEA)
                {
                    aProjectile->ConvertToFireball(mPlantCol);
                }
                else if (aProjectile->mProjectileType == ProjectileType::PROJECTILE_SNOWPEA)
                {
                    aProjectile->ConvertToPea(mPlantCol);
                }
                if (!aAlreadyCounted)  // 每颗子弹每个火炬只计一次（与 Convert 内部去重一致）
                {
                    mTorchwoodPeaCount++;
                    if (mTorchwoodPeaCount >= 100)
                    {
                        SpawnCharmedGatlingZombie();
                    }
                }
            }
        }
    }
}

void Plant::SpawnCharmedGatlingZombie()
{
    Zombie* aZombie = mBoard->AddZombieInRow(ZombieType::ZOMBIE_GATLING_HEAD, mRow, Zombie::ZOMBIE_WAVE_DEBUG);
    if (aZombie == nullptr)  // 僵尸数组已满：不归零，攒到下一个 100 再试
        return;

    mTorchwoodPeaCount = 0;
    aZombie->mPosX = mBoard->GridToPixelX(mPlantCol, mRow);  // 摆到火炬所在格子

    // 魅惑流程与魅惑菇 / 魅惑大喷菇完全共用一套（见 Zombie::ApplyCharmedByPlant）
    aZombie->ApplyCharmedByPlant();
    aZombie->mTorchwoodSummoned = true;  // 只记录来源（该字段必须留在存档 tail 里，见 Zombie.h）
}

void Plant::DoSquashDamage()
{
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    Rect aAttackRect = GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);

    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if ((aZombie->mRow == mRow || aZombie->mZombieType == ZombieType::ZOMBIE_BOSS) && aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            Rect aZombieRect = aZombie->GetZombieRect();
            if (GetRectOverlap(aAttackRect, aZombieRect) > (aZombie->mZombieType == ZombieType::ZOMBIE_FOOTBALL ? -20 : 0))
            {
                aZombie->TakeDamage(3600, 18U);
            }
        }
    }
}

Zombie* Plant::FindSquashTarget()
{
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    Rect aAttackRect = GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);

    int aClosestRange = 0;
    Zombie* aClosestZombie = nullptr;

    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if ((aZombie->mRow == mRow || aZombie->mZombieType == ZombieType::ZOMBIE_BOSS) &&
            aZombie->mHasHead && !aZombie->IsTangleKelpTarget() && aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            Rect aZombieRect = aZombie->GetZombieRect();

            if ((
                    aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT && aZombieRect.mX < mX + 20
                ) || (
                    aZombie->mZombiePhase != ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT && 
                    aZombie->mZombiePhase != ZombiePhase::PHASE_POLEVAULTER_IN_VAULT &&
                    aZombie->mZombiePhase != ZombiePhase::PHASE_SNORKEL_INTO_POOL && 
                    aZombie->mZombiePhase != ZombiePhase::PHASE_DOLPHIN_INTO_POOL &&
                    aZombie->mZombiePhase != ZombiePhase::PHASE_DOLPHIN_RIDING && 
                    aZombie->mZombiePhase != ZombiePhase::PHASE_DOLPHIN_IN_JUMP &&
                    !aZombie->IsBobsledTeamWithSled()
                ))
            {
                int aRange = -GetRectOverlap(aAttackRect, aZombieRect);
                if (aRange <= (aZombie->mIsEating ? 110 : 70))
                {
                    int aPlantX = aAttackRect.mX;
                    if (aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_POST_VAULT || aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT ||
                        aZombie->mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING_IN_POOL || aZombie->mZombieType == ZombieType::ZOMBIE_IMP ||
                        aZombie->mZombieType == ZombieType::ZOMBIE_FOOTBALL || mApp->IsScaryPotterLevel())
                    {
                        aPlantX = aAttackRect.mX - 60;
                    }

                    if (aZombie->IsWalkingBackwards() || aZombieRect.mX + aZombieRect.mWidth >= aPlantX)
                    {
                        if (mBoard->ZombieGetID(aZombie) == mTargetZombieID)
                            return aZombie;  // 是锁定的目标僵尸，则直接返回该僵尸

                        if (aClosestZombie == nullptr || aRange < aClosestRange)
                        {
                            aClosestZombie = aZombie;
                            aClosestRange = aRange;
                        }
                    }
                }
            }
        }
    }

    return aClosestZombie;
}

void Plant::UpdateSquash()
{
    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    (void)aBodyReanim; // unused in Release mode
    TOD_ASSERT(aBodyReanim);

    if (mState == PlantState::STATE_NOTREADY)
    {
        Zombie* aZombie = FindSquashTarget();
        if (aZombie)
        {
            mTargetZombieID = mBoard->ZombieGetID(aZombie);
            mTargetX = aZombie->ZombieTargetLeadX(0.0f) - mWidth / 2;
            mState = PlantState::STATE_SQUASH_LOOK;
            mStateCountdown = 80;
            PlayBodyReanim(mTargetX < mX ? "anim_lookleft" : "anim_lookright", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 10, 24.0f);
            mApp->PlayFoley(FoleyType::FOLEY_SQUASH_HMM);
        }
    }
    else if (mState == PlantState::STATE_SQUASH_LOOK)
    {
        if (mStateCountdown <= 0)
        {
            PlayBodyReanim("anim_jumpup", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 24.0f);
            mState = PlantState::STATE_SQUASH_PRE_LAUNCH;
            mStateCountdown = 45;
        }
    }
    else if (mState == PlantState::STATE_SQUASH_PRE_LAUNCH)
    {
        if (mStateCountdown <= 0)
        {
            Zombie* aZombie = FindSquashTarget();
            if (aZombie)
            {
                mTargetX = aZombie->ZombieTargetLeadX(30.0f) - mWidth / 2;
            }

            mState = PlantState::STATE_SQUASH_RISING;
            mStateCountdown = 50;
            mRenderOrder = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PARTICLE, mRow, 0);
        }
    }
    else
    {
        int aTargetCol = mBoard->PixelToGridXKeepOnBoard(mTargetX, mY);
        int aDestY = mBoard->GridToPixelY(aTargetCol, mRow) + 8;

        if (mState == PlantState::STATE_SQUASH_RISING)
        {
            mX = TodAnimateCurve(50, 20, mStateCountdown, mBoard->GridToPixelX(mPlantCol, mStartRow), mTargetX, TodCurves::CURVE_EASE_IN_OUT);
            mY = TodAnimateCurve(50, 20, mStateCountdown, mBoard->GridToPixelY(mPlantCol, mStartRow), aDestY - 120, TodCurves::CURVE_EASE_IN_OUT);

            if (mStateCountdown == 0)
            {
                PlayBodyReanim("anim_jumpdown", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 60.0f);
                mState = PlantState::STATE_SQUASH_FALLING;
                mStateCountdown = 10;
            }
        }
        else if (mState == PlantState::STATE_SQUASH_FALLING)
        {
            mY = TodAnimateCurve(10, 0, mStateCountdown, aDestY - 120, aDestY, TodCurves::CURVE_EASE_IN_OUT);

            if (mStateCountdown == 5)
            {
                DoSquashDamage();
            }

            if (mStateCountdown == 0)
            {
                if (mBoard->IsPoolSquare(aTargetCol, mRow))
                {
                    mApp->AddReanimation(mX - 11, mY + 20, mRenderOrder + 1, ReanimationType::REANIM_SPLASH);
                    mApp->PlayFoley(FoleyType::FOLEY_SPLAT);
                    mApp->PlaySample(SOUND_ZOMBIESPLASH);

                    Die();
                }
                else
                {
                    mState = PlantState::STATE_SQUASH_DONE_FALLING;
                    mStateCountdown = 100;

                    mBoard->ShakeBoard(1, 4);
                    mApp->PlayFoley(FoleyType::FOLEY_THUMP);
                    float aOffsetY = mBoard->StageHasRoof() ? 69.0f : 80.0f;
                    mApp->AddTodParticle(mX + 40, mY + aOffsetY, mRenderOrder + 4, ParticleEffect::PARTICLE_DUST_SQUASH);
                }
            }
        }
        else if (mState == PlantState::STATE_SQUASH_DONE_FALLING)
        {
            if (mStateCountdown == 0)
            {
                Die();
            }
        }
    }
}

void Plant::UpdateDoomShroom()
{
    if (mIsAsleep || mState == PlantState::STATE_DOINGSPECIAL)
        return;

    mState = PlantState::STATE_DOINGSPECIAL;
    mDoSpecialCountdown = 100;

    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    TOD_ASSERT(aBodyReanim);

    aBodyReanim->SetFramesForLayer("anim_explode");
    aBodyReanim->mAnimRate = 23.0f;
    aBodyReanim->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;
    aBodyReanim->SetShakeOverride("DoomShroom_head1", 1.0f);
    aBodyReanim->SetShakeOverride("DoomShroom_head2", 2.0f);
    aBodyReanim->SetShakeOverride("DoomShroom_head3", 2.0f);
    mApp->PlayFoley(FoleyType::FOLEY_REVERSE_EXPLOSION);
}

void Plant::UpdateIceShroom()
{
    if (!mIsAsleep && mState != PlantState::STATE_DOINGSPECIAL)
    {
        mState = PlantState::STATE_DOINGSPECIAL;
        mDoSpecialCountdown = 100;
    }
}

void Plant::UpdateBlover()
{
    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
    if (aBodyReanim->mLoopCount > 0 && aBodyReanim->mLoopType != ReanimLoopType::REANIM_LOOP)
    {
        aBodyReanim->SetFramesForLayer("anim_loop");
        aBodyReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
    }
}

void Plant::UpdateFlowerPot()
{
    if (mState == PlantState::STATE_FLOWERPOT_INVULNERABLE && mStateCountdown == 0)
        mState = PlantState::STATE_NOTREADY;
}

void Plant::UpdateLilypad()
{
    if (mState == PlantState::STATE_LILYPAD_INVULNERABLE && mStateCountdown == 0)
        mState = PlantState::STATE_NOTREADY;
}

void Plant::UpdateCoffeeBean()
{
    if (mState == PlantState::STATE_DOINGSPECIAL)
    {
        Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
        if (aBodyReanim->mLoopCount > 0)
        {
            Die();
        }
    }
}

bool Plant::FindUmbrellaTarget() const
{
    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (aZombie->IsDeadOrDying() || aZombie->mRow != mRow)
            continue;

        // Skip Boss - umbrella should not be a Boss soft-lock.
        if (aZombie->mZombieType == ZombieType::ZOMBIE_BOSS)
            continue;

        const int aCol = mBoard->PixelToGridX(aZombie->mX, aZombie->mY);
        if (aCol == mPlantCol || aCol == mPlantCol + 1)
            return true;
    }
    return false;
}

void Plant::DoUmbrellaKnockback()
{
    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (aZombie->IsDeadOrDying() || aZombie->mRow != mRow)
            continue;

        const int aCol = mBoard->PixelToGridX(aZombie->mX, aZombie->mY);
        if (aCol != mPlantCol && aCol != mPlantCol + 1)
            continue;

        // KnockBack has its own immunity (heavy vehicles + airborne + enraged newspaper);
        // immune zombies are simply not shoved, but the leaf still tires itself out below.
        aZombie->KnockBack(UMBRELLA_KNOCKBACK);
    }

    // The leaf exhausts itself shoving: lose 50 HP per knockback. At 0, it wilts.
    mPlantHealth -= UMBRELLA_KNOCKBACK_DAMAGE;
    if (mPlantHealth <= 0)
    {
        mPlantHealth = 0;
        mApp->PlayFoley(FoleyType::FOLEY_SQUISH);
        Die();
    }
    else
    {
        mApp->PlayFoley(FoleyType::FOLEY_SPLAT);
    }
}

void Plant::UpdatePumpkin()
{
    // Inner-plant healing: every PUMPKIN_HEAL_COOLDOWN frames, heal the contained plant
    // PUMPKIN_HEAL_AMOUNT HP (capped at that plant's max health).
    if (--mPumpkinRegenCountdown <= 0)
    {
        mPumpkinRegenCountdown = PUMPKIN_HEAL_COOLDOWN;
        if (IsOnBoard())
        {
            Plant* aInner = mBoard->GetTopPlantAt(mPlantCol, mRow, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
            if (aInner && aInner != this && aInner->mPlantHealth < aInner->mPlantMaxHealth)
            {
                aInner->mPlantHealth = std::min(aInner->mPlantMaxHealth, aInner->mPlantHealth + PUMPKIN_HEAL_AMOUNT);
            }
        }
    }
}

void Plant::UpdateUmbrella()
{
    // Regeneration: every UMBRELLA_REGEN_COOLDOWN frames, heal UMBRELLA_REGEN_AMOUNT (capped at max).
    // Runs in every state so the leaf recovers between shoves and while idle.
    if (--mUmbrellaRegenCountdown <= 0)
    {
        mUmbrellaRegenCountdown = UMBRELLA_REGEN_COOLDOWN;
        if (mPlantHealth < mPlantMaxHealth)
        {
            mPlantHealth += UMBRELLA_REGEN_AMOUNT;
            if (mPlantHealth > mPlantMaxHealth)
                mPlantHealth = mPlantMaxHealth;
        }
    }

    if (mState == PlantState::STATE_UMBRELLA_TRIGGERED)
    {
        if (mStateCountdown == 0)
        {
            mRenderOrder = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PROJECTILE, mRow + 1, 0);
            mState = PlantState::STATE_UMBRELLA_REFLECTING;
        }
    }
    else if (mState == PlantState::STATE_UMBRELLA_REFLECTING)
    {
        Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
        if (aBodyReanim->mLoopCount > 0)
        {
            PlayIdleAnim(0.0f);
            mState = PlantState::STATE_NOTREADY;
            mRenderOrder = CalcRenderOrder();
        }
    }
    else if (mState == PlantState::STATE_UMBRELLA_KNOCKING)
    {
        if (mStateCountdown == 0)
        {
            PlayIdleAnim(0.0f);
            mState = PlantState::STATE_NOTREADY;
            mStateCountdown = UMBRELLA_KNOCKBACK_COOLDOWN;
        }
    }
    else if (mState == PlantState::STATE_NOTREADY)
    {
        // Refuse to shove when below 1/3 HP ("too wounded to bat zombies away").
        // The leaf keeps regenerating, so once it recovers above the threshold it
        // starts shoving again.
        if (mStateCountdown == 0 && mPlantHealth * 3 >= mPlantMaxHealth && FindUmbrellaTarget())
        {
            // Fire the knockback on the same frame the open-umbrella animation starts,
            // so the shove is causally synced with the anim's visual impact.
            DoUmbrellaKnockback();
            PlayBodyReanim("anim_block", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 22.0f);
            mState = PlantState::STATE_UMBRELLA_KNOCKING;
            mStateCountdown = UMBRELLA_KNOCKBACK_COOLDOWN;
        }
    }
}

// GOTY @Patoke: 0x4649F0
void Plant::UpdateCobCannon()
{
    if (mState == PlantState::STATE_COBCANNON_ARMING)
    {
        if (mStateCountdown == 0)
        {
            mState = PlantState::STATE_COBCANNON_LOADING;
            PlayBodyReanim("anim_charge", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 12.0f);
        }
    }
    else if (mState == PlantState::STATE_COBCANNON_LOADING)
    {
        Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
        if (aBodyReanim->ShouldTriggerTimedEvent(0.5f))
        {
            mApp->PlayFoley(FoleyType::FOLEY_SHOOP);
        }
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_COBCANNON_READY;
            PlayIdleAnim(12.0f);
        }
    }
    else if (mState == PlantState::STATE_COBCANNON_READY)
    {
        Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
        ReanimatorTrackInstance* aCobTrack = aBodyReanim->GetTrackInstanceByName("CobCannon_cob");
        aCobTrack->mTrackColor = GetFlashingColor(mBoard->mMainCounter, 75);
    }
    else if (mState == PlantState::STATE_COBCANNON_FIRING)
    {
        Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
        if (aBodyReanim->ShouldTriggerTimedEvent(0.48f))
        {
            mApp->PlayFoley(FoleyType::FOLEY_COB_LAUNCH);
        }
    }
}

void Plant::UpdateCactus()
{
    if (mSeedType == SeedType::SEED_CACTUS && mShootingCounter > 0)
        return;

    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
    if (mState == PlantState::STATE_CACTUS_RISING)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_CACTUS_HIGH;
            PlayBodyReanim("anim_idlehigh", ReanimLoopType::REANIM_LOOP, 20, 0.0f);
            if (mApp->IsIZombieLevel())
            {
                aBodyReanim->mAnimRate = 0;
            }

            mLaunchCounter = 1;
        }
    }
    else if (mState == PlantState::STATE_CACTUS_HIGH)
    {
        if (FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY) == nullptr)
        {
            if (mSeedType == SeedType::SEED_GATLING_CACTUS)
                mShootingCounter = 0;
            mState = PlantState::STATE_CACTUS_LOWERING;
            PlayBodyReanim("anim_lower", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, aBodyReanim->mDefinition->mFPS);
        }
    }
    else if (mState == PlantState::STATE_CACTUS_LOWERING)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_CACTUS_LOW;
            PlayIdleAnim(0.0f);
        }
    }
    else if (FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY))
    {
        if (mSeedType == SeedType::SEED_GATLING_CACTUS)
            mShootingCounter = 0;
        mState = PlantState::STATE_CACTUS_RISING;
        PlayBodyReanim("anim_rise", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, aBodyReanim->mDefinition->mFPS);
        mApp->PlayFoley(FoleyType::FOLEY_PLANTGROW);
    }
}

void Plant::UpdateChomper()
{
    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    if (mState == PlantState::STATE_READY)
    {
        if (FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY))
        {
            PlayBodyReanim("anim_bite", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 24.0f);
            mState = PlantState::STATE_CHOMPER_BITING;
            mStateCountdown = 70;
        }
    }
    else if (mState == PlantState::STATE_CHOMPER_BITING)
    {
        if (mStateCountdown == 0)
        {
            mApp->PlayFoley(FoleyType::FOLEY_BIGCHOMP);

            Zombie* aZombie = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
            bool doBite = false;
            if (aZombie)
            {
                if (aZombie->mZombieType == ZombieType::ZOMBIE_GARGANTUAR || aZombie->mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR || 
                    aZombie->mZombieType == ZombieType::ZOMBIE_BOSS || aZombie->mZombieType == ZombieType::ZOMBIE_BOSS_CONHEAD_PEA)
                {
                    doBite = true;
                }
            }
            bool doMiss = false;
            if (aZombie == nullptr)
            {
                doMiss = true;
            }
            else if (!aZombie->IsImmobilizied())
            {
                if (aZombie->IsBouncingPogo() ||
                    aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT || aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT)
                {
                    doMiss = true;
                }
            }

            if (doBite)
            {
                mApp->PlayFoley(FoleyType::FOLEY_SPLAT);
                aZombie->TakeDamage(40, 0U);
                mState = PlantState::STATE_CHOMPER_BITING_MISSED;
            }
            else if (doMiss)
            {
                mState = PlantState::STATE_CHOMPER_BITING_MISSED;
            }
            else
            {
                aZombie->DieWithLoot();
                mState = PlantState::STATE_CHOMPER_BITING_GOT_ONE;
            }
        }
    }
    else if (mState == PlantState::STATE_CHOMPER_BITING_GOT_ONE)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            PlayBodyReanim("anim_chew", ReanimLoopType::REANIM_LOOP, 0, 15.0f);
            if (mApp->IsIZombieLevel())
            {
                aBodyReanim->mAnimRate = 0;
            }

            mState = PlantState::STATE_CHOMPER_DIGESTING;
            mStateCountdown = 2000;
        }
    }
    else if (mState == PlantState::STATE_CHOMPER_DIGESTING)
    {
        if (mStateCountdown == 0)
        {
            PlayBodyReanim("anim_swallow", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 12.0f);
            mState = PlantState::STATE_CHOMPER_SWALLOWING;
        }
    }
    else if ((mState == PlantState::STATE_CHOMPER_SWALLOWING || mState == PlantState::STATE_CHOMPER_BITING_MISSED) && aBodyReanim->mLoopCount > 0)
    {
        PlayIdleAnim(aBodyReanim->mDefinition->mFPS);
        mState = PlantState::STATE_READY;
    }
}

MagnetItem* Plant::GetFreeMagnetItem()
{
    if (mSeedType == SeedType::SEED_GOLD_MAGNET)
    {
        for (int i = 0; i < MAX_MAGNET_ITEMS; i++)
        {
            if (mMagnetItems[i].mItemType == MagnetItemType::MAGNET_ITEM_NONE)
            {
                return &mMagnetItems[i];
            }
        }

        return nullptr;
    }

    return &mMagnetItems[0];
}

void Plant::MagnetShroomAttactItem(Zombie* theZombie)
{
    mState = PlantState::STATE_MAGNETSHROOM_SUCKING;
    mStateCountdown = 1500;
    PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 12.0f);
    mApp->PlayFoley(FoleyType::FOLEY_MAGNETSHROOM);

    MagnetItem* aMagnetItem = GetFreeMagnetItem();
    if (theZombie->mHelmType == HelmType::HELMTYPE_PAIL)
    {
        int aDamageIndex = theZombie->GetHelmDamageIndex();

        theZombie->mHelmHealth = 0;
        theZombie->mHelmType = HelmType::HELMTYPE_NONE;
        theZombie->GetTrackPosition("anim_bucket", aMagnetItem->mPosX, aMagnetItem->mPosY);
        theZombie->ReanimShowPrefix("anim_bucket", RENDER_GROUP_HIDDEN);
        theZombie->ReanimShowPrefix("anim_hair", RENDER_GROUP_NORMAL);

        aMagnetItem->mPosX -= IMAGE_REANIM_ZOMBIE_BUCKET1->GetWidth() / 2;
        aMagnetItem->mPosY -= IMAGE_REANIM_ZOMBIE_BUCKET1->GetHeight() / 2;
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 25.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f) + 20.0f;
        aMagnetItem->mItemType = static_cast<MagnetItemType>(static_cast<int>(MagnetItemType::MAGNET_ITEM_PAIL_1) + aDamageIndex);
    }
    else if (theZombie->mHelmType == HelmType::HELMTYPE_FOOTBALL)
    {
        int aDamageIndex = theZombie->GetHelmDamageIndex();

        theZombie->mHelmHealth = 0;
        theZombie->mHelmType = HelmType::HELMTYPE_NONE;
        theZombie->GetTrackPosition("zombie_football_helmet", aMagnetItem->mPosX, aMagnetItem->mPosY);
        theZombie->ReanimShowPrefix("zombie_football_helmet", RENDER_GROUP_HIDDEN);
        if (theZombie->mHasHead)
        {
            theZombie->ReanimShowPrefix("anim_hair", RENDER_GROUP_NORMAL);
        }

        aMagnetItem->mPosX += 37.0f;
        aMagnetItem->mPosY -= 60.0f;
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 20.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f) + 20.0f;
        aMagnetItem->mItemType = static_cast<MagnetItemType>(static_cast<int>(MagnetItemType::MAGNET_ITEM_FOOTBALL_HELMET_1) + aDamageIndex);
    }
    else if (theZombie->mShieldType == ShieldType::SHIELDTYPE_DOOR)
    {
        int aDamageIndex = theZombie->GetShieldDamageIndex();

        theZombie->DetachShield();
        theZombie->mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
        if (!theZombie->mIsEating)
        {
            TOD_ASSERT(theZombie->mZombieHeight == ZombieHeight::HEIGHT_ZOMBIE_NORMAL);
            theZombie->StartWalkAnim(0);
        }
        theZombie->GetTrackPosition("anim_screendoor", aMagnetItem->mPosX, aMagnetItem->mPosY);

        aMagnetItem->mPosX -= IMAGE_REANIM_ZOMBIE_SCREENDOOR1->GetWidth() / 2;
        aMagnetItem->mPosY -= IMAGE_REANIM_ZOMBIE_SCREENDOOR1->GetHeight() / 2;
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 30.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f);
        aMagnetItem->mItemType = static_cast<MagnetItemType>(static_cast<int>(MagnetItemType::MAGNET_ITEM_DOOR_1) + aDamageIndex);
    }
    else if (theZombie->mShieldType == ShieldType::SHIELDTYPE_LADDER)
    {
        int aDamageIndex = theZombie->GetShieldDamageIndex();

        theZombie->DetachShield();

        aMagnetItem->mPosX = theZombie->mPosX + 31.0f;
        aMagnetItem->mPosY = theZombie->mPosY + 20.0f;
        aMagnetItem->mPosX -= IMAGE_REANIM_ZOMBIE_LADDER_5->GetWidth() / 2;
        aMagnetItem->mPosY -= IMAGE_REANIM_ZOMBIE_LADDER_5->GetHeight() / 2;
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 30.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f);
        aMagnetItem->mItemType = static_cast<MagnetItemType>(static_cast<int>(MagnetItemType::MAGNET_ITEM_LADDER_1) + aDamageIndex);
    }
    else if (theZombie->mZombieType == ZombieType::ZOMBIE_POGO)
    {
        theZombie->PogoBreak(16U);
        // ZombieDrawPosition aDrawPos;
        // theZombie->GetDrawPos(aDrawPos);
        theZombie->GetTrackPosition("Zombie_pogo_stick", aMagnetItem->mPosX, aMagnetItem->mPosY);

        aMagnetItem->mPosX += 40.0f - IMAGE_REANIM_ZOMBIE_LADDER_5->GetWidth() / 2;
        aMagnetItem->mPosY += 84.0f - IMAGE_REANIM_ZOMBIE_LADDER_5->GetHeight() / 2;
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 30.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f);
        aMagnetItem->mItemType = theZombie->mHasArm ? MagnetItemType::MAGNET_ITEM_POGO_1 : MagnetItemType::MAGNET_ITEM_POGO_3;
    }
    else if (theZombie->mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_RUNNING && theZombie->mZombieType != ZombieType::ZOMBIE_DOOMSHROOM_HEAD)
    {
        theZombie->StopZombieSound();
        theZombie->PickRandomSpeed();
        theZombie->mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
        theZombie->ReanimShowPrefix("Zombie_jackbox_box", RENDER_GROUP_HIDDEN);
        theZombie->ReanimShowPrefix("Zombie_jackbox_handle", RENDER_GROUP_HIDDEN);
        theZombie->GetTrackPosition("Zombie_jackbox_box", aMagnetItem->mPosX, aMagnetItem->mPosY);

        aMagnetItem->mPosX -= IMAGE_REANIM_ZOMBIE_JACKBOX_BOX->GetWidth() / 2;
        aMagnetItem->mPosY -= IMAGE_REANIM_ZOMBIE_JACKBOX_BOX->GetHeight() / 2;
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 20.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f) + 15.0f;
        aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_JACK_IN_THE_BOX;
    }
    else if (theZombie->mZombieType == ZombieType::ZOMBIE_DIGGER)
    {
        theZombie->DiggerLoseAxe();
        theZombie->GetTrackPosition("Zombie_digger_pickaxe", aMagnetItem->mPosX, aMagnetItem->mPosY);

        aMagnetItem->mPosX -= IMAGE_REANIM_ZOMBIE_DIGGER_PICKAXE->GetWidth() / 2;
        aMagnetItem->mPosY -= IMAGE_REANIM_ZOMBIE_DIGGER_PICKAXE->GetHeight() / 2;
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 45.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f) + 15.0f;
        aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_PICK_AXE;
    }
}

// GOTY @Patoke: 0x4656B0
bool Plant::DrawMagnetItemsOnTop()
{
    if (mSeedType == SeedType::SEED_GOLD_MAGNET)
    {
        for (int i = 0; i < MAX_MAGNET_ITEMS; i++)
        {
            if (mMagnetItems[i].mItemType != MagnetItemType::MAGNET_ITEM_NONE)
            {
                return true;
            }
        }

        return false;
    }

    if (mSeedType == SeedType::SEED_MAGNETSHROOM)
    {
        for (int i = 0; i < MAX_MAGNET_ITEMS; i++)
        {
            MagnetItem* aMagnetItem = &mMagnetItems[i];
            if (aMagnetItem->mItemType != MagnetItemType::MAGNET_ITEM_NONE)
            {
                SexyVector2 aVectorToPlant(mX + aMagnetItem->mDestOffsetX - aMagnetItem->mPosX, mY + aMagnetItem->mDestOffsetY - aMagnetItem->mPosY);
                if (aVectorToPlant.Magnitude() > 20.0f)
                {
                    return true;
                }
            }
        }

        return false;
    }

    return false;
}

void Plant::UpdateMagnetShroom()
{
    for (int i = 0; i < MAX_MAGNET_ITEMS; i++)
    {
        MagnetItem* aMagnetItem = &mMagnetItems[i];
        if (aMagnetItem->mItemType != MagnetItemType::MAGNET_ITEM_NONE)
        {
            SexyVector2 aVectorToPlant(mX + aMagnetItem->mDestOffsetX - aMagnetItem->mPosX, mY + aMagnetItem->mDestOffsetY - aMagnetItem->mPosY);
            if (aVectorToPlant.Magnitude() > 20.0f)
            {
                aMagnetItem->mPosX += aVectorToPlant.x * 0.05f;
                aMagnetItem->mPosY += aVectorToPlant.y * 0.05f;
            }
        }
    }

    if (mState == PlantState::STATE_MAGNETSHROOM_CHARGING)
    {
        if (mStateCountdown == 0)
        {
            mState = PlantState::STATE_READY;

            float aAnimRate = RandRangeFloat(10.0f, 15.0f);
            PlayBodyReanim("anim_idle", ReanimLoopType::REANIM_LOOP, 30, aAnimRate);
            if (mApp->IsIZombieLevel())
            {
                Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
                aBodyReanim->mAnimRate = 0.0f;
            }

            mMagnetItems[0].mItemType = MagnetItemType::MAGNET_ITEM_NONE;
        }
    }
    else if (mState == PlantState::STATE_MAGNETSHROOM_SUCKING)
    {
        Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
        if (aBodyReanim->mLoopCount > 0)
        {
            PlayBodyReanim("anim_nonactive_idle2", ReanimLoopType::REANIM_LOOP, 20, 2.0f);
            if (mApp->IsIZombieLevel())
            {
                aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
                aBodyReanim->mAnimRate = 0.0f;
            }

            mState = PlantState::STATE_MAGNETSHROOM_CHARGING;
        }
    }
    else
    {
        float aClosestDistance = 0.0f;
        Zombie* aClosestZombie = nullptr;

        Zombie* aZombie = nullptr;
        while (mBoard->IterateZombies(aZombie))
        {
            int aDiffY = aZombie->mRow - mRow;
            Rect aZombieRect = aZombie->GetZombieRect();

            if (aZombie->mMindControlled)
                continue;

            if (!aZombie->mHasHead)
                continue;

            if (aZombie->mZombieHeight != ZombieHeight::HEIGHT_ZOMBIE_NORMAL || aZombie->mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE)
                continue;

            if (aZombie->IsDeadOrDying())
                continue;

            if (aZombieRect.mX > BOARD_WIDTH || aDiffY > 2 || aDiffY < -2)
                continue;

            if (aZombie->mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING ||
                aZombie->mZombiePhase == ZombiePhase::PHASE_DIGGER_STUNNED ||
                aZombie->mZombiePhase == ZombiePhase::PHASE_DIGGER_WALKING ||
                aZombie->mZombieType == ZombieType::ZOMBIE_POGO)
            {
                if (!aZombie->mHasObject)
                    continue;
            }
            else if (!(aZombie->mHelmType == HelmType::HELMTYPE_PAIL ||
                aZombie->mHelmType == HelmType::HELMTYPE_FOOTBALL ||
                aZombie->mShieldType == ShieldType::SHIELDTYPE_DOOR ||
                aZombie->mShieldType == ShieldType::SHIELDTYPE_LADDER ||
                aZombie->mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_RUNNING))
                continue;

            int aRadius = aZombie->mIsEating ? 320 : 270;
            if (GetCircleRectOverlap(mX, mY + 20, aRadius, aZombieRect))
            {
                float aDistance = Distance2D(mX, mY, aZombieRect.mX, aZombieRect.mY);
                aDistance += abs(aDiffY) * 80.0f;

                if (aClosestZombie == nullptr || aDistance < aClosestDistance)
                {
                    aClosestZombie = aZombie;
                    aClosestDistance = aDistance;
                }
            }
        }

        if (aClosestZombie)
        {
            MagnetShroomAttactItem(aClosestZombie);
            return;
        }

        ////////////////////

        float aClosestLadderDist = 0.0f;
        GridItem* aClosestLadder = nullptr;
        
        GridItem* aGridItem = nullptr;
        while (mBoard->IterateGridItems(aGridItem))
        {
            if (aGridItem->mGridItemType == GridItemType::GRIDITEM_LADDER)
            {
                int aDiffX = abs(aGridItem->mGridX - mPlantCol);
                int aDiffY = abs(aGridItem->mGridY - mRow);
                int aSquareDistance = std::max(aDiffX, aDiffY);
                if (aSquareDistance <= 2)
                {
                    float aDistance = aSquareDistance + aDiffY * 0.05f;
                    if (aClosestLadder == nullptr || aDistance < aClosestLadderDist)
                    {
                        aClosestLadder = aGridItem;
                        aClosestLadderDist = aDistance;
                    }
                }
            }
        }

        if (aClosestLadder)
        {
            mState = PlantState::STATE_MAGNETSHROOM_SUCKING;
            mStateCountdown = 1500;
            PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 12.0f);
            mApp->PlayFoley(FoleyType::FOLEY_MAGNETSHROOM);

            aClosestLadder->GridItemDie();

            MagnetItem* aMagnetItem = GetFreeMagnetItem();
            aMagnetItem->mPosX = mBoard->GridToPixelX(aClosestLadder->mGridX, aClosestLadder->mGridY) + 40;
            aMagnetItem->mPosY = mBoard->GridToPixelY(aClosestLadder->mGridX, aClosestLadder->mGridY);
            aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 10.0f;
            aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f);
            aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_LADDER_PLACED;
        }
    }
}

Coin* Plant::FindGoldMagnetTarget()
{
    Coin* aClosestCoin = nullptr;
    float aClosestDistance = 0.0f;

    Coin* aCoin = nullptr;
    while (mBoard->IterateCoins(aCoin))
    {
        if ((aCoin->IsMoney() || aCoin->IsSun()) && aCoin->mCoinMotion != CoinMotion::COIN_MOTION_FROM_PRESENT && !aCoin->mIsBeingCollected && aCoin->mCoinAge >= 50)
        {
            float aDistance = Distance2D(mX + mWidth / 2, mY + mHeight / 2, aCoin->mPosX + aCoin->mWidth / 2, aCoin->mPosY + aCoin->mHeight / 2);
            if (aClosestCoin == nullptr || aDistance < aClosestDistance)
            {
                aClosestCoin = aCoin;
                aClosestDistance = aDistance;
            }
        }
    }

    return aClosestCoin;
}

void Plant::GoldMagnetFindTargets()
{
    if (GetFreeMagnetItem() == nullptr)
    {
        TOD_ASSERT(false);
        return;
    }

    for (;;)
    {
        MagnetItem* aMagnetItem = GetFreeMagnetItem();
        if (aMagnetItem == nullptr)
            break;

        Coin* aCoin = FindGoldMagnetTarget();
        if (aCoin == nullptr)
            break;

        aMagnetItem->mPosX = aCoin->mPosX + 15.0f;
        aMagnetItem->mPosY = aCoin->mPosY + 15.0f;
        aMagnetItem->mDestOffsetX = RandRangeFloat(20.0f, 40.0f);
        aMagnetItem->mDestOffsetY = RandRangeFloat(-20.0f, 0.0f) + 20.0f;

        switch (aCoin->mType)
        {
        case CoinType::COIN_SILVER:     aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_SILVER_COIN;   break;
        case CoinType::COIN_GOLD:       aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_GOLD_COIN;     break;
        case CoinType::COIN_DIAMOND:    aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_DIAMOND;       break;
        case CoinType::COIN_SUN:        aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_SUN;           break;
        case CoinType::COIN_SMALLSUN:   aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_SMALLSUN;      break;
        case CoinType::COIN_LARGESUN:   aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_LARGESUN;      break;
        default:                        TOD_ASSERT(false);                                                       return;
        }

        if (aCoin->IsSun())
        {
            float aSunX = aMagnetItem->mPosX + aCoin->mWidth / 2.0f;
            float aSunY = aMagnetItem->mPosY + aCoin->mHeight / 2.0f;
            Reanimation* aSunReanim = mApp->AddReanimation(aSunX, aSunY, mRenderOrder + 2, ReanimationType::REANIM_SUN);
            aSunReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
            aSunReanim->mAnimRate = 6.0f;
            aMagnetItem->mSunReanimID = mApp->ReanimationGetID(aSunReanim);
        }

        aCoin->Die();
    }
}

bool Plant::IsAGoldMagnetAboutToSuck()
{
    Plant* aPlant = nullptr;
    while (mBoard->IteratePlants(aPlant))
    {
        if (!aPlant->NotOnGround() && aPlant->mSeedType == SeedType::SEED_GOLD_MAGNET && aPlant->mState == PlantState::STATE_MAGNETSHROOM_SUCKING)
        {
            Reanimation* aBodyReanim = mApp->ReanimationGet(aPlant->mBodyReanimID);
            if (aBodyReanim->mAnimTime < 0.5f)
            {
                return true;
            }
        }
    }

    return false;
}

void Plant::UpdateGoldMagnetShroom()
{
    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);

    bool aIsSuckingCoin = false;
    for (int i = 0; i < MAX_MAGNET_ITEMS; i++)
    {
        MagnetItem* aMagnetItem = &mMagnetItems[i];
        if (aMagnetItem->mItemType != MagnetItemType::MAGNET_ITEM_NONE)
        {
            SexyVector2 aVectorToPlant(mX + aMagnetItem->mDestOffsetX - aMagnetItem->mPosX, mY + aMagnetItem->mDestOffsetY - aMagnetItem->mPosY);
            float aDistance = aVectorToPlant.Magnitude();
            if (aDistance < 20.0f)
            {
                if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_SUN ||
                    aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_SMALLSUN ||
                    aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_LARGESUN)
                {
                    CoinType aCoinType;
                    switch (aMagnetItem->mItemType)
                    {
                    case MagnetItemType::MAGNET_ITEM_SUN:        aCoinType = CoinType::COIN_SUN;        break;
                    case MagnetItemType::MAGNET_ITEM_SMALLSUN:   aCoinType = CoinType::COIN_SMALLSUN;   break;
                    case MagnetItemType::MAGNET_ITEM_LARGESUN:   aCoinType = CoinType::COIN_LARGESUN;   break;
                    default:                                    TOD_ASSERT(false);                          return;
                    }

                    int aValue = Coin::GetSunValue(aCoinType);
                    mBoard->AddSunMoney(aValue);
                    mApp->PlayFoley(FoleyType::FOLEY_SUN);
                }
                else
                {
                    CoinType aCoinType;
                    switch (aMagnetItem->mItemType)
                    {
                    case MagnetItemType::MAGNET_ITEM_SILVER_COIN:   aCoinType = CoinType::COIN_SILVER;      break;
                    case MagnetItemType::MAGNET_ITEM_GOLD_COIN:     aCoinType = CoinType::COIN_GOLD;        break;
                    case MagnetItemType::MAGNET_ITEM_DIAMOND:       aCoinType = CoinType::COIN_DIAMOND;     break;
                    default:                                        TOD_ASSERT(false);                           return;
                    }

                    int aValue = Coin::GetCoinValue(aCoinType);
                    mApp->mPlayerInfo->AddCoins(aValue);
                    mBoard->mCoinsCollected += aValue;
                    mApp->PlayFoley(FoleyType::FOLEY_COIN);
                }

                if (aMagnetItem->mSunReanimID != ReanimationID::REANIMATIONID_NULL)
                {
                    mApp->RemoveReanimation(aMagnetItem->mSunReanimID);
                    aMagnetItem->mSunReanimID = ReanimationID::REANIMATIONID_NULL;
                }

                aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_NONE;
            }
            else
            {
                float aSpeed = TodAnimateCurveFloatTime(30.0f, 0.0f, aDistance, 0.02f, 0.05f, TodCurves::CURVE_LINEAR);
                aMagnetItem->mPosX += aVectorToPlant.x * aSpeed;
                aMagnetItem->mPosY += aVectorToPlant.y * aSpeed;

                if (aMagnetItem->mSunReanimID != ReanimationID::REANIMATIONID_NULL)
                {
                    Reanimation* aSunReanim = mApp->ReanimationGet(aMagnetItem->mSunReanimID);
                    if (aSunReanim)
                    {
                        float aScale = aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_SMALLSUN ? 0.5f : aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_LARGESUN ? 2.0f : 1.0f;
                        aSunReanim->SetPosition(aMagnetItem->mPosX - 15.0f, aMagnetItem->mPosY - 15.0f);
                        aSunReanim->OverrideScale(aScale, aScale);
                    }
                }

                aIsSuckingCoin = true;
            }
        }
    }

    if (mState == PlantState::STATE_MAGNETSHROOM_CHARGING)
    {
        if (mStateCountdown == 0)
        {
            mState = PlantState::STATE_READY;
        }
    }
    else if (mState == PlantState::STATE_MAGNETSHROOM_SUCKING)
    {
        if (aBodyReanim->ShouldTriggerTimedEvent(0.4f))
        {
            mApp->PlayFoley(FoleyType::FOLEY_MAGNETSHROOM);
            GoldMagnetFindTargets();
        }

        if (aBodyReanim->mLoopCount > 0 && !aIsSuckingCoin)
        {
            PlayIdleAnim(14.0f);
            mState = PlantState::STATE_MAGNETSHROOM_CHARGING;
            mStateCountdown = RandRangeInt(200, 300);
        }
    }
    else if (!IsAGoldMagnetAboutToSuck() && Sexy::Rand(50) == 0 && FindGoldMagnetTarget())
    {
        mBoard->ShowCoinBank();
        mState = PlantState::STATE_MAGNETSHROOM_SUCKING;
        PlayBodyReanim("anim_attract", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 12.0f);
    }
}

void Plant::RemoveEffects()
{
    mApp->RemoveParticle(mParticleID);
    mApp->RemoveReanimation(mBodyReanimID);
    mApp->RemoveReanimation(mHeadReanimID);
    mApp->RemoveReanimation(mHeadReanimID2);
    mApp->RemoveReanimation(mHeadReanimID3);
    mApp->RemoveReanimation(mLightReanimID);
    mApp->RemoveReanimation(mBlinkReanimID);
    mApp->RemoveReanimation(mSleepingReanimID);
    mApp->RemoveReanimation(mEliteSunReanimID);
    mApp->RemoveReanimation(mTravelPuffLReanimID);
    mApp->RemoveReanimation(mTravelPuffRReanimID);

    for (int i = 0; i < MAX_MAGNET_ITEMS; i++)
    {
        if (mMagnetItems[i].mSunReanimID != ReanimationID::REANIMATIONID_NULL)
        {
            mApp->RemoveReanimation(mMagnetItems[i].mSunReanimID);
            mMagnetItems[i].mSunReanimID = ReanimationID::REANIMATIONID_NULL;
        }
    }
}

void Plant::Squish()
{
    if (NotOnGround())
        return;

    if (!mIsAsleep)
    {
        if (mSeedType == SeedType::SEED_CHERRYBOMB || mSeedType == SeedType::SEED_JALAPENO ||
            mSeedType == SeedType::SEED_DOOMSHROOM || mSeedType == SeedType::SEED_ICESHROOM)
        {
            DoSpecial();
            return;
        }
        else if (mSeedType == SeedType::SEED_POTATOMINE && mState != PlantState::STATE_NOTREADY)
        {
            DoSpecial();
            return;
        }
    }

    if (mSeedType == SeedType::SEED_SQUASH && mState != PlantState::STATE_NOTREADY)
        return;

    mRenderOrder = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_GRAVE_STONE, mRow, 8);
    mSquished = true;
    mDisappearCountdown = 500;
    mApp->PlayFoley(FoleyType::FOLEY_SQUISH);
    RemoveEffects();

    GridItem* aLadder = mBoard->GetLadderAt(mPlantCol, mRow);
    if (aLadder)
    {
        aLadder->GridItemDie();
    }

    if (mApp->IsIZombieLevel())
    {
        mBoard->mChallenge->IZombiePlantDropRemainingSun(this);
    }
}

// GOTY @Patoke: 0x4666E0
void Plant::UpdateBowling()
{
    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim && aBodyReanim->TrackExists("_ground"))
    {
        float aSpeed = aBodyReanim->GetTrackVelocity("_ground");
        if (mSeedType == SeedType::SEED_GIANT_WALLNUT)
        {
            aSpeed *= 2;
        }

        mX -= aSpeed;
        if (mX > 800)
            Die();
    }

    if (mState == PlantState::STATE_BOWLING_UP)
    {
        mY -= 2;
    }
    else if (mState == PlantState::STATE_BOWLING_DOWN)
    {
        mY += 2;
    }
    int aDistToGrid = mBoard->GridToPixelY(0, mRow) - mY;
    if (aDistToGrid < -2 || aDistToGrid > 2)
        return;

    PlantState aNewState = mState;
    if (mState == PlantState::STATE_BOWLING_UP && mRow <= 0)
    {
        aNewState = PlantState::STATE_BOWLING_DOWN;
    }
    else if (mState == PlantState::STATE_BOWLING_DOWN && mRow >= 4)
    {
        aNewState = PlantState::STATE_BOWLING_UP;
    }

    Zombie* aZombie = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
    if (aZombie)
    {
        int aPosX = mX + mWidth / 2;
        int aPosY = mY + mHeight / 2;

        if (mSeedType == SeedType::SEED_EXPLODE_O_NUT)
        {
            mApp->PlayFoley(FoleyType::FOLEY_CHERRYBOMB);
            mApp->PlaySample(SOUND_BOWLINGIMPACT2);

            int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY) | 32U;
            mBoard->KillAllZombiesInRadius(mRow, aPosX, aPosY, 90, 1, true, aDamageRangeFlags);
            mApp->AddTodParticle(aPosX, aPosY, static_cast<int>(RenderLayer::RENDER_LAYER_TOP), ParticleEffect::PARTICLE_POWIE);
            mBoard->ShakeBoard(3, -4);

            // 同时释放火爆辣椒效果:点燃整行
            mApp->PlayFoley(FoleyType::FOLEY_JALAPENO_IGNITE);
            mBoard->DoFwoosh(mRow);
            BurnRow(mRow);
            mBoard->mIceTimer[mRow] = 20;

            Die();

            return;
        }

        mApp->PlayFoley(FoleyType::FOLEY_BOWLINGIMPACT);
        mBoard->ShakeBoard(1, -2);

        if (mSeedType == SeedType::SEED_GIANT_WALLNUT)
        {
            aZombie->TakeDamage(1800, 0U);
        }
        else if (aZombie->mShieldType == ShieldType::SHIELDTYPE_DOOR && mState != PlantState::STATE_NOTREADY)
        {
            aZombie->TakeDamage(1800, 0U);
        }
        else if (aZombie->mShieldType != ShieldType::SHIELDTYPE_NONE)
        {
            aZombie->TakeShieldDamage(400, 0U);
        }
        else if (aZombie->mHelmType != HelmType::HELMTYPE_NONE)
        {
            if (aZombie->mHelmType == HelmType::HELMTYPE_PAIL)
            {
                mApp->PlayFoley(FoleyType::FOLEY_SHIELD_HIT);
            }
            else if (aZombie->mHelmType == HelmType::HELMTYPE_TRAFFIC_CONE)
            {
                mApp->PlayFoley(FoleyType::FOLEY_PLASTIC_HIT);
            }
            
            aZombie->TakeHelmDamage(900, 0U);
        }
        else
        {
            aZombie->TakeDamage(1800, 0U);
        }

        if ((!mApp->IsFirstTimeAdventureMode() || mApp->mPlayerInfo->GetLevel() > 10) && mSeedType == SeedType::SEED_WALLNUT)
        {
            mLaunchCounter++;
            if (mLaunchCounter == 2)
            {
                mApp->PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
                mBoard->AddCoin(aPosX, aPosY, CoinType::COIN_SILVER, CoinMotion::COIN_MOTION_COIN);
            }
            else if (mLaunchCounter == 3)
            {
                mApp->PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
                mBoard->AddCoin(aPosX - 5.0f, aPosY, CoinType::COIN_SILVER, CoinMotion::COIN_MOTION_COIN);
                mBoard->AddCoin(aPosX + 5.0f, aPosY, CoinType::COIN_SILVER, CoinMotion::COIN_MOTION_COIN);
            }
            else if (mLaunchCounter == 4)
            {
                mApp->PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
                mBoard->AddCoin(aPosX - 10.0f, aPosY, CoinType::COIN_SILVER, CoinMotion::COIN_MOTION_COIN);
                mBoard->AddCoin(aPosX, aPosY, CoinType::COIN_SILVER, CoinMotion::COIN_MOTION_COIN);
                mBoard->AddCoin(aPosX + 10.0f, aPosY, CoinType::COIN_SILVER, CoinMotion::COIN_MOTION_COIN);
            }
            else if (mLaunchCounter >= 5)
            {
                mApp->PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
                mBoard->AddCoin(aPosX, aPosY, CoinType::COIN_GOLD, CoinMotion::COIN_MOTION_COIN);
                ReportAchievement::GiveAchievement(mApp, RollSomeHeads, true); // @Patoke: add achievement
            }
        }

        if (mSeedType != SeedType::SEED_GIANT_WALLNUT)
        {
            if (mRow == 4 || mState == PlantState::STATE_BOWLING_DOWN)
            {
                aNewState = PlantState::STATE_BOWLING_UP;
            }
            else if (mRow == 0 || mState == PlantState::STATE_BOWLING_UP)
            {
                aNewState = PlantState::STATE_BOWLING_DOWN;
            }
            else
            {
                aNewState = Sexy::Rand(2) ? PlantState::STATE_BOWLING_UP : PlantState::STATE_BOWLING_DOWN;
            }
        }
    }

    if (aNewState == PlantState::STATE_BOWLING_UP)
    {
        mRow--;
        mState = PlantState::STATE_BOWLING_UP;
        mRenderOrder = CalcRenderOrder();
    }
    else if (aNewState == PlantState::STATE_BOWLING_DOWN)
    {
        mState = PlantState::STATE_BOWLING_DOWN;
        mRenderOrder = CalcRenderOrder();
        mRow++;
    }
}

void Plant::UpdateAbilities()
{
    if (!IsInPlay())
        return;

    if (mState == PlantState::STATE_DOINGSPECIAL || mSquished)
    {
        mDisappearCountdown--;
        if (mDisappearCountdown < 0)
        {
            Die();
            return;
        }
    }

    if (mWakeUpCounter > 0)
    {
        mWakeUpCounter--;
        if (mWakeUpCounter == 60)
        {
            mApp->PlayFoley(FoleyType::FOLEY_WAKEUP);
        }
        if (mWakeUpCounter == 0)
        {
            SetSleeping(false);
        }
    }

    if (mIsAsleep || mSquished || mOnBungeeState != PlantOnBungeeState::NOT_ON_BUNGEE)
        return;

    if (mSeedType == SeedType::SEED_LASER_BEAN)
    {
        if (mLaserBeanBoostTicks > 0)
            --mLaserBeanBoostTicks;
        else if (++mLaserBeanChargeTicks >= 1500)
        {
            mLaserBeanChargeTicks = 0;
            mLaserBeanBoostTicks = 500;
        }
    }

    if (mState == PlantState::STATE_SPORESHROOM_GROWING)
    {
        Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
        if (aBodyReanim && aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_READY;
            mLaunchCounter = mLaunchRate;
            PlayIdleAnim(30.0f);
        }
        return;
    }
    
    UpdateShooting();

    if (mStateCountdown > 0)
        mStateCountdown--;
    if (mSeedType == SeedType::SEED_COCONUT_CANNON && mState == PlantState::STATE_NOTREADY &&
        mShootingCounter == 0 && mStateCountdown == 0)
    {
        mState = PlantState::STATE_READY;
        PlayIdleAnim(30.0f);
    }
    if (mGatlingScatterCountdown > 0)
    {
        mGatlingScatterCountdown--;
        if (mGatlingScatterCountdown == 0)
        {
            mGatlingScatterChance = 3;  // 散射结束，重置概率
            if (mSeedType == SeedType::SEED_GATLING_CACTUS)
            {
                mShootingCounter = 0;
                mLaunchCounter = 1;
                if (mState == PlantState::STATE_CACTUS_HIGH)
                    PlayBodyReanim("anim_idlehigh", ReanimLoopType::REANIM_LOOP, 20, 0.0f);
                else if (mState == PlantState::STATE_CACTUS_LOW)
                    PlayIdleAnim(0.0f);
            }
        }
    }

    if (mApp->IsWallnutBowlingLevel())
    {
        UpdateBowling();
        return;
    }

    if (mSeedType == SeedType::SEED_SQUASH)                                                     UpdateSquash();
    else if (mSeedType == SeedType::SEED_DOOMSHROOM)                                            UpdateDoomShroom();
    else if (mSeedType == SeedType::SEED_ICESHROOM)                                             UpdateIceShroom();
    else if (mSeedType == SeedType::SEED_CHOMPER)                                               UpdateChomper();
    else if (mSeedType == SeedType::SEED_BLOVER)                                                UpdateBlover();
    else if (mSeedType == SeedType::SEED_FLOWERPOT)                                             UpdateFlowerPot();
    else if (mSeedType == SeedType::SEED_LILYPAD)                                               UpdateLilypad();
    else if (mSeedType == SeedType::SEED_IMITATER)                                              UpdateImitater();
    else if (mSeedType == SeedType::SEED_INSTANT_COFFEE)                                        UpdateCoffeeBean();
    else if (mSeedType == SeedType::SEED_UMBRELLA)                                              UpdateUmbrella();
    else if (mSeedType == SeedType::SEED_PUMPKINSHELL)                                          UpdatePumpkin();
    else if (mSeedType == SeedType::SEED_COBCANNON)                                             UpdateCobCannon();
    else if (mSeedType == SeedType::SEED_CACTUS || mSeedType == SeedType::SEED_GATLING_CACTUS)  UpdateCactus();
    else if (mSeedType == SeedType::SEED_MAGNETSHROOM)                                          UpdateMagnetShroom();
    else if (mSeedType == SeedType::SEED_GOLD_MAGNET)                                           UpdateGoldMagnetShroom();
    else if (mSeedType == SeedType::SEED_SUNSHROOM)                                             UpdateSunShroom();
    else if (MakesSun() || mSeedType == SeedType::SEED_MARIGOLD)                                UpdateProductionPlant();
    else if (mSeedType == SeedType::SEED_GRAVEBUSTER)                                           UpdateGraveBuster();
    else if (mSeedType == SeedType::SEED_TORCHWOOD)                                             UpdateTorchwood();
    else if (mSeedType == SeedType::SEED_POTATOMINE)                                            UpdatePotato();
    else if (mSeedType == SeedType::SEED_SPIKEWEED || mSeedType == SeedType::SEED_SPIKEROCK)    UpdateSpikeweed();
    else if (mSeedType == SeedType::SEED_TANGLEKELP)                                            UpdateTanglekelp();
    else if (mSeedType == SeedType::SEED_TALLNUT)                                               UpdateTallnut();
    else if (mSeedType == SeedType::SEED_SCAREDYSHROOM)                                         UpdateScaredyShroom();
    else if (mSeedType == SeedType::SEED_CARROTILLERY)                                          UpdateCarrotillery();
    else if (mSeedType == SeedType::SEED_BONK_CHOY)                                             UpdateBonkChoy();
    else if (mSeedType == SeedType::SEED_CELERY_STALKER)                                        UpdateCeleryStalker();

    if (mSubclass == PlantSubClass::SUBCLASS_SHOOTER)
    {
        UpdateShooter();
    }
    if (mDoSpecialCountdown > 0)
    {
        mDoSpecialCountdown--;
        if (mDoSpecialCountdown == 0)
        {
            DoSpecial();
        }
    }
}

bool Plant::IsPartOfUpgradableTo(SeedType theUpgradedType)
{
    if (theUpgradedType == SeedType::SEED_COBCANNON && mSeedType == SeedType::SEED_KERNELPULT)
    {
        return mBoard->IsValidCobCannonSpot(mPlantCol, mRow) || mBoard->IsValidCobCannonSpot(mPlantCol - 1, mRow);
    }

    return IsUpgradableTo(theUpgradedType);
}

bool Plant::IsUpgradableTo(SeedType theUpgradedType)
{
    if (theUpgradedType == SeedType::SEED_GATLINGPEA && mSeedType == SeedType::SEED_REPEATER)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_ELECTRIC_GATLING_PEA && mSeedType == SeedType::SEED_GATLINGPEA)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_SNOWPEA && mSeedType == SeedType::SEED_GATLINGPEA)
    {
        return true;
    }
    // 火焰机枪射手（合成）：火豌豆射手卡种在机枪射手上。与寒冰机枪射手同一条路径 ——
    // Board::MouseDownWithPlant 会把实际创建的植物改写为隐藏的 SEED_FIRE_GATLING_PEA。
    if (theUpgradedType == SeedType::SEED_FIRE_PEASHOOTER && mSeedType == SeedType::SEED_GATLINGPEA)
    {
        return true;
    }
    // 三线机枪射手（合成）：三线射手卡种在机枪射手上。同样由 Board::MouseDownWithPlant 改写成
    // 隐藏的 SEED_THREE_GATLING_PEA 并返还 325 阳光（= 三线射手卡价）。
    // 放行它只是让"三线射手卡落在机枪射手格子上"得到 PLANTING_OK；三线射手卡在空地上照常种植。
    if (theUpgradedType == SeedType::SEED_THREEPEATER && mSeedType == SeedType::SEED_GATLINGPEA)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_CACTUS && mSeedType == SeedType::SEED_GATLINGPEA)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_ELECTRIC_STARFRUIT && mSeedType == SeedType::SEED_STARFRUIT)
    {
        return true;
    }
    // 究极形态互换（旅行红卡）：把"另一种基础植物"种在究极形态上 = 原地变身。
    //   杨桃     @ 究极电能机枪射手 → 究极电能星星果（Board::MouseDownWithPlant 会改写要种的种子并返还阳光）
    //   机枪射手 @ 究极电能星星果       → 究极电能机枪射手
    if (theUpgradedType == SeedType::SEED_STARFRUIT && mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_GATLINGPEA && mSeedType == SeedType::SEED_ELECTRIC_STARFRUIT)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_WINTERMELON && mSeedType == SeedType::SEED_MELONPULT)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_TWINSUNFLOWER && mSeedType == SeedType::SEED_SUNFLOWER)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_SPIKEROCK && mSeedType == SeedType::SEED_SPIKEWEED)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_COBCANNON && mSeedType == SeedType::SEED_KERNELPULT)
    {
        return mBoard->IsValidCobCannonSpot(mPlantCol, mRow);
    }
    if (theUpgradedType == SeedType::SEED_GOLD_MAGNET && mSeedType == SeedType::SEED_MAGNETSHROOM)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_GLOOMSHROOM && mSeedType == SeedType::SEED_FUMESHROOM)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_FUMESHROOM_GROUP && mSeedType == SeedType::SEED_FUMESHROOM)
    {
        return true;
    }
    // 魅惑大喷菇（旅行专属形态）：大喷菇群上种魅惑菇 → 切换成魅惑大喷菇；
    // 魅惑大喷菇上种小喷菇 → 切回大喷菇群。两条都只是"改写要种的种子"，
    // 实际创建的植物由 Board::MouseDownWithPlant 换成 SEED_HYPNOSHROOM_FUME / SEED_FUMESHROOM_GROUP。
    if (theUpgradedType == SeedType::SEED_HYPNOSHROOM && mSeedType == SeedType::SEED_FUMESHROOM_GROUP)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_PUFFSHROOM && mSeedType == SeedType::SEED_HYPNOSHROOM_FUME)
    {
        return true;
    }
    if (theUpgradedType == SeedType::SEED_CATTAIL && mSeedType == SeedType::SEED_LILYPAD)
    {
        Plant* aPlant = mBoard->GetTopPlantAt(mPlantCol, mRow, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
        return aPlant == nullptr || aPlant->mSeedType != SeedType::SEED_CATTAIL;
    }
    return false;
}

// GOTY @Patoke: 0x466FD0
void Plant::UpdateReanimColor()
{
    if (!IsOnBoard())
        return;

    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    SeedType aSeedType = mBoard->GetSeedTypeInCursor();
    Color aColorOverride;

    bool isOnGlove = false;
    if (mBoard->mCursorObject->mCursorType == CursorType::CURSOR_TYPE_PLANT_FROM_GLOVE)
    {
        Plant* aPlant = mBoard->mPlants.DataArrayTryToGet(static_cast<unsigned int>(mBoard->mCursorObject->mGlovePlantID));
        if (aPlant && aPlant->mPlantCol == mPlantCol && aPlant->mRow == mRow)
        {
            isOnGlove = true;
        }
    }

    if (isOnGlove)
    {
        aColorOverride = Color(128, 128, 128);
    }
    else if ((IsPartOfUpgradableTo(aSeedType) ||
              (aSeedType == SeedType::SEED_GIANT_WALLNUT && mSeedType == SeedType::SEED_WALLNUT))   // 巨大坚果：可作双坚果底座的坚果闪白放行
             && mBoard->CanPlantAt(mPlantCol, mRow, aSeedType) == PLANTING_OK)
    {
        aColorOverride = GetFlashingColor(mBoard->mMainCounter, 90);
    }
    else if (aSeedType == SeedType::SEED_COBCANNON && mSeedType == SeedType::SEED_KERNELPULT && mBoard->CanPlantAt(mPlantCol - 1, mRow, aSeedType) == PLANTING_OK)
    {
        aColorOverride = GetFlashingColor(mBoard->mMainCounter, 90);
    }
    else if (mSeedType == SeedType::SEED_PEATER_1_5 && mPeater15UpgradeCountdown <= 0)
    {
        // 1.5 发射手已到升级时间：沿用"该植物可升级"的闪白视觉语言，提示玩家点击升级
        aColorOverride = GetFlashingColor(mBoard->mMainCounter, 90);
    }
    else if (mSeedType == SeedType::SEED_EXPLODE_O_NUT)
    {
        aColorOverride = Color(255, 64, 64);
    }
    else if (mIsElite)
    {
        aColorOverride = Color(150, 200, 255);
    }
    else
    {
        aColorOverride = Color(255, 255, 255);
    }

    aBodyReanim->mColorOverride = aColorOverride;

    if (mHighlighted)
    {
        aBodyReanim->mExtraAdditiveColor = Color(255, 255, 255, 196);
        aBodyReanim->mEnableExtraAdditiveDraw = true;
        if (mImitaterType == SeedType::SEED_IMITATER)
        {
            aBodyReanim->mExtraAdditiveColor = Color(255, 255, 255, 92);
        }
    }
    else if (mBeghouledFlashCountdown > 0)
    {
        int anAlpha = TodAnimateCurve(50, 0, mBeghouledFlashCountdown % 50, 1, 128, TodCurves::CURVE_BOUNCE);
        aBodyReanim->mExtraAdditiveColor = Color(255, 255, 255, anAlpha);
        aBodyReanim->mEnableExtraAdditiveDraw = true;
    }
    else if (mEatenFlashCountdown > 0)
    {
        int aGrayness = ClampInt(mEatenFlashCountdown * 3, 0, mImitaterType == SeedType::SEED_IMITATER ? 128 : 255);
        aBodyReanim->mExtraAdditiveColor = Color(aGrayness, aGrayness, aGrayness);
        aBodyReanim->mEnableExtraAdditiveDraw = true;
    }
    else
    {
        aBodyReanim->mEnableExtraAdditiveDraw = false;
    }

    if (mBeghouledFlashCountdown > 0)
    {
        int anAlpha = TodAnimateCurve(50, 0, mBeghouledFlashCountdown % 50, 1, 128, TodCurves::CURVE_BOUNCE);
        aBodyReanim->mExtraOverlayColor = Color(255, 255, 255, anAlpha);
        aBodyReanim->mEnableExtraOverlayDraw = true;
    }
    else
    {
        aBodyReanim->mEnableExtraOverlayDraw = false;
    }

    aBodyReanim->PropogateColorToAttachments();

    // 究极电能机枪射手：只有在**没有**可用专用贴图时才靠染色兜底。
    // 专用贴图（reanim/ElectricGatling_*.png）自带电能配色，再叠一层蓝会把美术洗掉。
    if (mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA && !ElectricGatlingUsesCustomArt())
    {
        // 兜底：把 head 实例（头/脸/五官/枪管）整体染成电能蓝，头盔保持原色。
        // 走"叠加绘制"（把轨道贴图换成白色滤镜版混合上来）而不是"额外加色绘制"：
        // 加色按原图像素成比例相加，头部贴图蓝通道只有 ~36，永远调不出蓝/白。
        // 必须在 PropogateColorToAttachments() 之后设置，否则会被 body 的颜色传播覆盖。
        // 头盔的两条豁免标志逐帧设置：mIgnoreExtraOverlayColor 不写入存档，读档后也能立刻恢复。
        Reanimation* aHeadReanim = mApp->ReanimationTryToGet(mHeadReanimID);
        if (aHeadReanim != nullptr)
        {
            if (aHeadReanim->TrackExists("GatlingPea_helmet"))
            {
                ReanimatorTrackInstance* aHelmetTrack = aHeadReanim->GetTrackInstanceByName("GatlingPea_helmet");
                aHelmetTrack->mIgnoreExtraAdditiveColor = true;   // 头盔不参与啃食/高亮的加色闪光
                aHelmetTrack->mIgnoreExtraOverlayColor = true;    // 头盔也不吃"电能蓝"叠加
            }

            // Beghouled 闪白走的是 body 的叠加通道并会传播到 head，此时让位给闪光
            if (mBeghouledFlashCountdown <= 0)
            {
                aHeadReanim->mExtraOverlayColor = Color(ELECTRIC_BLUE_R, ELECTRIC_BLUE_G, ELECTRIC_BLUE_B, ELECTRIC_GATLING_TINT_A);
                aHeadReanim->mEnableExtraOverlayDraw = true;
            }
        }
    }

    // 究极电能星星果：同样只在**没有**可用专用贴图时才靠染色兜底。
    // 杨桃只有一个实例（头/脸/眼/叶/茎都在同一个 reanim 里），因此整个实例一起上电能蓝叠加即可；
    // 没有需要豁免"保持原色"的轨道（专用贴图方案下叶/茎本来也是原色，兜底方案只能整体变蓝）。
    // 变量名故意不复用 aBodyReanim：那条 body 实例是机枪射手专用的（叶/茎必须保持原色）。
    if (mSeedType == SeedType::SEED_ELECTRIC_STARFRUIT && !ElectricStarfruitUsesCustomArt() && mBeghouledFlashCountdown <= 0)
    {
        Reanimation* aWholePlantReanim = mApp->ReanimationTryToGet(mBodyReanimID);
        if (aWholePlantReanim != nullptr)
        {
            aWholePlantReanim->mExtraOverlayColor = Color(ELECTRIC_BLUE_R, ELECTRIC_BLUE_G, ELECTRIC_BLUE_B, ELECTRIC_GATLING_TINT_A);
            aWholePlantReanim->mEnableExtraOverlayDraw = true;
        }
    }
}

// GOTY @Patoke: 0x469649
bool Plant::IsOnBoard()
{
    if (!mIsOnBoard)
        return false;

    TOD_ASSERT(mBoard);
    return true;
}

bool Plant::IsInPlay()
{
    return IsOnBoard() && mApp->mGameMode != GameMode::GAMEMODE_CHALLENGE_ZEN_GARDEN && mApp->mGameMode != GameMode::GAMEMODE_TREE_OF_WISDOM;
}

void Plant::UpdateReanim()
{
    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    UpdateReanimColor();

    float aOffsetX = mShakeOffsetX;
    float aOffsetY = PlantDrawHeightOffset(mBoard, this, mSeedType, mPlantCol, mRow);
    float aScaleX = 1.0f, aScaleY = 1.0f;
    if ((mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_BIG_TIME) &&
        (mSeedType == SeedType::SEED_WALLNUT || mSeedType == SeedType::SEED_SUNFLOWER || mSeedType == SeedType::SEED_MARIGOLD))
    {
        aScaleX = 1.5f;
        aScaleY = 1.5f;
        aOffsetX -= 20.0f;
        aOffsetY -= 40.0f;
    }
    if (mSeedType == SeedType::SEED_GIANT_WALLNUT)
    {
        aScaleX = 2.0f;
        aScaleY = 2.0f;
        if (mApp->IsWallnutBowlingLevel())
        {
            // 保龄球滚球：按原偏移居中于所在格
            aOffsetX -= 76.0f;
            aOffsetY -= 64.0f;
        }
        else
        {
            // 种植形态：占两格、锚定左格。水平偏移取 +4（相对保龄球 -76 向右一格；
            // 上一版 -156 已偏左两格，故从 -156 往右两格 160px = +4），使贴图盖住锚点起的两格
            aOffsetX += 4.0f;
            aOffsetY -= 64.0f;
        }
    }
    if (mSeedType == SeedType::SEED_INSTANT_COFFEE)
    {
        aScaleX = 0.8f;
        aScaleY = 0.8f;
        aOffsetX += 12.0f;
        aOffsetY += 10.0f;
    }
    if (mSeedType == SeedType::SEED_POTATOMINE)
    {
        aScaleX = 0.8f;
        aScaleY = 0.8f;
        aOffsetX += 12.0f;
        aOffsetY += 12.0f;
    }
    if (mState == PlantState::STATE_GRAVEBUSTER_EATING)
    {
        aOffsetY += TodAnimateCurveFloat(400, 0, mStateCountdown, 0.0f, 30.0f, TodCurves::CURVE_LINEAR);
    }
    if (mWakeUpCounter > 0)
    {
        float aScaleFactor = TodAnimateCurveFloat(70, 0, mWakeUpCounter, 1.0f, 0.8f, TodCurves::CURVE_EASE_SIN_WAVE);
        aScaleY *= aScaleFactor;
        aOffsetY += 80.0f - 80.0f * aScaleFactor;
    }

    aBodyReanim->Update();

    if (mSeedType == SeedType::SEED_LEFTPEATER)
    {
        aOffsetX += 80.0f * aScaleX;
        aScaleX *= -1.0f;
    }

    if (mPottedPlantIndex != -1)
    {
        PottedPlant* aPottedPlant = &mApp->mPlayerInfo->mPottedPlant[mPottedPlantIndex];

        if (aPottedPlant->mFacing == PottedPlant::FacingDirection::FACING_LEFT)
        {
            aOffsetX += 80.0f * aScaleX;
            aScaleX *= -1.0f;
        }

        float aOffsetXStart, aOffsetXEnd;
        float aOffsetYStart, aOffsetYEnd;
        float aScaleStart, aScaleEnd;
        if (aPottedPlant->mPlantAge == PottedPlantAge::PLANTAGE_SMALL)
        {
            aOffsetXStart = 20.0f;
            aOffsetXEnd = 20.0f;
            aOffsetYStart = 40.0f;
            aOffsetYEnd = 40.0f;
            aScaleStart = 0.5f;
            aScaleEnd = 0.5f;
        }
        else if (aPottedPlant->mPlantAge == PottedPlantAge::PLANTAGE_MEDIUM)
        {
            aOffsetXStart = 20.0f;
            aOffsetXEnd = 10.0f;
            aOffsetYStart = 40.0f;
            aOffsetYEnd = 20.0f;
            aScaleStart = 0.5f;
            aScaleEnd = 0.75f;
        }
        else
        {
            aOffsetXStart = 10.0f;
            aOffsetXEnd = 0.0f;
            aOffsetYStart = 20.0f;
            aOffsetYEnd = 0.0f;
            aScaleStart = 0.75f;
            aScaleEnd = 1.0f;
        }

        float aAnimatedOffsetX = TodAnimateCurveFloat(100, 0, mStateCountdown, aOffsetXStart, aOffsetXEnd, TodCurves::CURVE_LINEAR);
        float aAnimatedOffsetY = TodAnimateCurveFloat(100, 0, mStateCountdown, aOffsetYStart, aOffsetYEnd, TodCurves::CURVE_LINEAR);
        float aAnimatedScale = TodAnimateCurveFloat(100, 0, mStateCountdown, aScaleStart, aScaleEnd, TodCurves::CURVE_LINEAR);

        aOffsetX += aAnimatedOffsetX * aScaleX;
        aOffsetY += aAnimatedOffsetY * aScaleY;
        aScaleX *= aAnimatedScale;
        aScaleY *= aAnimatedScale;
        aOffsetX += mApp->mZenGarden->ZenPlantOffsetX(aPottedPlant);
        aOffsetY += mApp->mZenGarden->PlantPottedDrawHeightOffset(mSeedType, aScaleY);
    }

    aBodyReanim->SetPosition(aOffsetX, aOffsetY);
    aBodyReanim->OverrideScale(aScaleX, aScaleY);
}

void Plant::Update()
{
    bool doUpdate = false;
    if (IsOnBoard() && mApp->mGameScene == GameScenes::SCENE_LEVEL_INTRO && mApp->IsWallnutBowlingLevel())
        doUpdate = true;
    else if (IsOnBoard() && mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_ZEN_GARDEN)
        doUpdate = true;
    else if (IsOnBoard() && mBoard->mCutScene->ShouldRunUpsellBoard())
        doUpdate = true;
    else if (!IsOnBoard() || mApp->mGameScene == GameScenes::SCENE_PLAYING)
        doUpdate = true;

    if (doUpdate)
    {
        // 巨大坚果（旅行红卡）：每 5 秒自动回血 200（上限为满血），受伤间隙持续生效
        if (mSeedType == SeedType::SEED_GIANT_WALLNUT && mPlantHealth > 0)
        {
            if (mGiantRegenCountdown <= 0)
            {
                mGiantRegenCountdown = 500;   // 5 秒
                if (mPlantHealth < mPlantMaxHealth)
                {
                    mPlantHealth += 200;
                    if (mPlantHealth > mPlantMaxHealth)
                        mPlantHealth = mPlantMaxHealth;
                }
            }
            else
            {
                mGiantRegenCountdown--;
            }
        }

        // 1.5 发射手（旅行红卡）：种下 15 秒后开放"点击免费升级为双发射手"；到点提示一次
        if (mSeedType == SeedType::SEED_PEATER_1_5 && mPeater15UpgradeCountdown > 0)
        {
            mPeater15UpgradeCountdown--;
            if (mPeater15UpgradeCountdown == 0)
            {
                mBoard->DisplayAdvice("[PEATER_1_5_UPGRADE_READY]", MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_NONE);
            }
        }

        // 火豌豆射手：脑袋后面那撮小叶子上的火在 FirePeaShooter_fire1/fire2 之间来回切换。
        // 相位按格子错开（+ mPlantCol * 3 + mRow），免得一片植物整齐划一地一起闪。
        if (mSeedType == SeedType::SEED_FIRE_PEASHOOTER)
        {
            // 这条轨道只在 head 实例的这一层有数据
            Reanimation* aHeadReanim = mApp->ReanimationTryToGet(mHeadReanimID);
            if (aHeadReanim)
            {
                int aCounter = (mBoard && IsOnBoard()) ? mBoard->mMainCounter : mApp->mAppCounter;
                int aFireIndex = (aCounter / FIRE_PEASHOOTER_FIRE_FLIP_TICKS + mPlantCol * 3 + mRow) & 1;
                FirePeaShooterApplyFireOverride(aHeadReanim, aFireIndex);
            }
        }

        UpdateAbilities();
        Animate();

        if (mPlantHealth < 0)
            Die();

        UpdateReanim();
    }
}

bool Plant::NotOnGround()
{
    if (mSeedType == SeedType::SEED_SQUASH)
    {
        if (mState == PlantState::STATE_SQUASH_RISING || mState == PlantState::STATE_SQUASH_FALLING || mState == PlantState::STATE_SQUASH_DONE_FALLING)
            return true;
    }

    return mSquished || mOnBungeeState == PlantOnBungeeState::RISING_WITH_BUNGEE || mDead;
}

Reanimation* Plant::AttachBlinkAnim(Reanimation* theReanimBody)
{
    const PlantDefinition& aPlantDef = GetPlantDefinition(mSeedType);
    LawnApp* aApp = (LawnApp*)gSexyAppBase;
    Reanimation* aAnimToAttach = theReanimBody;
    const char* aTrackToPlay = "anim_blink";
    const char* aTrackToAttach = nullptr;

    if (mSeedType == SeedType::SEED_WALLNUT || mSeedType == SeedType::SEED_TALLNUT || 
        mSeedType == SeedType::SEED_EXPLODE_O_NUT || mSeedType == SeedType::SEED_GIANT_WALLNUT)
    {
        int aHit = Rand(10);
        if (aHit < 1 && theReanimBody->TrackExists("anim_blink_twitch"))
        {
            aTrackToPlay = "anim_blink_twitch";
        }
        else
        {
            aTrackToPlay = aHit < 7 ? "anim_blink_twice" : "anim_blink_thrice";
        }
    }
    else if (mSeedType == SeedType::SEED_THREEPEATER || mSeedType == SeedType::SEED_THREE_GATLING_PEA)
    {
        int aHit = Rand(3);
        if (aHit == 0)
        {
            aTrackToPlay = "anim_blink1";
            aTrackToAttach = "anim_face1";
            ReanimatorTrackInstance* aTrackInstance = theReanimBody->GetTrackInstanceByName("anim_head1");
            aAnimToAttach = FindReanimAttachment(aTrackInstance->mAttachmentID);
        }
        else if (aHit == 1)
        {
            aTrackToPlay = "anim_blink2";
            aTrackToAttach = "anim_face2";
            ReanimatorTrackInstance* aTrackInstance = theReanimBody->GetTrackInstanceByName("anim_head2");
            aAnimToAttach = FindReanimAttachment(aTrackInstance->mAttachmentID);
        }
        else
        {
            aTrackToPlay = "anim_blink3";
            aTrackToAttach = "anim_face3";
            ReanimatorTrackInstance* aTrackInstance = theReanimBody->GetTrackInstanceByName("anim_head3");
            aAnimToAttach = FindReanimAttachment(aTrackInstance->mAttachmentID);
        }
    }
    else if (mSeedType == SeedType::SEED_SPLITPEA)
    {
        if (Rand(2) == 0)
        {
            aTrackToPlay = "anim_blink";
            aTrackToAttach = "anim_face";
            aAnimToAttach = mApp->ReanimationTryToGet(mHeadReanimID);
        }
        else
        {
            aTrackToPlay = "anim_blink2";
            aTrackToAttach = "anim_face2";
            aAnimToAttach = mApp->ReanimationTryToGet(mHeadReanimID2);
        }
    }
    else if (mSeedType == SeedType::SEED_TWINSUNFLOWER)
    {
        if (Rand(2) == 0)
        {
            aTrackToPlay = "anim_blink";
            aTrackToAttach = "anim_face";
        }
        else
        {
            aTrackToPlay = "anim_blink2";
            aTrackToAttach = "anim_face2";
        }
    }
    else if (mSeedType == SeedType::SEED_PEASHOOTER || mSeedType == SeedType::SEED_SNOWPEA || mSeedType == SeedType::SEED_REPEATER || mSeedType == SeedType::SEED_LEFTPEATER || mSeedType == SeedType::SEED_GATLINGPEA || mSeedType == SeedType::SEED_PEATER_1_5 || mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA || mSeedType == SeedType::SEED_SNOW_GATLING_PEA || mSeedType == SeedType::SEED_FIRE_PEASHOOTER || mSeedType == SeedType::SEED_FIRE_GATLING_PEA || mSeedType == SeedType::SEED_LASER_PEA || mSeedType == SeedType::SEED_WIND_PEASHOOTER)
    {
        if (theReanimBody->TrackExists("anim_stem"))
        {
            ReanimatorTrackInstance* aTrackInstance = theReanimBody->GetTrackInstanceByName("anim_stem");
            aAnimToAttach = FindReanimAttachment(aTrackInstance->mAttachmentID);
        }
        else if (theReanimBody->TrackExists("anim_idle"))
        {
            ReanimatorTrackInstance* aTrackInstance = theReanimBody->GetTrackInstanceByName("anim_idle");
            aAnimToAttach = FindReanimAttachment(aTrackInstance->mAttachmentID);
        }
    }

    if (aAnimToAttach == nullptr)
    {
        TodTrace("Missing head anim");
        return nullptr;
    }

    if (!theReanimBody->TrackExists(aTrackToPlay))
        return nullptr;

    // 眨眼动画要和身体用同一个 reanim 类型（究极电能机枪射手在无专用贴图时会退回机枪射手类型）
    ReanimationType aBlinkReanimType = aPlantDef.mReanimationType;
    if (mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA)
        aBlinkReanimType = ElectricGatlingReanimType();
    else if (mSeedType == SeedType::SEED_ELECTRIC_STARFRUIT)
        aBlinkReanimType = ElectricStarfruitReanimType();   // 眨眼用的眼睛图也要是电能版
    else if (mSeedType == SeedType::SEED_SNOW_GATLING_PEA)
        aBlinkReanimType = SnowGatlingReanimType();
    else if (mSeedType == SeedType::SEED_FIRE_GATLING_PEA)
        aBlinkReanimType = FireGatlingReanimType();   // 眨眼用的眼睛图也要是火焰版
    else if (mSeedType == SeedType::SEED_LASER_PEA)
        aBlinkReanimType = LaserPeaReanimType();      // 与场上植物同一个槽位（专用枪管贴图也在那里）
    else if (mSeedType == SeedType::SEED_HYPNOSHROOM_FUME)
        aBlinkReanimType = HypnoFumeshroomReanimType();   // 眨眼用的脑袋图也要是魅惑版

    Reanimation* aBlinkReanim = aApp->mEffectSystem->mReanimationHolder->AllocReanimation(0.0f, 0.0f, 0, aBlinkReanimType);
    aBlinkReanim->SetFramesForLayer(aTrackToPlay);
    aBlinkReanim->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_FULL_LAST_FRAME_AND_HOLD;
    aBlinkReanim->mAnimRate = 15.0f;
    aBlinkReanim->mColorOverride = theReanimBody->mColorOverride;

    if (aTrackToAttach && aAnimToAttach->TrackExists(aTrackToAttach))
    {
        aBlinkReanim->AttachToAnotherReanimation(aAnimToAttach, aTrackToAttach);
    }
    else if (aAnimToAttach->TrackExists("anim_face"))
    {
        aBlinkReanim->AttachToAnotherReanimation(aAnimToAttach, "anim_face");
    }
    else if (aAnimToAttach->TrackExists("anim_idle"))
    {
        aBlinkReanim->AttachToAnotherReanimation(aAnimToAttach, "anim_idle");
    }
    else
    {
        TodTrace("Missing anim_idle for blink");
    }

    aBlinkReanim->mFilterEffect = theReanimBody->mFilterEffect;
    return aBlinkReanim;
}

void Plant::DoBlink()
{
    mBlinkCountdown = 400 + Rand(400);

    if (NotOnGround() || mShootingCounter != 0)
        return;

    if (mSeedType == SeedType::SEED_POTATOMINE && mState != PlantState::STATE_POTATO_ARMED)
        return;

    if (mState == PlantState::STATE_CACTUS_RISING || mState == PlantState::STATE_CACTUS_HIGH || mState == PlantState::STATE_CACTUS_LOWERING ||
        mState == PlantState::STATE_MAGNETSHROOM_SUCKING || mState == PlantState::STATE_MAGNETSHROOM_CHARGING)
        return;

    EndBlink();
    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    if ((mSeedType == SeedType::SEED_TALLNUT && aBodyReanim->GetImageOverride("anim_idle") == IMAGE_REANIM_TALLNUT_CRACKED2) || 
        (mSeedType == SeedType::SEED_GARLIC && aBodyReanim->GetImageOverride("anim_face") == IMAGE_REANIM_GARLIC_BODY3))
        return;

    if (mSeedType == SeedType::SEED_WALLNUT || mSeedType == SeedType::SEED_TALLNUT || 
        mSeedType == SeedType::SEED_EXPLODE_O_NUT || mSeedType == SeedType::SEED_GIANT_WALLNUT)
    {
        mBlinkCountdown = 1000 + Rand(1000);
    }

    Reanimation* aBlinkReanim = AttachBlinkAnim(aBodyReanim);
    if (aBlinkReanim)
    {
        mBlinkReanimID = mApp->ReanimationGetID(aBlinkReanim);
    }
    aBodyReanim->AssignRenderGroupToPrefix("anim_eye", RENDER_GROUP_HIDDEN);
}

void Plant::EndBlink()
{
    if (mBlinkReanimID != ReanimationID::REANIMATIONID_NULL)
    {
        mApp->RemoveReanimation(mBlinkReanimID);
        mBlinkReanimID = ReanimationID::REANIMATIONID_NULL;

        Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
        if (aBodyReanim)
        {
            aBodyReanim->AssignRenderGroupToPrefix("anim_eye", RENDER_GROUP_NORMAL);
        }
    }
}

void Plant::UpdateBlink()
{
    if (mBlinkReanimID != ReanimationID::REANIMATIONID_NULL)
    {
        Reanimation* aBlinkReanim = mApp->ReanimationTryToGet(mBlinkReanimID);
        if (aBlinkReanim == nullptr || aBlinkReanim->mLoopCount > 0)
        {
            EndBlink();
        }
    }

    if (mIsAsleep)
        return;

    if (mBlinkCountdown > 0)
    {
        mBlinkCountdown--;
        if (mBlinkCountdown == 0)
        {
            DoBlink();
        }
    }
}

void Plant::UpdateTallnut()
{
    if (mTallnutCounterCooldown > 0)
    {
        mTallnutCounterCooldown--;
        return;
    }

    bool aHasEater = false;
    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (aZombie->mTargetPlantID == (PlantID)mBoard->mPlants.DataArrayGetID(this))
        {
            aZombie->TakeDamage(100, 0U);
            aHasEater = true;
        }
    }

    if (aHasEater)
    {
        mEatenFlashCountdown = 50;
        for (int i = 0; i < 100; i++)
        {
            int aOffX = RandRangeInt(-30, 30);
            int aOffY = RandRangeInt(-40, 20);
            ParticleEffect aEffect;
            int aR = Rand(3);
            if (aR == 0)
                aEffect = ParticleEffect::PARTICLE_TALL_NUT_BLOCK;
            else if (aR == 1)
                aEffect = ParticleEffect::PARTICLE_WALLNUT_EAT_LARGE;
            else
                aEffect = ParticleEffect::PARTICLE_POW;
            mApp->AddTodParticle(mX + 40 + aOffX, mY + aOffY, static_cast<int>(RenderLayer::RENDER_LAYER_TOP), aEffect);
        }
        mPlantHealth += 75;
        if (mPlantHealth > mPlantMaxHealth)
            mPlantHealth = mPlantMaxHealth;
    }

    mTallnutCounterCooldown = 300;
}

void Plant::AnimateNuts()
{
    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    Image* aCracked1;
    Image* aCracked2;
    const char* aTrackToOverride;
    if (mSeedType == SeedType::SEED_WALLNUT || mSeedType == SeedType::SEED_GIANT_WALLNUT)
    {
        // 巨大坚果与普通坚果同款裂纹脸（随 2x 缩放自然放大）
        aCracked1 = IMAGE_REANIM_WALLNUT_CRACKED1;
        aCracked2 = IMAGE_REANIM_WALLNUT_CRACKED2;
        aTrackToOverride = "anim_face";
    }
    else if (mSeedType == SeedType::SEED_TALLNUT)
    {
        aCracked1 = IMAGE_REANIM_TALLNUT_CRACKED1;
        aCracked2 = IMAGE_REANIM_TALLNUT_CRACKED2;
        aTrackToOverride = "anim_idle";
    }
    else return;

    int aPosX = mX + 40;
    int aPosY = mY + 10;
    if (mSeedType == SeedType::SEED_TALLNUT)
    {
        aPosY -= 32;
    }
    else if (mSeedType == SeedType::SEED_GIANT_WALLNUT)
    {
        aPosY -= 60;   // 巨大坚果 2x 更高，裂纹粒子/碎屑位置随之上移（调参点）
    }

    Image* aImageOverride = aBodyReanim->GetImageOverride(aTrackToOverride);
    if (mPlantHealth < mPlantMaxHealth / 3)
    {
        if (aImageOverride != aCracked2)
        {
            aBodyReanim->SetImageOverride(aTrackToOverride, aCracked2);
            mApp->AddTodParticle(aPosX, aPosY, mRenderOrder + 4, ParticleEffect::PARTICLE_WALLNUT_EAT_LARGE);
        }
    }
    else if (mPlantHealth < mPlantMaxHealth * 2 / 3)
    {
        if (aImageOverride != aCracked1)
        {
            aBodyReanim->SetImageOverride(aTrackToOverride, aCracked1);
            mApp->AddTodParticle(aPosX, aPosY, mRenderOrder + 4, ParticleEffect::PARTICLE_WALLNUT_EAT_LARGE);
        }
    }
    else
    {
        aBodyReanim->SetImageOverride(aTrackToOverride, nullptr);
    }

    if (IsInPlay() && !mApp->IsIZombieLevel())
    {
        if (mRecentlyEatenCountdown > 0)
        {
            aBodyReanim->mAnimRate = 0.1f;
            return;
        }

        if (aBodyReanim->mAnimRate < 1.0f && mOnBungeeState != PlantOnBungeeState::RISING_WITH_BUNGEE)
        {
            aBodyReanim->mAnimRate = RandRangeFloat(10.0f, 15.0f);
        }
    }
}

void Plant::AnimateGarlic()
{
    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
    Image* aImageOverride = aBodyReanim->GetImageOverride("anim_face");

    if (mPlantHealth < mPlantMaxHealth / 3)
    {
        if (aImageOverride != IMAGE_REANIM_GARLIC_BODY3)
        {
            aBodyReanim->SetImageOverride("anim_face", IMAGE_REANIM_GARLIC_BODY3);
            aBodyReanim->AssignRenderGroupToPrefix("Garlic_stem", RENDER_GROUP_HIDDEN);
        }
    }
    else if (mPlantHealth < mPlantMaxHealth * 2 / 3)
    {
        if (aImageOverride != IMAGE_REANIM_GARLIC_BODY2)
        {
            aBodyReanim->SetImageOverride("anim_face", IMAGE_REANIM_GARLIC_BODY2);
        }
    }
    else
    {
        aBodyReanim->SetImageOverride("anim_face", nullptr);
    }
}

void Plant::AnimatePumpkin()
{
    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
    Image* aImageOverride = aBodyReanim->GetImageOverride("Pumpkin_front");

    if (mPlantHealth < mPlantMaxHealth / 3)
    {
        if (aImageOverride != IMAGE_REANIM_PUMPKIN_DAMAGE3)
            aBodyReanim->SetImageOverride("Pumpkin_front", IMAGE_REANIM_PUMPKIN_DAMAGE3);
    }
    else if (mPlantHealth < mPlantMaxHealth * 2 / 3)
    {
        if (aImageOverride != IMAGE_REANIM_PUMPKIN_DAMAGE1)
            aBodyReanim->SetImageOverride("Pumpkin_front", IMAGE_REANIM_PUMPKIN_DAMAGE1);
    }
    else
    {
        aBodyReanim->SetImageOverride("Pumpkin_front", nullptr);
    }
}

Reanimation* Plant::GetFumeGroupPuff(bool theLeft)
{
    if (mSeedType != SeedType::SEED_FUMESHROOM_GROUP)
        return nullptr;

    return mApp->ReanimationTryToGet(theLeft ? mTravelPuffLReanimID : mTravelPuffRReanimID);
}

// 大喷菇群：把左右小喷菇对回植物当前位置。
// theLocalToPlant = false：世界坐标（游戏内 EffectSystem 按世界坐标绘制，手套搬运后需要重定位）；
// theLocalToPlant = true ：相对植物原点的偏移（图鉴预览：与植物共用 translate 后的画布）。
void Plant::SyncFumeGroupPuffs(bool theLocalToPlant)
{
    if (mSeedType != SeedType::SEED_FUMESHROOM_GROUP)
        return;

    float aBaseX = theLocalToPlant ? 0.0f : mX;
    float aBaseY = theLocalToPlant ? 0.0f : mY;

    Reanimation* aPuffL = mApp->ReanimationTryToGet(mTravelPuffLReanimID);
    if (aPuffL != nullptr)
        aPuffL->SetPosition(aBaseX - FUME_GROUP_PUFF_OFFSET_X, aBaseY + FUME_GROUP_PUFF_OFFSET_Y);

    Reanimation* aPuffR = mApp->ReanimationTryToGet(mTravelPuffRReanimID);
    if (aPuffR != nullptr)
        aPuffR->SetPosition(aBaseX + FUME_GROUP_PUFF_OFFSET_X, aBaseY + FUME_GROUP_PUFF_OFFSET_Y);
}

void Plant::UpdateTravelPuffHeads()
{
    if (mSeedType != SeedType::SEED_FUMESHROOM_GROUP)
        return;

    // 目标判定与大喷菇一致（本行 340px 攻击矩形内有僵尸才开火）
    bool aHasTarget = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY) != nullptr;

    UpdateTravelPuffHead(mPuffLShootCounter, mTravelPuffLReanimID, -1, aHasTarget);
    UpdateTravelPuffHead(mPuffRShootCounter, mTravelPuffRReanimID, 1, aHasTarget);
}

void Plant::UpdateTravelPuffHead(int& theCounter, ReanimationID theReanimID, int theYDirection, bool aHasTarget)
{
    Reanimation* aPuff = mApp->ReanimationTryToGet(theReanimID);
    if (aPuff == nullptr)
        return;

    if (theCounter > 0)
    {
        if (--theCounter == 0)
        {
            if (aHasTarget)
            {
                // 开火：小喷菇鼓起喷射动画 + 发射孢子
                PlayTravelPuffShoot(aPuff);
                FireTravelPuff(theYDirection);
                theCounter = 29;   // 下一轮前摇（与 Puff-shroom 原版节奏一致）
            }
            else
            {
                PlayTravelPuffIdle(aPuff);
            }
        }
        return;
    }

    if (aHasTarget)
    {
        PlayTravelPuffShoot(aPuff);   // 目标出现，起手蓄力动画
        theCounter = 29;
    }
    else
    {
        PlayTravelPuffIdle(aPuff);
    }
}

void Plant::PlayTravelPuffShoot(Reanimation* thePuffReanim)
{
    if (thePuffReanim->TrackExists("anim_shooting"))
    {
        thePuffReanim->mLoopType = ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD;
        thePuffReanim->mAnimRate = 35.0f;
        thePuffReanim->SetFramesForLayer("anim_shooting");
        thePuffReanim->mAnimTime = 0.0f;   // 每轮从头播放，保证动作可见
    }
}

void Plant::PlayTravelPuffIdle(Reanimation* thePuffReanim)
{
    if (thePuffReanim->mLoopType == ReanimLoopType::REANIM_LOOP)
        return;
    thePuffReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
    thePuffReanim->mAnimRate = 12.0f;
    if (thePuffReanim->TrackExists("anim_idle"))
        thePuffReanim->SetFramesForLayer("anim_idle");
}

void Plant::FireTravelPuff(int theYDirection)
{
    if (mSeedType != SeedType::SEED_FUMESHROOM_GROUP)
        return;

    // 从左右喷口发射斜向孢子：MOTION_STAR 斜飞、行判定随位置实时更新（可跨行命中边缘僵尸）
    float aOriginX = mX + (theYDirection < 0 ? 26.0f : 66.0f);
    float aOriginY = mY + 52.0f;   // 喷口跟随小喷菇蘑菇头高度（调参）
    int aRenderPosition = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PROJECTILE, mRow, 0);
    Projectile* aPuff = mBoard->AddProjectile(aOriginX, aOriginY, aRenderPosition, mRow, ProjectileType::PROJECTILE_PUFF);
    aPuff->mMotionType = ProjectileMotion::MOTION_STAR;
    aPuff->mVelX = 3.33f;
    aPuff->mVelY = 0.45f * theYDirection;   // 微斜：射程内可跨入邻行边缘
    aPuff->mDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    mApp->PlayFoley(FoleyType::FOLEY_PUFF);
}

void Plant::UpdateShooting()
{
    if (NotOnGround())
        return;

    if (mSeedType == SeedType::SEED_CARROTILLERY || mSeedType == SeedType::SEED_CELERY_STALKER)
        return; // Both plants handle their own animation action points.

    if (mSeedType == SeedType::SEED_BONK_CHOY)
    {
        if (mShootingCounter > 0)
        {
            --mShootingCounter;
            if ((mState == PlantState::STATE_BONK_PUNCH && mShootingCounter == 20) ||
                (mState == PlantState::STATE_BONK_UPPERCUT && mShootingCounter == 24) ||
                (mState == PlantState::STATE_BONK_QUAKE && mShootingCounter == 21))
                BonkChoyHit();
        }
        return;
    }

    if (mSeedType == SeedType::SEED_LOTUS_POD)
    {
        if (mShootingCounter > 0)
        {
            --mShootingCounter;
            if (mShootingCounter == 206)
                Fire(FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY), mRow, PlantWeapon::WEAPON_PRIMARY);
            if (mShootingCounter == 0)
                PlayBodyReanim(mBoard->IsPoolSquare(mPlantCol, mRow) ? "anim_water" : "anim_idle",
                    ReanimLoopType::REANIM_LOOP, 10, 25.0f);
        }
        return;
    }
    if (mSeedType == SeedType::SEED_PEPPER_PULT)
    {
        if (mShootingCounter > 0)
        {
            --mShootingCounter;
            if (mShootingCounter == 157)
                Fire(FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY), mRow, PlantWeapon::WEAPON_PRIMARY);
            if (mShootingCounter == 0)
                PlayBodyReanim(mBoard->IsPoolSquare(mPlantCol, mRow) ? "anim_water" : "anim_idle",
                    ReanimLoopType::REANIM_LOOP, 10, 30.0f);
        }
        return;
    }

    // 大喷菇群：左右小喷菇各喷各的（独立节奏，不受中间头计时影响）
    UpdateTravelPuffHeads();

    // Four shots take almost a full second, but the cactus shooting motion is
    // much shorter. Return its body to the stock 12 FPS idle as soon as that
    // motion finishes; the four-shot and ultimate timers keep running below.
    if (mSeedType == SeedType::SEED_GATLING_CACTUS &&
        (mState == PlantState::STATE_CACTUS_LOW || mState == PlantState::STATE_CACTUS_HIGH))
    {
        Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
        if (aBodyReanim->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD && aBodyReanim->mLoopCount > 0)
        {
            if (mState == PlantState::STATE_CACTUS_HIGH)
                PlayBodyReanim("anim_idlehigh", ReanimLoopType::REANIM_LOOP, 20, aBodyReanim->mDefinition->mFPS);
            else
                PlayIdleAnim(aBodyReanim->mDefinition->mFPS);
        }
    }

    // Keep the three-second barrage independent of the four-shot counter.
    if (mSeedType == SeedType::SEED_GATLING_CACTUS && mGatlingScatterCountdown > 0)
    {
        if ((mState == PlantState::STATE_CACTUS_LOW || mState == PlantState::STATE_CACTUS_HIGH) &&
            mGatlingScatterCountdown % 2 == 1)
            Fire(nullptr, mRow, PlantWeapon::WEAPON_SECONDARY);
        return;
    }

    // 三线机枪射手的大招：与 4 连发计数**解耦** —— 只要散射计时还在（3 秒 = 300 帧），
    // 就每 THREE_GATLING_ULTIMATE_INTERVAL（3 帧 = 0.03 秒）向每一行各发
    // THREE_GATLING_BULLETS_PER_ROW 颗（= 100 波、每行 100 颗），每颗各自带 ±15px 的高度浮动。
    // 逻辑必须在下面 `mShootingCounter == 0` 的早退之前：大招是"按时间"开火，不是"按轮次"开火。
    if (mSeedType == SeedType::SEED_THREE_GATLING_PEA && mGatlingScatterCountdown > 0)
    {
        const int aUltimateAge = THREE_GATLING_ULTIMATE_TICKS - mGatlingScatterCountdown;
        if (aUltimateAge % THREE_GATLING_ULTIMATE_INTERVAL == 0)
        {
            if (aUltimateAge == 0)
            {
                // 大招第一发：把三个头从"播一遍就停"切成循环开火，撑满这 3 秒
                PlayThreeGatlingShootAnim(true);
            }
            FireThreeGatlingVolley(true);
            // 留一个"还有一轮在跑"的计数，让大招结束后 UpdateShooting 尾部把三个头收回 idle
            // （大招期间本函数在下面直接 return，所以这个计数不会被消费、也不会触发 4 连发）。
            mShootingCounter = 1;
        }
        return;
    }

    if (mShootingCounter == 0)
        return;

    mShootingCounter--;

    if (mSeedType == SeedType::SEED_LIGHTNING_REED)
    {
        // 30 FPS use_action offsets: normal +4 frames, chain +3 frames.
        if (mShootingCounter == (mLightningReedChainAttack ? 94 : 87))
            FireLightningReed();
        if (mShootingCounter == 0)
            PlayBodyReanim(mBoard->IsPoolSquare(mPlantCol, mRow) ? "anim_water" : "anim_idle",
                ReanimLoopType::REANIM_LOOP, 0, 30.0f);
        return;
    }

    if (mSeedType == SeedType::SEED_LASER_BEAN)
    {
        if (mShootingCounter == 50)
            FireLaserBean();
        if (mShootingCounter == 0)
            PlayBodyReanim("anim_idle", ReanimLoopType::REANIM_LOOP, 0, 30.0f);
        return;
    }

    if (mSeedType == SeedType::SEED_POISON_PEASHOOTER)
    {
        if (mShootingCounter == 106)
        {
            Fire(FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY), mRow, PlantWeapon::WEAPON_PRIMARY);
        }
        // 该植物只在 use_action 出弹；不能继续落入计数为 1 的普通射手分支。
        return;
    }
    if (mSeedType == SeedType::SEED_OAK_ARCHER)
    {
        if (mShootingCounter == 107)
        {
            const ProjectileType aArrowType = Rand(100) < 20
                ? ProjectileType::PROJECTILE_OAK_FROST_ARROW
                : ProjectileType::PROJECTILE_OAK_ARROW;
            // The reanim arrowhead is 20 px ahead of its projectile origin.
            const int aMuzzleX = mX + 40;
            const int aMuzzleY = mY + 12;
            for (int aRow = mRow - 1; aRow <= mRow + 1; ++aRow)
            {
                if (!mBoard->RowCanHaveZombies(aRow))
                    continue;
                const int aLaneY = aMuzzleY + static_cast<int>(
                    mBoard->GetPosYBasedOnRow(aMuzzleX, aRow) -
                    mBoard->GetPosYBasedOnRow(aMuzzleX, mRow));
                const int aRenderOrder = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PROJECTILE, aRow, 0);
                Projectile* anArrow = mBoard->AddProjectile(aMuzzleX, aLaneY, aRenderOrder, aRow, aArrowType);
                anArrow->mMotionType = ProjectileMotion::MOTION_STRAIGHT;
                anArrow->mVelX = 3.33f;
                anArrow->mDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
            }
            mApp->PlayFoley(FoleyType::FOLEY_THROW);
        }
        if (mShootingCounter == 0)
            PlayBodyReanim("anim_idle", ReanimLoopType::REANIM_LOOP, 10, 30.0f);
        return;
    }
    if (mSeedType == SeedType::SEED_BLOOMERANG)
    {
        if (mShootingCounter == 66)
        {
            const ProjectileType aType = Rand(100) < 10
                ? ProjectileType::PROJECTILE_BLOOMERANG_TORNADO
                : ProjectileType::PROJECTILE_BLOOMERANG;
            const int aMuzzleX = mX + 70;
            const int aMuzzleY = mY + 20;
            Projectile* aBoomerang = mBoard->AddProjectile(aMuzzleX, aMuzzleY,
                Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PROJECTILE, mRow, 0), mRow, aType);
            aBoomerang->mVelX = 3.33f;
            aBoomerang->mBloomerangLaunchX = static_cast<float>(aMuzzleX);
            aBoomerang->mSourcePlantID = static_cast<PlantID>(mBoard->mPlants.DataArrayGetID(this));
            aBoomerang->mDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
            mApp->PlayFoley(FoleyType::FOLEY_THROW);
        }
        if (mShootingCounter == 0)
            PlayBodyReanim(mBoard->IsPoolSquare(mPlantCol, mRow) ? "anim_water" : "anim_idle",
                ReanimLoopType::REANIM_LOOP, 10, 30.0f);
        return;
    }
    if (mSeedType == SeedType::SEED_COCONUT_CANNON)
    {
        // 普攻 use_action 位于 40 帧攻击段的第 12 帧；30 FPS 下约 40 tick。
        if (mShootingCounter == 93)
        {
            Fire(nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
            mStateCountdown = 1500;
        }
        if (mShootingCounter == 1)
            PlayBodyReanim("anim_recover", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
        return;
    }

    // 激光豌豆：节奏由 mLaunchRate = LASER_PEA_LAUNCH_RATE（20 帧 = 0.2 秒）决定。
    //
    // ⚠ 这里**不播开火动画、也不占 mShootingCounter**：
    //   机枪射手的 anim_shooting 在 reanim 里有 39 帧，按 35 的动画速率要 1.1 秒 ——
    //   比 0.2 秒的节奏长五倍多，硬播会被下一发不断打断、看起来像头部抽搐。
    //   所以激光豌豆的头一直保持 anim_head_idle，视觉完全交给光束（每 20 帧亮 6 帧）。
    //   出弹时刻因此直接用 mLaunchCounter（由 UpdateShooter 每帧自减到 1），与 mShootingCounter 无关。
    if (mSeedType == SeedType::SEED_LASER_PEA)
    {
        if (mLaunchCounter == 1)
        {
            // ⚠ 必须把**目标僵尸**传给 Fire：光束的方向就是"枪口 → 目标中心"。
            // 早期版本这里写 Fire(nullptr, ...)，于是 Fire 里的方向计算走了 nullptr 分支、
            // 永远退化成"水平向右"——表现就是"能锁定别的行、但光束不斜"。
            FireLaserPea();
        }
        return;
    }

    if ((mSeedType == SeedType::SEED_FUMESHROOM || mSeedType == SeedType::SEED_FUMESHROOM_GROUP ||
         mSeedType == SeedType::SEED_HYPNOSHROOM_FUME) && mShootingCounter == 15)
    {
        int aRenderPosition = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PARTICLE, mRow, 0);
        AddAttachedParticle(mX + 85, mY + 31, aRenderPosition, ParticleEffect::PARTICLE_FUMECLOUD);
    }

    if (mSeedType == SeedType::SEED_GLOOMSHROOM)
    {
        if (mShootingCounter == 136 || mShootingCounter == 108 || mShootingCounter == 80 || mShootingCounter == 52)
        {
            int aRenderPosition = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PARTICLE, mRow, 0);
            AddAttachedParticle(mX + 40, mY + 40, aRenderPosition, ParticleEffect::PARTICLE_GLOOMCLOUD);
        }
        if (mShootingCounter == 126 || mShootingCounter == 98 || mShootingCounter == 70 || mShootingCounter == 42)
        {
            Fire(nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
        }
    }
    else if (mSeedType == SeedType::SEED_GATLING_CACTUS)
    {
        if ((mState == PlantState::STATE_CACTUS_LOW || mState == PlantState::STATE_CACTUS_HIGH) &&
            (mShootingCounter == 18 || mShootingCounter == 35 || mShootingCounter == 51 || mShootingCounter == 68))
            Fire(nullptr, mRow, PlantWeapon::WEAPON_SECONDARY);
    }
    else if (mSeedType == SeedType::SEED_GATLINGPEA || mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA ||
             mSeedType == SeedType::SEED_SNOW_GATLING_PEA || mSeedType == SeedType::SEED_FIRE_GATLING_PEA)
    {
        if (mGatlingScatterCountdown > 0)
        {
            // 散射状态（大招）：每 2 帧（0.02 s）一发，每发发射 6 颗扇形子弹
            if (mShootingCounter % 2 == 1)
            {
                Fire(nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
            }
        }
        else if (mShootingCounter == 18 || mShootingCounter == 35 || mShootingCounter == 51 || mShootingCounter == 68)
        {
            Fire(nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
        }
    }
    else if (mSeedType == SeedType::SEED_THREE_GATLING_PEA)
    {
        // 三线机枪射手普攻：与机枪射手同一套 4 连发计时（每轮 100 帧，见 LaunchThreeGatling），
        // 但每一发都向**每一行**各发一颗（FireThreeGatlingVolley）。
        // 大招期间走不到这里（UpdateShooting 开头的大招分支已经 return）。
        if (mShootingCounter == 18 || mShootingCounter == 35 || mShootingCounter == 51 || mShootingCounter == 68)
        {
            FireThreeGatlingVolley(false);

            // 开大概率成长与机枪射手同速：一轮 4 次判定（= 机枪的 4 发主子弹各掷一次）
            if (Rand(100) < 50 && mGatlingScatterChance < 100)
            {
                mGatlingScatterChance++;
            }
        }
    }
    else if (mSeedType == SeedType::SEED_CATTAIL)
    {
        if (mShootingCounter == 19)
        {
            Zombie* aZombie1 = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
            Zombie* aZombie2 = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
            Zombie* aZombie3 = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
            if (aZombie1)
            {
                Fire(aZombie1, mRow, PlantWeapon::WEAPON_PRIMARY, -12);
            }
            if (aZombie2)
            {
                Fire(aZombie2, mRow, PlantWeapon::WEAPON_PRIMARY, 0);
            }
            if (aZombie3)
            {
                Fire(aZombie3, mRow, PlantWeapon::WEAPON_PRIMARY, 12);
            }
        }
    }
    else if (mShootingCounter == 1)
    {
        if (mSeedType == SeedType::SEED_SPORESHROOM)
        {
            Fire(FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY), mRow, PlantWeapon::WEAPON_PRIMARY);
        }
        else if (mSeedType == SeedType::SEED_THREEPEATER)
        {
            for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
            {
                if (mBoard->RowCanHaveZombies(aRow))
                {
                    Fire(nullptr, aRow, PlantWeapon::WEAPON_PRIMARY);
                }
            }
        }
        else if (mSeedType == SeedType::SEED_SPLITPEA)
        {
            Reanimation* aHeadBackReanim = mApp->ReanimationTryToGet(mHeadReanimID2);
            Reanimation* aHeadFrontReanim = mApp->ReanimationTryToGet(mHeadReanimID);
            if (aHeadFrontReanim->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD && mLaunchCounter > 25)
            {
                Fire(nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
            }
            if (aHeadBackReanim->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            {
                Fire(nullptr, mRow, PlantWeapon::WEAPON_SECONDARY);
            }
        }
        else if (mState == PlantState::STATE_CACTUS_LOW)
        {
            Fire(nullptr, mRow, PlantWeapon::WEAPON_SECONDARY);
        }
        else if (IsPultPlant(mSeedType))
        {
            PlantWeapon aPlantWeapon = PlantWeapon::WEAPON_PRIMARY;
            if (mState == PlantState::STATE_KERNELPULT_BUTTER)
            {
                Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
                aBodyReanim->AssignRenderGroupToPrefix("Cornpult_butter", RENDER_GROUP_HIDDEN);
                aBodyReanim->AssignRenderGroupToPrefix("Cornpult_kernal", RENDER_GROUP_NORMAL);
                mState = PlantState::STATE_NOTREADY;
                aPlantWeapon = PlantWeapon::WEAPON_SECONDARY;
            }

            // 投手对本行僵尸是"一只一颗"：一行僵尸太多时一轮能投出十几颗，
            // 所以这里给一轮投掷封顶 MAX_PULT_PROJECTILES_PER_VOLLEY 颗（见 GameConstants.h）。
            // 迭代顺序就是 mZombies 的数组顺序（大体按出场先后），超出的僵尸本轮不再挨打。
            bool aFiredAtAny = false;
            int aFiredCount = 0;
            Zombie* aZombie = nullptr;
            while (mBoard->IterateZombies(aZombie))
            {
                if (aFiredCount >= MAX_PULT_PROJECTILES_PER_VOLLEY)
                {
                    break;
                }
                if (aZombie->mRow == mRow)
                {
                    Fire(aZombie, mRow, aPlantWeapon);
                    aFiredAtAny = true;
                    aFiredCount++;
                }
            }
            if (!aFiredAtAny)
            {
                Fire(nullptr, mRow, aPlantWeapon);
            }
        }
        else
        {
            Fire(nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
        }

        return;
    }

    if (mShootingCounter != 0)
        return;

    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    Reanimation* aHeadReanim = mApp->ReanimationTryToGet(mHeadReanimID);
    if (mSeedType == SeedType::SEED_THREEPEATER || mSeedType == SeedType::SEED_THREE_GATLING_PEA)
    {
        Reanimation* aHeadReanim2 = mApp->ReanimationGet(mHeadReanimID2);
        Reanimation* aHeadReanim3 = mApp->ReanimationGet(mHeadReanimID3);

        // 三线射手：起手时三个头是 PLAY_ONCE_AND_HOLD，播完（mLoopCount > 0）就该收回 idle。
        // 三线机枪射手：大招期间三个头被切成 REANIM_LOOP 播 anim_shootingN，
        // mLoopType 不再是 PLAY_ONCE_AND_HOLD —— 所以对这只植物必须无条件收回，
        // 否则头 1 / 头 3 会永远停在开火循环里（头 2 本来就是无条件收回的）。
        const bool aRestoreAllHeads = (mSeedType == SeedType::SEED_THREE_GATLING_PEA);

        if (aHeadReanim2->mLoopCount > 0)
        {
            if (aRestoreAllHeads || aHeadReanim->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            {
                aHeadReanim->StartBlend(20);
                aHeadReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
                aHeadReanim->SetFramesForLayer("anim_head_idle1");
                aHeadReanim->mAnimRate = aBodyReanim->mAnimRate;
                aHeadReanim->mAnimTime = aBodyReanim->mAnimTime;
            }

            aHeadReanim2->StartBlend(20);
            aHeadReanim2->mLoopType = ReanimLoopType::REANIM_LOOP;
            aHeadReanim2->SetFramesForLayer("anim_head_idle2");
            aHeadReanim2->mAnimRate = aBodyReanim->mAnimRate;
            aHeadReanim2->mAnimTime = aBodyReanim->mAnimTime;

            if (aRestoreAllHeads || aHeadReanim3->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            {
                aHeadReanim3->StartBlend(20);
                aHeadReanim3->mLoopType = ReanimLoopType::REANIM_LOOP;
                aHeadReanim3->SetFramesForLayer("anim_head_idle3");
                aHeadReanim3->mAnimRate = aBodyReanim->mAnimRate;
                aHeadReanim3->mAnimTime = aBodyReanim->mAnimTime;
            }
            
            return;
        }
    }
    else if (mSeedType == SeedType::SEED_SPLITPEA)
    {
        Reanimation* aHeadReanim2 = mApp->ReanimationGet(mHeadReanimID2);

        if (aHeadReanim->mLoopCount > 0)
        {
            aHeadReanim->StartBlend(20);
            aHeadReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
            aHeadReanim->SetFramesForLayer("anim_head_idle");
            aHeadReanim->mAnimRate = aBodyReanim->mAnimRate;
            aHeadReanim->mAnimTime = aBodyReanim->mAnimTime;
        }

        if (aHeadReanim2->mLoopCount > 0)
        {
            aHeadReanim2->StartBlend(20);
            aHeadReanim2->mLoopType = ReanimLoopType::REANIM_LOOP;
            aHeadReanim2->SetFramesForLayer("anim_splitpea_idle");
            aHeadReanim2->mAnimRate = aBodyReanim->mAnimRate;
            aHeadReanim2->mAnimTime = aBodyReanim->mAnimTime;
        }

        return;
    }
    else if (mState == PlantState::STATE_CACTUS_HIGH)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            PlayBodyReanim("anim_idlehigh", ReanimLoopType::REANIM_LOOP, 20, 0.0f);

            aBodyReanim->mAnimRate = aBodyReanim->mDefinition->mFPS;
            if (mApp->IsIZombieLevel())
            {
                aBodyReanim->mAnimRate = 0.0f;
            }

            return;
        }
    }
    else if (aHeadReanim)
    {
        if (aHeadReanim->mLoopCount > 0)
        {
            aHeadReanim->StartBlend(20);
            aHeadReanim->mLoopType = ReanimLoopType::REANIM_LOOP;
            aHeadReanim->SetFramesForLayer("anim_head_idle");
            aHeadReanim->mAnimRate = aBodyReanim->mAnimRate;
            aHeadReanim->mAnimTime = aBodyReanim->mAnimTime;
            return;
        }
    }
    else if (mSeedType == SeedType::SEED_COBCANNON)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_COBCANNON_ARMING;
            mStateCountdown = 3000;
            PlayBodyReanim("anim_unarmed_idle", ReanimLoopType::REANIM_LOOP, 20, aBodyReanim->mDefinition->mFPS);
            return;
        }
    }
    else if (aBodyReanim && aBodyReanim->mLoopCount > 0)
    {
        PlayIdleAnim(aBodyReanim->mDefinition->mFPS);
        return;
    }

    mShootingCounter = 1;
}

void Plant::Animate()
{
    if ((mSeedType == SeedType::SEED_CHERRYBOMB || mSeedType == SeedType::SEED_JALAPENO) && mApp->mGameMode != GameMode::GAMEMODE_CHALLENGE_ZEN_GARDEN)
    {
        mShakeOffsetX = RandRangeFloat(-1.0f, 1.0f);
        mShakeOffsetY = RandRangeFloat(-1.0f, 1.0f);
    }

    if (mRecentlyEatenCountdown > 0)
    {
        mRecentlyEatenCountdown--;
    }
    if (mEatenFlashCountdown > 0)
    {
        mEatenFlashCountdown--;
    }
    if (mBeghouledFlashCountdown > 0)
    {
        mBeghouledFlashCountdown--;
    }

    if (mSquished)
    {
        mFrame = 0;
        return;
    }

    if (mSeedType == SeedType::SEED_WALLNUT || mSeedType == SeedType::SEED_TALLNUT || mSeedType == SeedType::SEED_GIANT_WALLNUT)
    {
        AnimateNuts();
    }
    else if (mSeedType == SeedType::SEED_GARLIC)
    {
        AnimateGarlic();
    }
    else if (mSeedType == SeedType::SEED_PUMPKINSHELL)
    {
        AnimatePumpkin();
    }

    UpdateBlink();

    if (mAnimPing)
    {
        if (mAnimCounter < mFrameLength * mNumFrames - 1)
        {
            mAnimCounter++;
        }
        else
        {
            mAnimPing = false;
            mAnimCounter -= mFrameLength;
        }
    }
    else if (mAnimCounter > 0)
    {
        mAnimCounter--;
    }
    else
    {
        mAnimPing = true;
        mAnimCounter += mFrameLength;
    }
    mFrame = mAnimCounter / mFrameLength;
}

float PlantFlowerPotHeightOffset(SeedType theSeedType, float theFlowerPotScale)
{
    float aHeightOffset = -5.0f * theFlowerPotScale;
    float aScaleOffsetFix = 0.0f;

    switch (theSeedType)
    {
    case SeedType::SEED_CHOMPER:
    case SeedType::SEED_PLANTERN:
        aHeightOffset -= 5.0f;
        break;
    case SeedType::SEED_SCAREDYSHROOM:
        aHeightOffset += 5.0f;
        aScaleOffsetFix -= 8.0f;
        break;
    case SeedType::SEED_SUNSHROOM:
    case SeedType::SEED_PUFFSHROOM:
        aScaleOffsetFix -= 4.0f;
        break;
    case SeedType::SEED_HYPNOSHROOM:
    case SeedType::SEED_MAGNETSHROOM:
    case SeedType::SEED_PEASHOOTER:
    case SeedType::SEED_REPEATER:
    case SeedType::SEED_LEFTPEATER:
    case SeedType::SEED_PEATER_1_5:
    case SeedType::SEED_SNOWPEA:
    case SeedType::SEED_THREEPEATER:
    case SeedType::SEED_THREE_GATLING_PEA:
    case SeedType::SEED_SUNFLOWER:
    case SeedType::SEED_MARIGOLD:
    case SeedType::SEED_CABBAGEPULT:
    case SeedType::SEED_MELONPULT:
    case SeedType::SEED_TANGLEKELP:
    case SeedType::SEED_BLOVER:
    case SeedType::SEED_SPIKEWEED:
        aScaleOffsetFix -= 8.0f;
        break;
    case SeedType::SEED_SEASHROOM:
    case SeedType::SEED_POTATOMINE:
        aScaleOffsetFix -= 4.0f;
        break;
    case SeedType::SEED_LILYPAD:
        aScaleOffsetFix -= 16.0f;
        break;
    case SeedType::SEED_INSTANT_COFFEE:
        aScaleOffsetFix -= 20.0f;
        break;
    default:
        break;
    }

    return aHeightOffset + (theFlowerPotScale * aScaleOffsetFix - aScaleOffsetFix);
}

// GOTY @Patoke: 0x468A90
float PlantDrawHeightOffset(Board* theBoard, Plant* thePlant, SeedType theSeedType, int theCol, int theRow)
{
    float aHeightOffset = 0.0f;

    bool doFloating = false;
    if (Plant::IsFlying(theSeedType))
    {
        doFloating = false;
    }
    else if (theBoard == nullptr)
    {
        if (Plant::IsAquatic(theSeedType))
        {
            doFloating = true;
        }
    }
    else if (theBoard->IsPoolSquare(theCol, theRow))
    {
        doFloating = true;
    }
    else if (thePlant != nullptr && theBoard->mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM)
    {
        doFloating = true;
    }

    if (doFloating)
    {
        uint32_t aCounter = theBoard ? theBoard->mMainCounter : gLawnApp->mAppCounter;

        float aPos = theRow * PI + theCol * 0.25f * PI;
        float aTime = static_cast<float>(aCounter % 200) * (2.0f * PI / 200.0f);
        float aFloatingHeight = sin(aPos + aTime) * 2.0f;
        aHeightOffset += aFloatingHeight;
    }

    if (theBoard && (thePlant == nullptr || !thePlant->mSquished))
    {
        Plant* aPot = theBoard->GetFlowerPotAt(theCol, theRow);
        if (aPot && !aPot->mSquished && theSeedType != SeedType::SEED_FLOWERPOT)
        {
            aHeightOffset += PlantFlowerPotHeightOffset(theSeedType, 1.0f);
        }
    }

    if (theSeedType == SeedType::SEED_FLOWERPOT)
    {
        aHeightOffset += 26.0f;
    }
    else if (theSeedType == SeedType::SEED_LILYPAD)
    {
        aHeightOffset += 25.0f;
    }
    else if (theSeedType == SeedType::SEED_STARFRUIT || theSeedType == SeedType::SEED_ELECTRIC_STARFRUIT)
    {
        aHeightOffset += 10.0f;
    }
    else if (theSeedType == SeedType::SEED_TANGLEKELP)
    {
        aHeightOffset += 24.0f;
    }
    else if (theSeedType == SeedType::SEED_SEASHROOM)
    {
        aHeightOffset += 28.0f;
    }
    else if (theSeedType == SeedType::SEED_INSTANT_COFFEE)
    {
        aHeightOffset -= 20.0f;
    }
    //else if (Plant::IsFlying(theSeedType))
    //{
    //    aHeightOffset -= 30.0f;
    //}
    else if (theSeedType == SeedType::SEED_CACTUS || theSeedType == SeedType::SEED_GATLING_CACTUS)
    {
        return aHeightOffset;
    }
    else if (theSeedType == SeedType::SEED_PUMPKINSHELL)
    {
        aHeightOffset += 15.0f;
    }
    else if (theSeedType == SeedType::SEED_PUFFSHROOM)
    {
        aHeightOffset += 5.0f;
    }
    else if (theSeedType == SeedType::SEED_SCAREDYSHROOM)
    {
        aHeightOffset -= 14.0f;
    }
    else if (theSeedType == SeedType::SEED_GRAVEBUSTER)
    {
        aHeightOffset -= 40.0f;
    }
    else if (theSeedType == SeedType::SEED_SPIKEWEED || theSeedType == SeedType::SEED_SPIKEROCK)
    {
        int aBottomRow = 4;
        if (theBoard && theBoard->StageHas6Rows())
        {
            aBottomRow = 5;
        }

        if (theSeedType == SeedType::SEED_SPIKEROCK)
        {
            aHeightOffset += 6.0f;
        }

        if (theBoard && theBoard->GetFlowerPotAt(theCol, theRow) && gLawnApp->mGameMode != GameMode::GAMEMODE_CHALLENGE_ZEN_GARDEN)
        {
            aHeightOffset += 5.0f;
        }
        else if (theBoard && theBoard->StageHasRoof())
        {
            aHeightOffset += 15.0f;
        }
        else if (theBoard && theBoard->IsPoolSquare(theCol, theRow))
        {
            aHeightOffset += 0.0f;
        }
        else if (theRow == aBottomRow && theCol >= 7 && theBoard->StageHas6Rows())
        {
            aHeightOffset += 1.0f;
        }
        else if (theRow == aBottomRow && theCol < 7)
        {
            aHeightOffset += 12.0f;
        }
        else
        {
            aHeightOffset += 15.0f;
        }
    }

    return aHeightOffset;
}

void Plant::GetPeaHeadOffset(int& theOffsetX, int& theOffsetY)
{
    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);

    int aTrackIndex = 0;
    if (aBodyReanim->TrackExists("anim_stem"))
    {
        aTrackIndex = aBodyReanim->FindTrackIndex("anim_stem");
    }
    else if(aBodyReanim->TrackExists("anim_idle"))
    {
        aTrackIndex = aBodyReanim->FindTrackIndex("anim_idle");
    }

    ReanimatorTransform aTransform;
    aBodyReanim->GetCurrentTransform(aTrackIndex, &aTransform);
    theOffsetX = aTransform.mTransX;
    theOffsetY = aTransform.mTransY;
}

// GOTY @Patoke: 0x468EB0
void Plant::DrawMagnetItems(Graphics* g)
{
    float aOffsetX = 0.0f;
    float aOffsetY = PlantDrawHeightOffset(mBoard, this, mSeedType, mPlantCol, mRow);

    for (int i = 0; i < MAX_MAGNET_ITEMS; i++)
    {
        MagnetItem* aMagnetItem = &mMagnetItems[i];
        if (aMagnetItem->mItemType != MagnetItemType::MAGNET_ITEM_NONE)
        {
            int aCelRow = 0, aCelCol = 0;
            Image* aImage = nullptr;
            float aScale = 0.8f;

            if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_PAIL_1)
            {
                aImage = IMAGE_REANIM_ZOMBIE_BUCKET1;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_PAIL_2)
            {
                aImage = IMAGE_REANIM_ZOMBIE_BUCKET2;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_PAIL_3)
            {
                aImage = IMAGE_REANIM_ZOMBIE_BUCKET3;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_FOOTBALL_HELMET_1)
            {
                aImage = IMAGE_REANIM_ZOMBIE_FOOTBALL_HELMET;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_FOOTBALL_HELMET_2)
            {
                aImage = IMAGE_REANIM_ZOMBIE_FOOTBALL_HELMET2;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_FOOTBALL_HELMET_3)
            {
                aImage = IMAGE_REANIM_ZOMBIE_FOOTBALL_HELMET3;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_DOOR_1)
            {
                aImage = IMAGE_REANIM_ZOMBIE_SCREENDOOR1;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_DOOR_2)
            {
                aImage = IMAGE_REANIM_ZOMBIE_SCREENDOOR2;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_DOOR_3)
            {
                aImage = IMAGE_REANIM_ZOMBIE_SCREENDOOR3;
            }
            else if (aMagnetItem->mItemType >= MagnetItemType::MAGNET_ITEM_POGO_1 && aMagnetItem->mItemType <= MagnetItemType::MAGNET_ITEM_POGO_3)
            {
                aCelCol = static_cast<int>(aMagnetItem->mItemType) - static_cast<int>(MagnetItemType::MAGNET_ITEM_POGO_1);
                aImage = IMAGE_ZOMBIEPOGO;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_LADDER_1)
            {
                aImage = IMAGE_REANIM_ZOMBIE_LADDER_1;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_LADDER_2)
            {
                aImage = IMAGE_REANIM_ZOMBIE_LADDER_1_DAMAGE1;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_LADDER_3)
            {
                aImage = IMAGE_REANIM_ZOMBIE_LADDER_1_DAMAGE2;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_LADDER_PLACED)
            {
                aImage = IMAGE_REANIM_ZOMBIE_LADDER_5;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_JACK_IN_THE_BOX)
            {
                aImage = IMAGE_REANIM_ZOMBIE_JACKBOX_BOX;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_PICK_AXE)
            {
                aImage = IMAGE_REANIM_ZOMBIE_DIGGER_PICKAXE;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_SILVER_COIN)
            {
                aScale = 1.0f;
                aImage = IMAGE_REANIM_COIN_SILVER_DOLLAR;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_GOLD_COIN)
            {
                aScale = 1.0f;
                aImage = IMAGE_REANIM_COIN_GOLD_DOLLAR;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_DIAMOND)
            {
                aScale = 1.0f;
                aImage = IMAGE_REANIM_DIAMOND;
            }
            else if (aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_SUN ||
                     aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_SMALLSUN ||
                     aMagnetItem->mItemType == MagnetItemType::MAGNET_ITEM_LARGESUN)
            {
                continue;
            }
            else
            {
                TOD_ASSERT(false);
            }

            if (aScale == 1.0f)
            {
                g->DrawImageCel(aImage, aMagnetItem->mPosX - mX + aOffsetX, aMagnetItem->mPosY - mY + aOffsetY, aCelCol, aCelRow);
            }
            else
            {
                TodDrawImageCelScaledF(g, aImage, aMagnetItem->mPosX - mX + aOffsetX, aMagnetItem->mPosY - mY + aOffsetY, aCelCol, aCelRow, aScale, aScale);
            }
        }
    }
}

Image* Plant::GetImage(SeedType theSeedType)
{
    Image** aImages = GetPlantDefinition(theSeedType).mPlantImage;
    return aImages ? aImages[0] : nullptr;
}

void Plant::DrawShadow(Sexy::Graphics* g, float theOffsetX, float theOffsetY)
{
    if (mSeedType == SeedType::SEED_LILYPAD || mSeedType == SeedType::SEED_STARFRUIT || mSeedType == SeedType::SEED_ELECTRIC_STARFRUIT ||
        mSeedType == SeedType::SEED_TANGLEKELP || 
        mSeedType == SeedType::SEED_SEASHROOM || mSeedType == SeedType::SEED_COBCANNON || mSeedType == SeedType::SEED_SPIKEWEED || 
        mSeedType == SeedType::SEED_SPIKEROCK || mSeedType == SeedType::SEED_GRAVEBUSTER || mSeedType == SeedType::SEED_CATTAIL || 
        mOnBungeeState == PlantOnBungeeState::RISING_WITH_BUNGEE)
        return;

    if (IsOnBoard() && mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_ZEN_GARDEN && mApp->mZenGarden->mGardenType == GardenType::GARDEN_MAIN)
        return;

    int aShadowType = 0;
    float aShadowOffsetX = -3.0f;
    float aShadowOffsetY = 51.0f;
    float aScale = 1.0f;
    if (mBoard && mBoard->StageIsNight())
    {
        aShadowType = 1;
    }

    if (mSeedType == SeedType::SEED_SQUASH)
    {
        if (mBoard)
        {
            aShadowOffsetY += mBoard->GridToPixelY(mPlantCol, mRow) - mY;
        }
        aShadowOffsetY += 5.0f;
    }
    else if (mSeedType == SeedType::SEED_PUFFSHROOM)
    {
        aScale = 0.5f;
        aShadowOffsetY = 42.0f;
    }
    else if (mSeedType == SeedType::SEED_SUNSHROOM)
    {
        aShadowOffsetY = 42.0f;
        if (mState == PlantState::STATE_SUNSHROOM_SMALL)
        {
            aScale = 0.5f;
        }
        else if (mState == PlantState::STATE_SUNSHROOM_GROWING)
        {
            Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
            aScale = 0.5f + 0.5f * aBodyReanim->mAnimTime;
        }
    }
    else if (mSeedType == SeedType::SEED_UMBRELLA)
    {
        aScale = 0.5f;
        aShadowOffsetX = -7.0f;
        aShadowOffsetY = 52.0f;
    }
    else if (mSeedType == SeedType::SEED_FUMESHROOM || mSeedType == SeedType::SEED_GLOOMSHROOM ||
             mSeedType == SeedType::SEED_HYPNOSHROOM_FUME)
    {
        aScale = 1.3f;
        aShadowOffsetY = 47.0f;
    }
    else if (mSeedType == SeedType::SEED_CABBAGEPULT || mSeedType == SeedType::SEED_MELONPULT || mSeedType == SeedType::SEED_WINTERMELON)
    {
        aShadowOffsetY = 47.0f;
    }
    else if (mSeedType == SeedType::SEED_KERNELPULT)
    {
        aShadowOffsetX = 0.0f;
        aShadowOffsetY = 47.0f;
    }
    else if (mSeedType == SeedType::SEED_SCAREDYSHROOM)
    {
        aShadowOffsetX = -9.0f;
        aShadowOffsetY = 55.0f;
    }
    else if (mSeedType == SeedType::SEED_CHOMPER)
    {
        aShadowOffsetX = -21.0f;
        aShadowOffsetY = 57.0f;
    }
    else if (mSeedType == SeedType::SEED_FLOWERPOT)
    {
        aShadowOffsetX = -4.0f;
        aShadowOffsetY = 46.0f;
    }
    else if (mSeedType == SeedType::SEED_TALLNUT)
    {
        aShadowOffsetY = 54.0f;
        aScale = 1.3f;
    }
    else if (mSeedType == SeedType::SEED_PUMPKINSHELL)
    {
        aShadowOffsetY = 46.0f;
        aScale = 1.4f;
    }
    else if (mSeedType == SeedType::SEED_CACTUS || mSeedType == SeedType::SEED_GATLING_CACTUS)
    {
        aShadowOffsetX = -8.0f;
        aShadowOffsetY = 50.0f;
    }
    else if (mSeedType == SeedType::SEED_PLANTERN)
    {
        aShadowOffsetY = 57.0f;
    }
    else if (mSeedType == SeedType::SEED_INSTANT_COFFEE)
    {
        aShadowOffsetY = 71.0f;
    }
    else if (mSeedType == SeedType::SEED_GIANT_WALLNUT)
    {
        aShadowOffsetX = -33.0f;
        aShadowOffsetY = 56.0f;
        aScale = 1.7f;
    }

    if (Plant::IsFlying(mSeedType))
    {
        aShadowOffsetY += 10.0f;
        if (mBoard && (mBoard->GetTopPlantAt(mPlantCol, mRow, TOPPLANT_ONLY_NORMAL_POSITION) || mBoard->GetTopPlantAt(mPlantCol, mRow, TOPPLANT_ONLY_PUMPKIN)))
            return;
    }

    if (aShadowType == 0)
    {
        TodDrawImageCelCenterScaledF(g, IMAGE_PLANTSHADOW, theOffsetX + aShadowOffsetX, theOffsetY + aShadowOffsetY, 0, aScale, aScale);
    }
    else
    {
        TodDrawImageCelCenterScaledF(g, IMAGE_PLANTSHADOW2, theOffsetX + aShadowOffsetX, theOffsetY + aShadowOffsetY, 0, aScale, aScale);
    }
}

// GOTY @Patoke: 0x469500
void Plant::Draw(Graphics* g)
{
    float aOffsetX = 0.0f;
    float aOffsetY = PlantDrawHeightOffset(mBoard, this, mSeedType, mPlantCol, mRow);
    if (Plant::IsFlying(mSeedType) && mSquished)
    {
        aOffsetY += 30.0f;
    }

    int aImageIndex = mFrame;
    Image* aPlantImage = Plant::GetImage(mSeedType);

    if (mSquished)
    {
        if (mSeedType == SeedType::SEED_FLOWERPOT)
        {
            aOffsetY -= 15.0f;
        }
        if (mSeedType == SeedType::SEED_INSTANT_COFFEE)
        {
            aOffsetY -= 20.0f;
        }

        g->SetScale(1.0f, 0.25f, 0.0f, 0.0f);
        DrawSeedType(g, mSeedType, mImitaterType, DrawVariation::VARIATION_NORMAL, aOffsetX, 60.0f + aOffsetY);
        g->SetScale(1.0f, 1.0f, 0.0f, 0.0f);
    }
    else
    {
        bool aDrawPumpkinBack = false;
        Plant* aPumpkin = nullptr;

        if (IsOnBoard())
        {
            aPumpkin = mBoard->GetPumpkinAt(mPlantCol, mRow);
            if (aPumpkin)
            {
                Plant* aPlantInPumpkin = mBoard->GetTopPlantAt(mPlantCol, mRow, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
                if (aPlantInPumpkin)
                {
                    if (aPlantInPumpkin->mRenderOrder > aPumpkin->mRenderOrder || aPlantInPumpkin->mOnBungeeState == GETTING_GRABBED_BY_BUNGEE)
                    {
                        aPlantInPumpkin = nullptr;
                    }
                }

                if (aPlantInPumpkin == this)
                {
                    aDrawPumpkinBack = true;
                }
                if (aPlantInPumpkin == nullptr && mSeedType == SeedType::SEED_PUMPKINSHELL)
                {
                    aDrawPumpkinBack = true;
                }
            }
            else if (mSeedType == SeedType::SEED_PUMPKINSHELL)
            {
                aDrawPumpkinBack = true;
                aPumpkin = this;
            }
        }
        else if (mSeedType == SeedType::SEED_PUMPKINSHELL)
        {
            aDrawPumpkinBack = true;
            aPumpkin = this;
        }

        DrawShadow(g, aOffsetX, aOffsetY);

        if (Plant::IsFlying(mSeedType))
        {
            uint32_t aCounter = IsOnBoard() ? mBoard->mMainCounter : mApp->mAppCounter;

            float aTime = static_cast<float>(fmod((mRow * 97.0 + mPlantCol * 61.0 + static_cast<double>(aCounter)) * 0.03, 2.0 * PI));
            float aWave = sin(aTime) * 2.0f;
            aOffsetY += aWave;
        }

        if (aDrawPumpkinBack)
        {
            Reanimation* aPumpkinReanim = mApp->ReanimationGet(aPumpkin->mBodyReanimID);
            Graphics aPumpkinGraphics(*g);
            aPumpkinGraphics.mTransX += aPumpkin->mX - mX;
            aPumpkinGraphics.mTransY += aPumpkin->mY - mY;
            aPumpkinReanim->DrawRenderGroup(&aPumpkinGraphics, 1);
        }

        aOffsetX += mShakeOffsetX;
        aOffsetY += mShakeOffsetY;
        if (IsInPlay() && mApp->IsIZombieLevel())
        {
            mBoard->mChallenge->IZombieDrawPlant(g, this);
        }
        else if (mBodyReanimID != ReanimationID::REANIMATIONID_NULL)
        {
            Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
            if (aBodyReanim)
            {
                if (!mApp->Is3DAccelerated() && mSeedType == SeedType::SEED_FLOWERPOT && IsOnBoard() && 
                    aBodyReanim->mAnimRate == 0.0f && aBodyReanim->IsAnimPlaying("anim_idle"))
                {
                    mApp->mReanimatorCache->DrawCachedPlant(g, aOffsetX, aOffsetY, mSeedType, DrawVariation::VARIATION_NORMAL);
                }
                else
                {
                    aBodyReanim->Draw(g);
                }
            }
        }
        else
        {
            SeedType aSeedType = SeedType::SEED_NONE;
            if (mBoard)
            {
                aSeedType = mBoard->GetSeedTypeInCursor();
            }

            if (IsPartOfUpgradableTo(aSeedType) && mBoard->CanPlantAt(mPlantCol, mRow, aSeedType) == PlantingReason::PLANTING_OK)
            {
                g->SetColorizeImages(true);
                g->SetColor(GetFlashingColor(mBoard->mMainCounter, 90));
            }
            else if (aSeedType == SeedType::SEED_COBCANNON && mBoard->CanPlantAt(mPlantCol - 1, mRow, aSeedType) == PlantingReason::PLANTING_OK)
            {
                g->SetColorizeImages(true);
                g->SetColor(GetFlashingColor(mBoard->mMainCounter, 90));
            }
            else if (mBoard && mBoard->mTutorialState == TutorialState::TUTORIAL_SHOVEL_DIG)
            {
                g->SetColorizeImages(true);
                g->SetColor(GetFlashingColor(mBoard->mMainCounter, 90));
            }

            TodDrawImageCelF(g, aPlantImage, aOffsetX, aOffsetY, aImageIndex, 0);
            g->SetColorizeImages(false);
            if (mHighlighted)
            {
                g->SetDrawMode(Graphics::DRAWMODE_ADDITIVE);
                g->SetColorizeImages(true);
                g->SetColor(Color(255, 255, 255, 196));
                TodDrawImageCelF(g, aPlantImage, aOffsetX, aOffsetY, aImageIndex, 0);
                g->SetDrawMode(Graphics::DRAWMODE_NORMAL);
                g->SetColorizeImages(false);
            }
            else if (mEatenFlashCountdown > 0)
            {
                g->SetDrawMode(Graphics::DRAWMODE_ADDITIVE);
                g->SetColorizeImages(true);
                g->SetColor(Color(255, 255, 255, ClampInt(mEatenFlashCountdown * 3, 0, 255)));
                TodDrawImageCelF(g, aPlantImage, aOffsetX, aOffsetY, aImageIndex, 0);
                g->SetDrawMode(Graphics::DRAWMODE_NORMAL);
                g->SetColorizeImages(false);
            }
        }

        if (mSeedType == SeedType::SEED_MAGNETSHROOM && !DrawMagnetItemsOnTop())
        {
            DrawMagnetItems(g);
        }
    }
}

// GOTY @Patoke: 0x469AF0
void Plant::DrawSeedType(Graphics* g, SeedType theSeedType, SeedType theImitaterType, DrawVariation theDrawVariation, float thePosX, float thePosY)
{
    Graphics aSeedG(*g);
    int aCelRow = 0;
    int aCelCol = 2;
    float aOffsetX = 0.0f;
    float aOffsetY = 0.0f;
    SeedType aSeedType = theSeedType;
    DrawVariation aDrawVariation = theDrawVariation;

    if (theSeedType == SeedType::SEED_IMITATER && theImitaterType != SeedType::SEED_NONE)
    {
        aSeedType = theImitaterType;
        aDrawVariation = DrawVariation::VARIATION_IMITATER;
        if (theImitaterType == SeedType::SEED_HYPNOSHROOM || theImitaterType == SeedType::SEED_SQUASH || theImitaterType == SeedType::SEED_POTATOMINE ||
            theImitaterType == SeedType::SEED_GARLIC || theImitaterType == SeedType::SEED_LILYPAD)
            aDrawVariation = DrawVariation::VARIATION_IMITATER_LESS;
    }
    else if (theDrawVariation == DrawVariation::VARIATION_NORMAL && theSeedType == SeedType::SEED_TANGLEKELP)
    {
        aDrawVariation = DrawVariation::VARIATION_AQUARIUM;
    }

    if (((LawnApp*)gSexyAppBase)->mGameMode == GameMode::GAMEMODE_CHALLENGE_BIG_TIME &&
        (aSeedType == SeedType::SEED_WALLNUT || aSeedType == SeedType::SEED_SUNFLOWER || aSeedType == SeedType::SEED_MARIGOLD))
    {
        aSeedG.mScaleX *= 1.5f;
        aSeedG.mScaleY *= 1.5f;
        aOffsetX = -20.0f;
        aOffsetY = -40.0f;
    }
    if (aSeedType == SeedType::SEED_LEFTPEATER)
    {
        aOffsetX += aSeedG.mScaleX * 80.0f;
        aSeedG.mScaleX *= -1.0f;
    }

    {
        const PlantDefinition& aPlantDef = GetPlantDefinition(aSeedType);

        if (aSeedType == SeedType::SEED_GIANT_WALLNUT)
        {
            aSeedG.mScaleX *= 1.4f;
            aSeedG.mScaleY *= 1.4f;
            TodDrawImageScaledF(&aSeedG, IMAGE_REANIM_WALLNUT_BODY, thePosX - 53.0f, thePosY - 56.0f, aSeedG.mScaleX, aSeedG.mScaleY);
        }
        else if (aPlantDef.mReanimationType != ReanimationType::REANIM_NONE)
        {
            gLawnApp->mReanimatorCache->DrawCachedPlant(&aSeedG, thePosX + aOffsetX, thePosY + aOffsetY, aSeedType, aDrawVariation);
        }
        else
        {
            if (aSeedType == SeedType::SEED_KERNELPULT)
            {
                aCelRow = 2;
            }
            else if (aSeedType == SeedType::SEED_TWINSUNFLOWER)
            {
                aCelRow = 1;
            }

            Image* aPlantImage = Plant::GetImage(aSeedType);
            if (aPlantImage->mNumCols <= 2)
            {
                aCelCol = aPlantImage->mNumCols - 1;
            }

            TodDrawImageCelScaledF(&aSeedG, aPlantImage, thePosX + aOffsetX, thePosY + aOffsetY, aCelCol, aCelRow, aSeedG.mScaleX, aSeedG.mScaleY);
        }
    }
}

void DrawPacketSeedType(Graphics* g, PacketType thePacketType, SeedType theImitaterType,
                        DrawVariation theDrawVariation, float thePosX, float thePosY)
{
    if (thePacketType.mKind == PacketKind::PLANT)
    {
        Plant::DrawSeedType(g, thePacketType.PlantSeed(), theImitaterType, theDrawVariation, thePosX, thePosY);
    }
    else if (Challenge::IsZombieSeedType(thePacketType))
    {
        Graphics aSeedG(*g);
        ZombieType aZombieType = Challenge::IZombieSeedTypeToZombieType(thePacketType.SpecialSeed());
        float aOffsetX = 0.0f;
        float aOffsetY = 0.0f;
        if (aZombieType == ZombieType::ZOMBIE_DANCER)
        {
            aSeedG.mScaleX *= 0.8f;
            aSeedG.mScaleY *= 0.8f;
            aOffsetX = 20.0f;
            aOffsetY = 42.0f;
        }
        gLawnApp->mReanimatorCache->DrawCachedZombie(&aSeedG, thePosX + aOffsetX, thePosY + aOffsetY, aZombieType);
    }
}

void Plant::MouseDown(int x, int y, int theClickCount)
{
    if (theClickCount < 0)
        return;

    if (mSeedType == SeedType::SEED_COCONUT_CANNON)
    {
        if (IsOnBoard() && !mDead && !mSquished && mPlantHealth > 0 &&
            mOnBungeeState == PlantOnBungeeState::NOT_ON_BUNGEE &&
            mState == PlantState::STATE_READY && mShootingCounter == 0)
        {
            mState = PlantState::STATE_NOTREADY;
            PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
            mShootingCounter = 133;
        }
        return;
    }

    // 1.5 发射手（旅行红卡）：种下 PEATER_1_5_UPGRADE_DELAY 帧后，点击即可免费升级为双发射手
    // （不消耗阳光、不需要升级卡；替换流程与引擎的升级种植一致：先销毁原植物，再原地种新植物）
    if (mSeedType == SeedType::SEED_PEATER_1_5)
    {
        if (!IsOnBoard() || mDead || mSquished || mPlantHealth <= 0)
            return;
        if (mOnBungeeState != PlantOnBungeeState::NOT_ON_BUNGEE)
            return;   // 被蹦极抓着时不可升级（与引擎对升级卡的处理一致）

        if (mPeater15UpgradeCountdown > 0)
        {
            int aSecondsLeft = (mPeater15UpgradeCountdown + PEATER_1_5_UPGRADE_FPS - 1) / PEATER_1_5_UPGRADE_FPS;   // 向上取整到秒
            mBoard->DisplayAdvice(
                TodReplaceNumberString("[PEATER_1_5_UPGRADE_WAIT]", "{TIME}", aSecondsLeft),
                MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_NONE);
            return;
        }

        int aGridX = mPlantCol;
        int aRow = mRow;
        Die();
        mBoard->AddPlant(aGridX, aRow, SeedType::SEED_REPEATER, SeedType::SEED_NONE);
        return;
    }

    if (mState == PlantState::STATE_COBCANNON_READY)
    {
        mBoard->ClearCursor();
        mBoard->mCursorObject->mType = SeedType::SEED_NONE;
        mBoard->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_COBCANNON_TARGET;
        mBoard->mCursorObject->mSeedBankIndex = -1;
        mBoard->mCursorObject->mCoinID = CoinID::COINID_NULL;
        mBoard->mCursorObject->mCobCannonPlantID = (PlantID)mBoard->mPlants.DataArrayGetID(this);
        mBoard->mCobCannonCursorDelayCounter = 30;
        mBoard->mCobCannonMouseX = x;
        mBoard->mCobCannonMouseY = y;
    }
}

void Plant::IceZombies()
{
    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (!aZombie->IsDeadOrDying())
        {
            aZombie->HitIceTrap();
            aZombie->TakeDamage(300, 0U);
        }
    }

    mBoard->mIceTrapCounter = 300;
    TodParticleSystem* aPoolSparklyParticle = mApp->ParticleTryToGet(mBoard->mPoolSparklyParticleID);
    if (aPoolSparklyParticle)
    {
        aPoolSparklyParticle->mDontUpdate = false;
    }

    Zombie* aBossZombie = mBoard->GetBossZombie();
    if (aBossZombie)
    {
        aBossZombie->BossDestroyFireball();
    }
}

void Plant::BurnRow(int theRow)
{
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);

    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if ((aZombie->mZombieType == ZombieType::ZOMBIE_BOSS || aZombie->mRow == theRow) && aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            aZombie->RemoveColdEffects();
            aZombie->ApplyBurn();
        }
    }

    GridItem* aGridItem = nullptr;
    while (mBoard->IterateGridItems(aGridItem))
    {
        if (aGridItem->mGridY == theRow && aGridItem->mGridItemType == GridItemType::GRIDITEM_LADDER)
        {
            aGridItem->GridItemDie();
        }
    }

    Zombie* aBossZombie = mBoard->GetBossZombie();
    if (aBossZombie && aBossZombie->mFireballRow == theRow)
    {
        // 注：原版中将 Zombie::BossDestroyIceballInRow(int) 函数改为了 Zombie::BossDestroyIceball()，冰球是否位于目标行的判断则移动至此处进行
        aBossZombie->BossDestroyIceballInRow();
    }
}

void Plant::BlowAwayFliers()
{
    unsigned int aDamageFlags = 0;
    SetBit(aDamageFlags, static_cast<int>(DamageFlags::DAMAGE_FREEZE), true);

    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (!aZombie->IsDeadOrDying())
        {
            aZombie->TakeDamage(300, aDamageFlags);
            if (aZombie->IsFlying())
            {
                aZombie->mBlowingAway = true;
            }
        }
    }

    mApp->PlaySample(SOUND_BLOVER);
    mBoard->mFogBlownCountDown = 4000;
}

void Plant::KillAllPlantsNearDoom()
{
    Plant* aPlant = nullptr;
    while (mBoard->IteratePlants(aPlant))
    {
        if (aPlant->mRow == mRow && aPlant->mPlantCol == mPlantCol)
        {
            aPlant->Die();
        }
    }
}

// GOTY @Patoke: 0x46A110
void Plant::DoSpecial()
{
    int aPosX = mX + mWidth / 2;
    int aPosY = mY + mHeight / 2;
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);

    switch (mSeedType)
    {
    case SeedType::SEED_BLOVER:
    {
        if (mState != PlantState::STATE_DOINGSPECIAL)
        {
            mState = PlantState::STATE_DOINGSPECIAL;
            BlowAwayFliers();
        }
        break;
    }
    case SeedType::SEED_CHERRYBOMB:
    {
        mApp->PlayFoley(FoleyType::FOLEY_CHERRYBOMB);
        mApp->PlayFoley(FoleyType::FOLEY_JUICY);

        if (mBoard->KillAllZombiesInRadius(mRow, aPosX, aPosY, 115, 1, true, aDamageRangeFlags) >= 10)
            ReportAchievement::GiveAchievement(mApp, Explodonator, true); // @Patoke: add achievement

        mApp->AddTodParticle(aPosX, aPosY, static_cast<int>(RenderLayer::RENDER_LAYER_TOP), ParticleEffect::PARTICLE_POWIE);
        mBoard->ShakeBoard(3, -4);

        Die();
        break;
    }
    case SeedType::SEED_DOOMSHROOM:
    {
        mApp->PlaySample(SOUND_DOOMSHROOM);

        mBoard->KillAllZombiesInRadius(mRow, aPosX, aPosY, 250, 3, true, aDamageRangeFlags);
        KillAllPlantsNearDoom();

        mApp->AddTodParticle(aPosX, aPosY, static_cast<int>(RenderLayer::RENDER_LAYER_TOP), ParticleEffect::PARTICLE_DOOM);
        mBoard->AddACrater(mPlantCol, mRow)->mGridItemCounter = 18000;
        mBoard->ShakeBoard(3, -4);

        Die();
        break;
    }
    case SeedType::SEED_JALAPENO:
    {
        mApp->PlayFoley(FoleyType::FOLEY_JALAPENO_IGNITE);
        mApp->PlayFoley(FoleyType::FOLEY_JUICY);

        mBoard->DoFwoosh(mRow);
        mBoard->ShakeBoard(3, -4);

        BurnRow(mRow);
        mBoard->mIceTimer[mRow] = 20;

        Die();
        break;
    }
    case SeedType::SEED_UMBRELLA:
    {
        if (mState != PlantState::STATE_UMBRELLA_TRIGGERED && mState != PlantState::STATE_UMBRELLA_REFLECTING)
        {
            mState = PlantState::STATE_UMBRELLA_TRIGGERED;
            mStateCountdown = 5;

            PlayBodyReanim("anim_block", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 22.0f);
        }

        break;
    }
    case SeedType::SEED_ICESHROOM:
    {
        mApp->PlayFoley(FoleyType::FOLEY_FROZEN);
        IceZombies();
        mApp->AddTodParticle(aPosX, aPosY, static_cast<int>(RenderLayer::RENDER_LAYER_TOP), ParticleEffect::PARTICLE_ICE_TRAP);

        Die();
        break;
    }
    case SeedType::SEED_POTATOMINE:
    {
        aPosX = mX + mWidth / 2 - 20;
        aPosY = mY + mHeight / 2;

        mApp->PlaySample(SOUND_POTATO_MINE);
        if (mBoard->KillAllZombiesInRadius(mRow, aPosX, aPosY, 60, 0, false, aDamageRangeFlags) >= 1)
            ReportAchievement::GiveAchievement(mApp, Spudow, true); // @Patoke: add achievement

        int aRenderPosition = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_PARTICLE, mRow, 0);
        mApp->AddTodParticle(aPosX + 20.0f, aPosY, aRenderPosition, ParticleEffect::PARTICLE_POTATO_MINE);
        mBoard->ShakeBoard(3, -4);

        Die();
        break;
    }
    case SeedType::SEED_INSTANT_COFFEE:
    {
        // 唤醒目标格子里（除自身外）第一个睡眠中的植物。
        // 不能用 GetTopPlantAt：同格子蘑菇+豆子都是普通植物，谁被遍历到取决于池索引顺序，
        // 豆子常把自己当成目标导致蘑菇永不苏醒（豆子白费、蘑菇被吃）。
        Plant* aSleepingPlant = nullptr;
        Plant* aPlant = nullptr;
        while (mBoard->IteratePlants(aPlant))
        {
            if (aPlant->mPlantCol == mPlantCol && aPlant->mRow == mRow && aPlant != this && aPlant->mIsAsleep)
            {
                aSleepingPlant = aPlant;
                break;
            }
        }
        if (aSleepingPlant)
        {
            aSleepingPlant->mWakeUpCounter = 100;
        }

        mState = PlantState::STATE_DOINGSPECIAL;
        PlayBodyReanim("anim_crumble", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 22.0f);
        mApp->PlayFoley(FoleyType::FOLEY_COFFEE);

        break;
    }
    default:
        break;
    }
}

void Plant::ImitaterMorph()
{
    Die();
    Plant* aPlant = mBoard->AddPlant(mPlantCol, mRow, mImitaterType, SeedType::SEED_IMITATER);

    FilterEffect aFilter = FilterEffect::FILTER_EFFECT_WASHED_OUT;
    if (mImitaterType == SeedType::SEED_HYPNOSHROOM || mImitaterType == SeedType::SEED_SQUASH || mImitaterType == SeedType::SEED_POTATOMINE ||
        mImitaterType == SeedType::SEED_GARLIC || mImitaterType == SeedType::SEED_LILYPAD)
        aFilter = FilterEffect::FILTER_EFFECT_LESS_WASHED_OUT;

    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(aPlant->mBodyReanimID);
    if (aBodyReanim)
    {
        aBodyReanim->mFilterEffect = aFilter;
    }
    Reanimation* aHeadReanim = mApp->ReanimationTryToGet(aPlant->mHeadReanimID);
    if (aHeadReanim)
    {
        aHeadReanim->mFilterEffect = aFilter;
    }Reanimation* aHeadReanim2 = mApp->ReanimationTryToGet(aPlant->mHeadReanimID2);
    if (aHeadReanim2)
    {
        aHeadReanim2->mFilterEffect = aFilter;
    }Reanimation* aHeadReanim3 = mApp->ReanimationTryToGet(aPlant->mHeadReanimID3);
    if (aHeadReanim3)
    {
        aHeadReanim3->mFilterEffect = aFilter;
    }
}

void Plant::UpdateImitater()
{
    if (mState != PlantState::STATE_IMITATER_MORPHING)
    {
        if (mStateCountdown == 0)
        {
            mState = PlantState::STATE_IMITATER_MORPHING;
            PlayBodyReanim("anim_explode", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 26.0f);
        }
    }
    else
    {
        Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
        if (aBodyReanim->ShouldTriggerTimedEvent(0.8f))
        {
            mApp->AddTodParticle(mX + 40, mY + 40, static_cast<int>(RenderLayer::RENDER_LAYER_TOP), ParticleEffect::PARTICLE_IMITATER_MORPH);
        }
        if (aBodyReanim->mLoopCount > 0)
        {
            ImitaterMorph();
        }
    }
}

void Plant::CobCannonFire(int theTargetX, int theTargetY)
{
    TOD_ASSERT(mState == PlantState::STATE_COBCANNON_READY);

    mState = PlantState::STATE_COBCANNON_FIRING;
    mShootingCounter = 206;
    PlayBodyReanim("anim_shooting", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 20, 12.0f);

    mTargetX = theTargetX - 47.0f;
    mTargetY = theTargetY;

    Reanimation* aBodyReanim = mApp->ReanimationGet(mBodyReanimID);
    ReanimatorTrackInstance* aTrackInstance = aBodyReanim->GetTrackInstanceByName("CobCannon_Cob");
    aTrackInstance->mTrackColor = Color::White;
}

void Plant::Fire(Zombie* theTargetZombie, int theRow, PlantWeapon thePlantWeapon, int theYOffset)
{
    if (mSeedType == SeedType::SEED_FUMESHROOM || mSeedType == SeedType::SEED_FUMESHROOM_GROUP ||
        mSeedType == SeedType::SEED_HYPNOSHROOM_FUME)
    {
        DoRowAreaDamage(60, 2U);
        if (mSeedType == SeedType::SEED_HYPNOSHROOM_FUME)
        {
            // 魅惑大喷菇：这一团烟打完就掷一次骰（每次攻击 15%），命中者里"血量低于一半"的会被魅惑
            TryHypnotizeFumeTargets();
        }
        mApp->PlayFoley(FoleyType::FOLEY_FUME);
        return;
    }
    if (mSeedType == SeedType::SEED_GLOOMSHROOM)
    {
        DoRowAreaDamage(20, 2U);
        return;
    }
    if (mSeedType == SeedType::SEED_STARFRUIT)
    {
        StarFruitFire();
        return;
    }
    if (mSeedType == SeedType::SEED_ELECTRIC_STARFRUIT)
    {
        ElectricStarFruitFire();
        return;
    }

    ProjectileType aProjectileType;
    switch (mSeedType)
    {
    case SeedType::SEED_PEASHOOTER:
    case SeedType::SEED_REPEATER:
    case SeedType::SEED_THREEPEATER:
    case SeedType::SEED_THREE_GATLING_PEA:
        aProjectileType = ProjectileType::PROJECTILE_PEA;
        break;
    case SeedType::SEED_SPLITPEA:
    case SeedType::SEED_GATLINGPEA:
    case SeedType::SEED_LEFTPEATER:
    case SeedType::SEED_PEATER_1_5:
        aProjectileType = ProjectileType::PROJECTILE_PEA;
        break;
    case SeedType::SEED_SNOWPEA:
    case SeedType::SEED_SNOW_GATLING_PEA:
        aProjectileType = ProjectileType::PROJECTILE_SNOWPEA;
        break;
    case SeedType::SEED_FIRE_PEASHOOTER:
    case SeedType::SEED_FIRE_GATLING_PEA:
        // 火豌豆射手 / 火焰机枪射手：特制紫火豌豆（直击 65 伤害 + 群伤 + 命中后僵尸易伤 4 秒，
        // 见 Projectile::DoImpact / IsZombieHitBySplash）。
        // 它是"打着火的豌豆"，不是火炬树桩点燃的火球：穿过火炬树桩也不会转化。
        // 火焰机枪射手的普攻 4 连发全部走这一种子弹（不做机枪射手那 3% 电能豌豆掷骰）。
        aProjectileType = ProjectileType::PROJECTILE_PURPLE_FIRE_PEA;
        break;
    case SeedType::SEED_ELECTRIC_GATLING_PEA:
        // 究极电能机枪射手：100% 电能豌豆。
        // PROJECTILE_FIREPEA_RED 即"纯白闪电豌豆"（接触每 0.15 秒 30 伤害 + 无限穿透），
        // 与电能豌豆本是同一物，故不新增弹丸类型。
        aProjectileType = ProjectileType::PROJECTILE_FIREPEA_RED;
        break;
    case SeedType::SEED_LASER_PEA:
        // 激光豌豆：不是豌豆、也不是穿透弹丸，而是"一道不移动的光束" ——
        // 弹丸只在出生那一帧结算一次本行的贯穿伤害，随后作为纯视觉停留数帧（见 Projectile）。
        aProjectileType = ProjectileType::PROJECTILE_LASER_PEA;
        break;
    case SeedType::SEED_PUFFSHROOM:
    case SeedType::SEED_SCAREDYSHROOM:
    case SeedType::SEED_SEASHROOM:
        aProjectileType = ProjectileType::PROJECTILE_PUFF;
        break;
    case SeedType::SEED_SPORESHROOM:
        aProjectileType = ProjectileType::PROJECTILE_SPORESHROOM;
        break;
    case SeedType::SEED_POISON_PEASHOOTER:
        aProjectileType = ProjectileType::PROJECTILE_POISON_PEA;
        break;
    case SeedType::SEED_WIND_PEASHOOTER:
        // 风神豌豆射手：风神豌豆（单体 40 伤害，命中时把僵尸往回推 —— 见 Projectile::DoImpact）。
        // 它**不**参与豌豆射手那发"首发大豌豆"（下面是 mHasFiredFirstPea 的专属分支）。
        aProjectileType = ProjectileType::PROJECTILE_WIND_PEA;
        break;
    case SeedType::SEED_COCONUT_CANNON:
        aProjectileType = ProjectileType::PROJECTILE_COCONUT;
        break;
    case SeedType::SEED_LOTUS_POD:
        aProjectileType = mBoard->IsPoolSquare(mPlantCol, mRow)
            ? ProjectileType::PROJECTILE_LOTUS_TORPEDO : ProjectileType::PROJECTILE_LOTUS_SEED;
        break;
    case SeedType::SEED_CARROTILLERY:
        aProjectileType = ProjectileType::PROJECTILE_CARROT;
        break;
    case SeedType::SEED_PEPPER_PULT:
        aProjectileType = ProjectileType::PROJECTILE_PEPPER_PULT;
        break;
    case SeedType::SEED_CACTUS:
    case SeedType::SEED_GATLING_CACTUS:
    case SeedType::SEED_CATTAIL:
        aProjectileType = ProjectileType::PROJECTILE_SPIKE;
        break;
    case SeedType::SEED_CABBAGEPULT:
        aProjectileType = ProjectileType::PROJECTILE_CABBAGE;
        break;
    case SeedType::SEED_KERNELPULT:
        aProjectileType = ProjectileType::PROJECTILE_KERNEL;
        break;
    case SeedType::SEED_MELONPULT:
        aProjectileType = ProjectileType::PROJECTILE_MELON;
        break;
    case SeedType::SEED_WINTERMELON:
        aProjectileType = ProjectileType::PROJECTILE_WINTERMELON;
        break;
    case SeedType::SEED_COBCANNON:
        aProjectileType = ProjectileType::PROJECTILE_COBBIG;
        break;
    default:
        TOD_ASSERT(false);
        break;
    }
    if (mSeedType == SeedType::SEED_KERNELPULT && thePlantWeapon == PlantWeapon::WEAPON_SECONDARY)
    {
        aProjectileType = ProjectileType::PROJECTILE_BUTTER;
    }

    // 电能豌豆掷骰：机枪射手每颗子弹独立 3% 判定（散射模式的每颗在循环内另行掷骰）
    auto RollGatlingBulletType = [this](ProjectileType theBaseType) -> ProjectileType
    {
        if (mSeedType == SeedType::SEED_GATLINGPEA && Rand(100) < 3)
            return ProjectileType::PROJECTILE_FIREPEA_RED;
        return theBaseType;
    };

    // 大招（散射）每颗子弹的弹种：
    //   普通 / 究极电能 / 寒冰机枪射手 —— 沿用基弹种（外加普通机枪那 3% 电能豌豆）；
    //   火焰机枪射手 —— 每颗子弹独立掷骰：FIRE_GATLING_SCATTER_PURPLE_PERCENT% 紫火豌豆，
    //   其余为普通火豌豆。散射的其余机制（每 2 帧 2 颗、±10°、伤害 override 200）完全照抄机枪射手。
    auto RollGatlingScatterType = [this, &RollGatlingBulletType](ProjectileType theBaseType) -> ProjectileType
    {
        if (mSeedType == SeedType::SEED_FIRE_GATLING_PEA)
        {
            return Rand(100) < FIRE_GATLING_SCATTER_PURPLE_PERCENT
                ? ProjectileType::PROJECTILE_PURPLE_FIRE_PEA
                : ProjectileType::PROJECTILE_FIREBALL;
        }
        return RollGatlingBulletType(theBaseType);
    };

    ProjectileType aMainBulletType = aProjectileType;
    if ((mSeedType != SeedType::SEED_GATLINGPEA && mSeedType != SeedType::SEED_ELECTRIC_GATLING_PEA &&
         mSeedType != SeedType::SEED_SNOW_GATLING_PEA && mSeedType != SeedType::SEED_FIRE_GATLING_PEA &&
         mSeedType != SeedType::SEED_GATLING_CACTUS) ||
        mGatlingScatterCountdown == 0)
    {
        aMainBulletType = RollGatlingBulletType(aProjectileType);
        // 三线机枪射手一次开火要打满全场每一行（一轮最多 6 次 Fire），逐行都放 FOLEY_THROW
        // 会叠成 24 声/轮。只让"本行"那一次出声 —— 于是每轮 4 声，与机枪射手同量级
        // （大招里每 0.2 秒一声，正是"稳定连发"的听感）。
        if (mSeedType != SeedType::SEED_THREE_GATLING_PEA || theRow == mRow)
        {
            mApp->PlayFoley(mSeedType == SeedType::SEED_COCONUT_CANNON
                ? FoleyType::FOLEY_COB_LAUNCH : FoleyType::FOLEY_THROW);
        }
    }
    if (mSeedType == SeedType::SEED_SNOWPEA || mSeedType == SeedType::SEED_SNOW_GATLING_PEA || mSeedType == SeedType::SEED_WINTERMELON)
    {
        mApp->PlayFoley(FoleyType::FOLEY_SNOW_PEA_SPARKLES);
    }
    else if (mSeedType == SeedType::SEED_PUFFSHROOM || mSeedType == SeedType::SEED_SCAREDYSHROOM ||
             mSeedType == SeedType::SEED_SEASHROOM || mSeedType == SeedType::SEED_SPORESHROOM)
    {
        mApp->PlayFoley(FoleyType::FOLEY_PUFF);
    }

    auto GatlingCactusMuzzle = [this](const char* theBarrelTrack, int& theX, int& theY)
    {
        Reanimation* aGun = mApp->ReanimationGet(mBodyReanimID);
        ReanimatorTransform aBarrel;
        aGun->GetCurrentTransform(aGun->FindTrackIndex(theBarrelTrack), &aBarrel);
        SexyMatrix3 aBarrelMatrix;
        Reanimation::MatrixFromTransform(aBarrel, aBarrelMatrix);
        SexyVector2 aTip = aGun->mOverlayMatrix *
            (aBarrelMatrix * SexyVector2(aBarrel.mImage->GetCelWidth() * 0.5f, 0.0f));
        theX = mX + FloatRoundToInt(aTip.x);
        theY = mY + FloatRoundToInt(aTip.y - IMAGE_PROJECTILECACTUS->GetCelHeight() * 0.5f);
        if (mState == PlantState::STATE_CACTUS_HIGH)
            theY = std::max(theY, mY - 50);  // Keep the high shot inside ground-zombie hitboxes too.
    };

    int aOriginX, aOriginY;
    if (mSeedType == SeedType::SEED_PUFFSHROOM)
    {
        aOriginX = mX + 40;
        aOriginY = mY + 40;
    }
    else if (mSeedType == SeedType::SEED_SEASHROOM)
    {
        aOriginX = mX + 45;
        aOriginY = mY + 63;
    }
    else if (mSeedType == SeedType::SEED_SPORESHROOM)
    {
        aOriginX = mX + 70;
        aOriginY = mY + 18;
    }
    else if (mSeedType == SeedType::SEED_POISON_PEASHOOTER)
    {
        // 攻击帧枪口约在本体原点 (+89, +32)；出弹点使一级弹体主体贴近枪口。
        aOriginX = mX + 101;
        aOriginY = mY + 35;
    }
    else if (mSeedType == SeedType::SEED_COCONUT_CANNON)
    {
        aOriginX = mX + 65;
        aOriginY = mY + 6;
    }
    else if (mSeedType == SeedType::SEED_LOTUS_POD)
    {
        aOriginX = mX + 70;
        aOriginY = mY + (mBoard->IsPoolSquare(mPlantCol, mRow) ? 45 : 15);
    }
    else if (mSeedType == SeedType::SEED_CARROTILLERY)
    {
        aOriginX = mX + 70;
        aOriginY = mY + 5;
    }
    else if (mSeedType == SeedType::SEED_PEPPER_PULT)
    {
        aOriginX = mX + 65;
        aOriginY = mY - 20;
    }
    else if (mSeedType == SeedType::SEED_CABBAGEPULT)
    {
        aOriginX = mX + 5;
        aOriginY = mY - 12;
    }
    else if (mSeedType == SeedType::SEED_MELONPULT || mSeedType == SeedType::SEED_WINTERMELON)
    {
        aOriginX = mX + 25;
        aOriginY = mY - 46;
    }
    else if (mSeedType == SeedType::SEED_CATTAIL)
    {
        aOriginX = mX + 20;
        aOriginY = mY - 3 + theYOffset;
    }
    else if (mSeedType == SeedType::SEED_KERNELPULT && thePlantWeapon == PlantWeapon::WEAPON_PRIMARY)
    {
        aOriginX = mX + 19;
        aOriginY = mY - 37;
    }
    else if (mSeedType == SeedType::SEED_KERNELPULT && thePlantWeapon == PlantWeapon::WEAPON_SECONDARY)
    {
        aOriginX = mX + 12;
        aOriginY = mY - 56;
    }
    else if (mSeedType == SeedType::SEED_PEASHOOTER || mSeedType == SeedType::SEED_SNOWPEA || mSeedType == SeedType::SEED_REPEATER || mSeedType == SeedType::SEED_PEATER_1_5 || mSeedType == SeedType::SEED_FIRE_PEASHOOTER || mSeedType == SeedType::SEED_WIND_PEASHOOTER)
    {
        int aOffsetX, aOffsetY;
        GetPeaHeadOffset(aOffsetX, aOffsetY);
        aOriginX = mX + aOffsetX + 24;
        aOriginY = mY + aOffsetY - 33;
    }
    else if (mSeedType == SeedType::SEED_LEFTPEATER)
    {
        int aOffsetX, aOffsetY;
        GetPeaHeadOffset(aOffsetX, aOffsetY);
        aOriginX = mX + aOffsetX - 57;
        aOriginY = mY + aOffsetY - 33;
    }
    else if (mSeedType == SeedType::SEED_GATLINGPEA || mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA ||
             mSeedType == SeedType::SEED_SNOW_GATLING_PEA || mSeedType == SeedType::SEED_FIRE_GATLING_PEA)
    {
        int aOffsetX, aOffsetY;
        GetPeaHeadOffset(aOffsetX, aOffsetY);
        aOriginX = mX + aOffsetX + 34;
        aOriginY = mY + aOffsetY - 33;
    }
    else if (mSeedType == SeedType::SEED_LASER_PEA)
    {
        // 激光豌豆与机枪射手是同一套头/枪管几何（外观本来就是它），所以出膛点也用同一个 +34 偏移；
        // 再把枪管前移量 LASER_PEA_BARREL_OFFSET_X 加上 —— 与 LaserPeaShiftBarrel 里挪枪管的是同一个数，
        // 光束才会正好从枪口射出来。
        int aOffsetX, aOffsetY;
        GetPeaHeadOffset(aOffsetX, aOffsetY);
        aOriginX = mX + aOffsetX + 34 + static_cast<int>(LASER_PEA_BARREL_OFFSET_X);
        aOriginY = mY + aOffsetY - 33;
    }
    else if (mSeedType == SeedType::SEED_SPLITPEA)
    {
        int aOffsetX, aOffsetY;
        GetPeaHeadOffset(aOffsetX, aOffsetY);
        aOriginY = mY + aOffsetY - 33;

        if (thePlantWeapon == PlantWeapon::WEAPON_SECONDARY)
        {
            aOriginX = mX + aOffsetX - 64;
        }
        else
        {
            aOriginX = mX + aOffsetX + 24;
        }
    }
    else if (mSeedType == SeedType::SEED_THREEPEATER || mSeedType == SeedType::SEED_THREE_GATLING_PEA)
    {
        // 三线射手（以及它的机枪版）：出膛点固定在中头嘴边；
        // theYOffset 是三线机枪射手大招的"高度浮动"（±THREE_GATLING_HEIGHT_JITTER），
        // 普通攻击以及三线射手本体都恒为 0。弹丸的影子由 ProjectileInitialize 按目标行摆好，
        // 偏移量留在 (28, 90) 的间距窗口里，所以只需要挪出膛高度即可（见 FireThreeGatlingVolley）。
        aOriginX = mX + 45;
        aOriginY = mY + 10 + theYOffset;
    }
    else if (mSeedType == SeedType::SEED_SCAREDYSHROOM)
    {
        aOriginX = mX + 29;
        aOriginY = mY + 21;
    }
    else if (mSeedType == SeedType::SEED_GATLING_CACTUS)
    {
        const char* aBarrel = mShootingCounter == 68 ? "GatlingCactus_barrel1" :
                              mShootingCounter == 51 ? "GatlingCactus_barrel2" :
                              mShootingCounter == 18 ? "GatlingCactus_barrel4" : "GatlingCactus_barrel3";
        GatlingCactusMuzzle(aBarrel, aOriginX, aOriginY);
    }
    else if (mSeedType == SeedType::SEED_CACTUS)
    {
        if (thePlantWeapon == PlantWeapon::WEAPON_PRIMARY)
        {
            aOriginX = mX + 93;
            aOriginY = mY - 50;
        }
        else
        {
            aOriginX = mX + 70;
            aOriginY = mY + 23;
        }
    }
    else if (mSeedType == SeedType::SEED_COBCANNON)
    {
        aOriginX = mX - 44;
        aOriginY = mY - 184;
    }
    else
    {
        aOriginX = mX + 10;
        aOriginY = mY + 5;
    }
    if (mSeedType != SeedType::SEED_GATLING_CACTUS && mBoard->GetFlowerPotAt(mPlantCol, mRow))
    {
        aOriginY -= 5;
    }
    
    if (mSeedType == SeedType::SEED_SNOWPEA || mSeedType == SeedType::SEED_SNOW_GATLING_PEA)
    {
        int aRenderPosition = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_LAWN_MOWER, mRow, 1);
        mApp->AddTodParticle(aOriginX + 8, aOriginY + 13, aRenderPosition, ParticleEffect::PARTICLE_SNOWPEA_PUFF);
    }
    else if (mSeedType == SeedType::SEED_PUFFSHROOM)
    {
        int aRenderPosition = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_LAWN_MOWER, mRow, 1);
        mApp->AddTodParticle(aOriginX + 18, aOriginY + 13, aRenderPosition, ParticleEffect::PARTICLE_PUFFSHROOM_MUZZLE);
    }
    else if (mSeedType == SeedType::SEED_SCAREDYSHROOM)
    {
        int aRenderPosition = Board::MakeRenderOrder(RenderLayer::RENDER_LAYER_LAWN_MOWER, mRow, 1);
        mApp->AddTodParticle(aOriginX + 27, aOriginY + 13, aRenderPosition, ParticleEffect::PARTICLE_PUFFSHROOM_MUZZLE);
    }

    Projectile* aProjectile = nullptr;
    if (mSeedType == SeedType::SEED_THREE_GATLING_PEA && mGatlingScatterCountdown > 0)
    {
        // 三线机枪射手的大招子弹：**一颗直飞的普通豌豆**，不掷角度、不散射。
        // 它是"稳定在每一行 0.2 秒一发"的那一发（节奏与高度浮动都在 UpdateShooting /
        // FireThreeGatlingVolley 里，出膛高度已经带了 ±THREE_GATLING_HEIGHT_JITTER）。
        // 伤害沿用机枪射手散射的 mDamageOverride = 200：大招只换瞄准方式，不换强度。
        aProjectile = mBoard->AddProjectile(aOriginX, aOriginY, mRenderOrder - 1, theRow, aMainBulletType);
        aProjectile->mDamageRangeFlags = GetDamageRangeFlags(thePlantWeapon);
        aProjectile->mDamageOverride = 200;
        aProjectile->mSourcePlantID = static_cast<PlantID>(mBoard->mPlants.DataArrayGetID(this));
        aProjectile->mElectricChainSource = PlantFiresElectricChainProjectile(this);
    }
    else if (mSeedType == SeedType::SEED_GATLING_CACTUS && mGatlingScatterCountdown > 0)
    {
        constexpr float SCATTER_ANGLE = 10.0f;
        constexpr float SPIKE_SPEED = 3.33f;
        for (int i = 0; i < 2; i++)
        {
            int aSpikeOriginX, aSpikeOriginY;
            GatlingCactusMuzzle(i == 0 ? "GatlingCactus_barrel2" : "GatlingCactus_barrel4", aSpikeOriginX, aSpikeOriginY);
            float aAngleRad = DEG_TO_RAD(RandRangeFloat(-SCATTER_ANGLE, SCATTER_ANGLE));
            Projectile* aSpike = mBoard->AddProjectile(aSpikeOriginX, aSpikeOriginY, mRenderOrder - 1, theRow, ProjectileType::PROJECTILE_SPIKE);
            aSpike->mMotionType = ProjectileMotion::MOTION_STAR;
            aSpike->mVelX = SPIKE_SPEED * cos(aAngleRad);
            aSpike->mVelY = SPIKE_SPEED * sin(aAngleRad);
            aSpike->mRotation = -aAngleRad;
            aSpike->mDamageRangeFlags = GetDamageRangeFlags(thePlantWeapon);
        }
    }
    else if ((mSeedType == SeedType::SEED_GATLINGPEA || mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA ||
              mSeedType == SeedType::SEED_SNOW_GATLING_PEA || mSeedType == SeedType::SEED_FIRE_GATLING_PEA) &&
             mGatlingScatterCountdown > 0)
    {
        // 大招：每 2 帧（0.02 s）发射 6 颗 ±15° 扇形子弹，取代主子弹
        constexpr int SCATTER_COUNT = 2;
        constexpr float SCATTER_ANGLE = 10.0f;
        constexpr float PEA_SPEED = 3.33f;

        for (int i = 0; i < SCATTER_COUNT; i++)
        {
            float aAngle = RandRangeFloat(-SCATTER_ANGLE, SCATTER_ANGLE);
            float aAngleRad = DEG_TO_RAD(aAngle);

            ProjectileType aScatterType = RollGatlingScatterType(aProjectileType);
            Projectile* aScatterPea = mBoard->AddProjectile(aOriginX, aOriginY, mRenderOrder - 1, theRow, aScatterType);
            aScatterPea->mMotionType = ProjectileMotion::MOTION_STAR;
            aScatterPea->mVelX = PEA_SPEED * cos(aAngleRad);
            aScatterPea->mVelY = PEA_SPEED * sin(aAngleRad);
            aScatterPea->mDamageRangeFlags = GetDamageRangeFlags(thePlantWeapon);
            aScatterPea->mDamageOverride = 200;
            aScatterPea->mSourcePlantID = static_cast<PlantID>(mBoard->mPlants.DataArrayGetID(this));
            aScatterPea->mElectricChainSource = PlantFiresElectricChainProjectile(this);
        }
    }
    else
    {
        aProjectile = mBoard->AddProjectile(aOriginX, aOriginY, mRenderOrder - 1, theRow, aMainBulletType);
        aProjectile->mDamageRangeFlags = GetDamageRangeFlags(thePlantWeapon);
        // 链式闪电只认"这颗弹丸是哪只植物射的"：电能豌豆普通机枪射手也有 3% 概率打出，
        // 所以每颗主子弹都记下来源，由 Projectile::IsElectricChainSource() 判定究极形态。
        aProjectile->mSourcePlantID = static_cast<PlantID>(mBoard->mPlants.DataArrayGetID(this));
        aProjectile->mElectricChainSource = PlantFiresElectricChainProjectile(this);

        // 激光豌豆的光束：不移动（mVelX/Y/Z 本来是 0），但**方向**要存在 mVelX/mVelY 上
        // （单位向量，只当方向用）—— 绘制与命中判定都读它。
        // 这里朝目标僵尸的身体中心指，于是激光可以打到**本行以外的行**；
        // 没有目标时（例如三线机枪射手那种"按行盲射"的调用）退化成水平向右。
        if (mSeedType == SeedType::SEED_LASER_PEA)
        {
            float aDirX = 1.0f;
            float aDirY = 0.0f;
            if (theTargetZombie != nullptr)
            {
                Rect aTargetRect = theTargetZombie->GetZombieRect();
                const float aTargetCenterX = aTargetRect.mX + aTargetRect.mWidth * 0.5f;
                const float aTargetCenterY = aTargetRect.mY + aTargetRect.mHeight * 0.5f;
                const float aDeltaX = aTargetCenterX - static_cast<float>(aOriginX);
                const float aDeltaY = aTargetCenterY - static_cast<float>(aOriginY);
                const float aLength = sqrt(aDeltaX * aDeltaX + aDeltaY * aDeltaY);
                if (aLength > 0.01f)
                {
                    aDirX = aDeltaX / aLength;
                    aDirY = aDeltaY / aLength;
                }
                aProjectile->mTargetZombieID = mBoard->ZombieGetID(theTargetZombie);
            }
            aProjectile->mVelX = aDirX;
            aProjectile->mVelY = aDirY;
            aProjectile->mVelZ = 0.0f;
        }

        // 孤狼关卡：机枪家族（含激光豌豆这颗"一根枪管的机枪射手"）沿用同一个伤害 override
        if (mApp->IsLoneWolfLevel() && (mSeedType == SeedType::SEED_GATLINGPEA || mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA ||
                                        mSeedType == SeedType::SEED_SNOW_GATLING_PEA || mSeedType == SeedType::SEED_FIRE_GATLING_PEA ||
                                        mSeedType == SeedType::SEED_THREE_GATLING_PEA))
            aProjectile->mDamageOverride = 200;

        if (mSeedType == SeedType::SEED_LASER_PEA && mApp->IsLoneWolfLevel())
            aProjectile->mDamageOverride = 200;

        if (mSeedType == SeedType::SEED_PEASHOOTER && !mHasFiredFirstPea)
        {
            aProjectile->mDamageOverride = 300;
            aProjectile->mRenderScale = 2.0f;
            mHasFiredFirstPea = true;
        }
    }

    if (mSeedType == SeedType::SEED_GATLING_CACTUS && mGatlingScatterCountdown == 0 &&
        Rand(100) < 50 && mGatlingScatterChance < 100)
        mGatlingScatterChance++;

    // Gatling Pea: 正常模式下每发主子弹 50% 概率 +1% 散射概率；每轮开始判定开大
    if ((mSeedType == SeedType::SEED_GATLINGPEA || mSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA ||
         mSeedType == SeedType::SEED_SNOW_GATLING_PEA || mSeedType == SeedType::SEED_FIRE_GATLING_PEA) &&
        mGatlingScatterCountdown == 0)
    {
        if (Rand(100) < 50 && mGatlingScatterChance < 100)
        {
            mGatlingScatterChance++;
        }
    }

    if (IsPultPlant(mSeedType) || mSeedType == SeedType::SEED_SPORESHROOM ||
        mSeedType == SeedType::SEED_PEPPER_PULT ||
        aProjectileType == ProjectileType::PROJECTILE_LOTUS_SEED)
    {
        float aRangeX, aRangeY;
        if (theTargetZombie)
        {
            Rect aZombieRect = theTargetZombie->GetZombieRect();
            aRangeX = theTargetZombie->ZombieTargetLeadX(50.0f) - aOriginX - 30.0f;
            aRangeY = aZombieRect.mY - aOriginY;

            if (theTargetZombie->mZombiePhase == ZombiePhase::PHASE_DOLPHIN_RIDING)
            {
                aRangeX -= 60.0f;
            }
            if (theTargetZombie->mZombieType == ZombieType::ZOMBIE_POGO && theTargetZombie->mHasObject)
            {
                aRangeX -= 60.0f;
            }
            if (theTargetZombie->mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL)
            {
                aRangeX -= 40.0f;
            }
            if (theTargetZombie->mZombieType == ZombieType::ZOMBIE_BOSS)
            {
                aRangeY = mBoard->GridToPixelY(8, mRow) - aOriginY;
            }
        }
        else
        {
            aRangeX = 700.0f - aOriginX;
            aRangeY = 0.0f;
        }
        if (aRangeX < 40.0f)
        {
            aRangeX = 40.0f;
        }

        aProjectile->mMotionType = ProjectileMotion::MOTION_LOBBED;
        aProjectile->mVelX = aRangeX / 120.0f;
        aProjectile->mVelY = 0.0f;
        aProjectile->mVelZ = aRangeY / 120.0f - 7.0f;
        aProjectile->mAccZ = 0.115f;
    }
    else if (mSeedType == SeedType::SEED_CARROTILLERY)
    {
        // All four shots keep the selected target's last valid aim point.
        const float aRangeX = std::max(40.0f, static_cast<float>(mTargetX - aOriginX));
        const float aRangeY = static_cast<float>(mTargetY - aOriginY);
        aProjectile->mTargetZombieID = mTargetZombieID;
        aProjectile->mMotionType = ProjectileMotion::MOTION_LOBBED;
        aProjectile->mVelX = aRangeX / 120.0f;
        aProjectile->mVelY = 0.0f;
        aProjectile->mVelZ = aRangeY / 120.0f - 7.0f;
        aProjectile->mAccZ = 0.115f;
    }
    else if (mSeedType == SeedType::SEED_THREEPEATER || mSeedType == SeedType::SEED_THREE_GATLING_PEA)
    {
        if (theRow != mRow)
        {
            // 目标行与本行的"车道高度"之差。必须查棋盘的实际行高：
            // 草坪行距 100，泳池 / 雾夜 / 屋顶只有 85（屋顶还带斜坡），
            // 而三线射手会对全场每一行开火（行差最大 ±5）。
            float aLaneDeltaY = mBoard->GetPosYBasedOnRow(aOriginX, theRow) - mBoard->GetPosYBasedOnRow(aOriginX, mRow);

            aProjectile->mMotionType = ProjectileMotion::MOTION_THREEPEATER;

            // UpdateNormalMotion 里 mVelY 每帧乘 0.97，总位移 = v0 / (1 - 0.97) = v0 * 33.33，
            // 所以由位移反推初速度，保证弹丸正好停到目标行的车道上。
            // 旧写法写死 "3.0 * 行差"（等于 100 * 行差）：85 行高的关卡会飞过头，
            // 行差大于 1 时误差被成倍放大。
            aProjectile->mVelY = aLaneDeltaY * 0.03f;

            // 影子必须和弹丸保持"本行豌豆"的那个固定间距（草坪约 55px）：
            // CheckForCollision 用 mShadowY - mPosY > 90 判定"弹丸还没落到这一行"而整帧跳过碰撞
            // （弹丸会直接穿过僵尸飞到屏幕外），CheckForHighGround 又用 < 28 判定"已经贴地"
            // 而让弹丸当场消散 —— 两者都会表现为"子弹莫名其妙消失"。
            // 弹丸出生时影子是按目标行摆的，这里先按发射行修正回来；之后影子随 mVelY 与弹丸
            // 同步移动，间距全程不变。
            aProjectile->mShadowY -= aLaneDeltaY;
        }
    }
    else if (mSeedType == SeedType::SEED_PUFFSHROOM || mSeedType == SeedType::SEED_SEASHROOM)
    {
        aProjectile->mMotionType = ProjectileMotion::MOTION_PUFF;
    }
    else if (mSeedType == SeedType::SEED_SPLITPEA && thePlantWeapon == PlantWeapon::WEAPON_SECONDARY)
    {
        aProjectile->mMotionType = ProjectileMotion::MOTION_BACKWARDS;
    }
    else if (mSeedType == SeedType::SEED_LEFTPEATER)
    {
        aProjectile->mMotionType = ProjectileMotion::MOTION_BACKWARDS;
    }
    else if (mSeedType == SeedType::SEED_CATTAIL)
    {
        aProjectile->mVelX = 2.0f;
        aProjectile->mMotionType = ProjectileMotion::MOTION_HOMING;
        aProjectile->mTargetZombieID = mBoard->ZombieGetID(theTargetZombie);
    }
    else if (mSeedType == SeedType::SEED_COBCANNON)
    {
        aProjectile->mVelX = 0.001f;
        aProjectile->mDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
        aProjectile->mMotionType = ProjectileMotion::MOTION_LOBBED;
        aProjectile->mVelY = 0.0f;
        aProjectile->mAccZ = 0.0f;
        aProjectile->mVelZ = -8.0f;
        aProjectile->mCobTargetX = mTargetX - 40;
        aProjectile->mCobTargetRow = mBoard->PixelToGridYKeepOnBoard(mTargetX, mTargetY);
    }

    if ((mSeedType == SeedType::SEED_PEASHOOTER || mSeedType == SeedType::SEED_REPEATER) && mIsElite)
    {
        for (int i = 0; i < 2; i++)
        {
            Projectile* aWavePea = mBoard->AddProjectile(aOriginX, aOriginY, mRenderOrder - 1, theRow, aProjectileType);
            aWavePea->mDamageRangeFlags = GetDamageRangeFlags(thePlantWeapon);
            aWavePea->mMotionType = ProjectileMotion::MOTION_WAVE;
            aWavePea->mBaseY = aOriginY;
            aWavePea->mProjectileAge = i * 21;
        }
    }
}

Zombie* Plant::FindTargetZombie(int theRow, PlantWeapon thePlantWeapon)
{
    int aDamageRangeFlags = GetDamageRangeFlags(thePlantWeapon);
    Rect aAttackRect = GetPlantAttackRect(thePlantWeapon);
    int aHighestWeight = 0;
    Zombie* aBestZombie = nullptr;

    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        int aRowDeviation = aZombie->mRow - theRow;
        if (aZombie->mZombieType == ZombieType::ZOMBIE_BOSS)
        {
            aRowDeviation = 0;
        }

        if (!aZombie->mHasHead || aZombie->IsTangleKelpTarget())
        {
            if (mSeedType == SeedType::SEED_POTATOMINE || mSeedType == SeedType::SEED_CHOMPER || mSeedType == SeedType::SEED_TANGLEKELP)
            {
                continue;
            }
        }

        bool needPortalCheck = false;
        if (mApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_PORTAL_COMBAT)
        {
            if (mSeedType == SeedType::SEED_PEASHOOTER || mSeedType == SeedType::SEED_CACTUS || mSeedType == SeedType::SEED_GATLING_CACTUS ||
                mSeedType == SeedType::SEED_REPEATER || mSeedType == SeedType::SEED_PEATER_1_5)
            {
                needPortalCheck = true;
            }
        }

        if (mSeedType != SeedType::SEED_CATTAIL && mSeedType != SeedType::SEED_LASER_PEA)
        {
            if (mSeedType == SeedType::SEED_GLOOMSHROOM)
            {
                if (aRowDeviation < -1 || aRowDeviation > 1)
                {
                    continue;
                }
            }
            else if (needPortalCheck)
            {
                if (!mBoard->mChallenge->CanTargetZombieWithPortals(this, aZombie))
                {
                    continue;
                }
            }
            else if (aRowDeviation)
            {
                continue;
            }
        }

        if (aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            int aExtraRange = 0;

            if (mSeedType == SeedType::SEED_CHOMPER)
            {
                if (aZombie->mZombiePhase == ZombiePhase::PHASE_DIGGER_WALKING)
                {
                    aAttackRect.mX += 20;
                    aAttackRect.mWidth -= 20;
                }

                if (aZombie->mZombiePhase == ZombiePhase::PHASE_POGO_BOUNCING || (aZombie->mZombieType == ZombieType::ZOMBIE_BUNGEE && aZombie->mTargetCol == mPlantCol))
                {
                    continue;
                }

                if (aZombie->mIsEating || mState == PlantState::STATE_CHOMPER_BITING)
                {
                    aExtraRange = 60;
                }
            }

            if (mSeedType == SeedType::SEED_POTATOMINE)
            {
                if ((aZombie->mZombieType == ZombieType::ZOMBIE_POGO && aZombie->mHasObject) ||
                    aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT || aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT)
                {
                    continue;
                }

                if (Zombie::IsPolevaulter(aZombie->mZombieType))
                {
                    aAttackRect.mX += 40;
                    aAttackRect.mWidth -= 40;  // 原版经典土豆地雷 Bug 及“四撑杆引雷”的原理
                }

                if (aZombie->mZombieType == ZombieType::ZOMBIE_BUNGEE && aZombie->mTargetCol != mPlantCol)
                {
                    continue;
                }

                if (aZombie->mIsEating)
                {
                    aExtraRange = 30;
                }
            }

            if ((mSeedType == SeedType::SEED_EXPLODE_O_NUT && aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT) ||
                (mSeedType == SeedType::SEED_TANGLEKELP && !aZombie->mInPool && !mApp->IsCricketFightLevel()))
            {
                continue;
            }

            Rect aZombieRect = aZombie->GetZombieRect();
            if (!needPortalCheck && GetRectOverlap(aAttackRect, aZombieRect) < -aExtraRange)
            {
                continue;
            }

            ////////////////////

            int aWeight = -aZombieRect.mX;
            if (mSeedType == SeedType::SEED_CATTAIL)
            {
                aWeight = -Distance2D(mX + 40.0f, mY + 40.0f, aZombieRect.mX + aZombieRect.mWidth / 2, aZombieRect.mY + aZombieRect.mHeight / 2);
                if (aZombie->IsFlying())
                {
                    aWeight += 10000;  // 优先攻击飞行单位
                }
            }
            else if (mSeedType == SeedType::SEED_LASER_PEA)
            {
                // 激光豌豆：**不限本行**（上面的行判定已经把它排除掉了），射程与攻击矩形内的任何
                // 一行都能打；同类里取**离家最近**（最靠左）的一只，飞行僵尸额外加一个大权重 →
                // "射程内空中僵尸优先"。加成幅度取得远大于场地宽度，于是"任一飞行僵尸"都排在
                // "所有地面僵尸"前面。
                aWeight = -aZombieRect.mX;
                if (aZombie->IsFlying())
                {
                    aWeight += 100000;
                }
            }

            if (aBestZombie == nullptr || aWeight > aHighestWeight)
            {
                aHighestWeight = aWeight;
                aBestZombie = aZombie;
            }
        }
    }

    return aBestZombie;
}

int Plant::DistanceToClosestZombie()
{
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    Rect aAttackRect = GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);
    int aClosestDistance = 1000;

    Zombie* aZombie = nullptr;
    while (mBoard->IterateZombies(aZombie))
    {
        if (aZombie->mRow == mRow && aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            Rect aZombieRect = aZombie->GetZombieRect();
            int aDistance = -GetRectOverlap(aAttackRect, aZombieRect);
            if (aDistance < aClosestDistance)
            {
                aClosestDistance = std::max(aDistance, 0);
            }
        }
    }

    return aClosestDistance;
}

void Plant::Die()
{
    if (IsOnBoard() && mSeedType == SeedType::SEED_TANGLEKELP)
    {
        Zombie* aZombie = mBoard->ZombieTryToGet(mTargetZombieID);
        if (aZombie)
        {
            aZombie->DieWithLoot();
        }
    }

    mDead = true;
    RemoveEffects();

    if (!Plant::IsFlying(mSeedType) && IsOnBoard())
    {
        GridItem* aLadder = mBoard->GetLadderAt(mPlantCol, mRow);
        if (aLadder)
        {
            aLadder->GridItemDie();
        }
    }

    if (IsOnBoard())
    {
        Plant* aTopPlant = mBoard->GetTopPlantAt(mPlantCol, mRow, PlantPriority::TOPPLANT_BUNGEE_ORDER);
        Plant* aFlowerPot = mBoard->GetFlowerPotAt(mPlantCol, mRow);
        if (aFlowerPot && aTopPlant == aFlowerPot)
        {
            Reanimation* aPotReanim = mApp->ReanimationGet(aFlowerPot->mBodyReanimID);
            aPotReanim->mAnimRate = RandRangeFloat(10.0f, 15.0f);
        }
    }
}

PlantDefinition& GetPlantDefinition(SeedType theSeedType)
{
    TOD_ASSERT(theSeedType >= 0 && theSeedType < static_cast<int>(SeedType::NUM_SEED_TYPES));
    TOD_ASSERT(gPlantDefs[theSeedType].mSeedType == theSeedType);
    
    return gPlantDefs[theSeedType];
}

int Plant::GetCost(PacketType thePacketType, SeedType theImitaterType)
{
    if (thePacketType.mKind == PacketKind::SPECIAL)
    {
        switch (thePacketType.SpecialSeed())
        {
        case SpecialPacketType::SEED_BEGHOULED_BUTTON_SHUFFLE: return 100;
        case SpecialPacketType::SEED_BEGHOULED_BUTTON_CRATER: return 200;
        case SpecialPacketType::SEED_SLOT_MACHINE_SUN:
        case SpecialPacketType::SEED_SLOT_MACHINE_DIAMOND: return 0;
        case SpecialPacketType::SEED_ZOMBIQUARIUM_SNORKLE: return 100;
        case SpecialPacketType::SEED_ZOMBIQUARIUM_TROPHY: return 1000;
        case SpecialPacketType::SEED_ZOMBIE_NORMAL: return 50;
        case SpecialPacketType::SEED_ZOMBIE_TRAFFIC_CONE:
        case SpecialPacketType::SEED_ZOMBIE_POLEVAULTER: return 75;
        case SpecialPacketType::SEED_ZOMBIE_PAIL: return 125;
        case SpecialPacketType::SEED_ZOMBIE_LADDER: return 150;
        case SpecialPacketType::SEED_ZOMBIE_DIGGER: return 125;
        case SpecialPacketType::SEED_ZOMBIE_BUNGEE: return 125;
        case SpecialPacketType::SEED_ZOMBIE_FOOTBALL: return 175;
        case SpecialPacketType::SEED_ZOMBIE_BALLOON: return 150;
        case SpecialPacketType::SEED_ZOMBIE_SCREEN_DOOR: return 100;
        case SpecialPacketType::SEED_ZOMBONI: return 175;
        case SpecialPacketType::SEED_ZOMBIE_POGO: return 200;
        case SpecialPacketType::SEED_ZOMBIE_DANCER: return 350;
        case SpecialPacketType::SEED_ZOMBIE_GARGANTUAR: return 300;
        case SpecialPacketType::SEED_ZOMBIE_IMP: return 50;
        }
        TOD_ASSERT(false);
        return 0;
    }

    if (thePacketType.mKind != PacketKind::PLANT)
        return 0;

    SeedType theSeedType = thePacketType.PlantSeed();
    if (gLawnApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_BEGHOULED || gLawnApp->mGameMode == GameMode::GAMEMODE_CHALLENGE_BEGHOULED_TWIST)
    {
        if (theSeedType == SeedType::SEED_REPEATER)
        {
            return 1000;
        }
        else if (theSeedType == SeedType::SEED_FUMESHROOM)
        {
            return 500;
        }
        else if (theSeedType == SeedType::SEED_TALLNUT)
        {
            return 250;
        }
    }
    const SeedType aPlantType = theSeedType == SeedType::SEED_IMITATER && theImitaterType != SeedType::SEED_NONE
        ? theImitaterType : theSeedType;
    return GetPlantDefinition(aPlantType).mSeedCost;
}

// GOTY @Patoke: 0x46B6C0
std::string Plant::GetNameString(SeedType theSeedType, SeedType theImitaterType)
{
    const PlantDefinition& aPlantDef = GetPlantDefinition(theSeedType);
    std::string aName = StrFormat("[%s]", aPlantDef.mPlantName);
    std::string aTranslatedName = TodStringTranslate(aName);

    if (theSeedType == SeedType::SEED_IMITATER && theImitaterType != SeedType::SEED_NONE)
    {
        const PlantDefinition& aImitaterDef = GetPlantDefinition(theImitaterType);
        std::string aImitaterName = StrFormat("[%s]", aImitaterDef.mPlantName);
        std::string aTranslatedImitaterName = TodStringTranslate(aImitaterName);
        return StrFormat("%s %s", aTranslatedName.c_str(), aTranslatedImitaterName.c_str());
    }

    return aTranslatedName;
}

std::string Plant::GetToolTip(SeedType theSeedType)
{
    const PlantDefinition& aPlantDef = GetPlantDefinition(theSeedType);
    std::string aToolTip = StrFormat("[%s_TOOLTIP]", aPlantDef.mPlantName);
    return TodStringTranslate(aToolTip);
}

int Plant::GetRefreshTime(PacketType thePacketType, SeedType theImitaterType)
{
    if (thePacketType.mKind != PacketKind::PLANT)
    {
        return 0;
    }

    SeedType theSeedType = thePacketType.PlantSeed();

    if (theSeedType == SeedType::SEED_IMITATER && theImitaterType != SeedType::SEED_NONE)
    {
        const PlantDefinition& aPlantDef = GetPlantDefinition(theImitaterType);
        return aPlantDef.mRefreshTime;
    }
    else
    {
        const PlantDefinition& aPlantDef = GetPlantDefinition(theSeedType);
        return aPlantDef.mRefreshTime;
    }
}

bool Plant::IsNocturnal(SeedType theSeedtype)
{
    return
        theSeedtype == SeedType::SEED_PUFFSHROOM ||
        theSeedtype == SeedType::SEED_SEASHROOM ||
        theSeedtype == SeedType::SEED_SUNSHROOM ||
        theSeedtype == SeedType::SEED_FUMESHROOM ||
        theSeedtype == SeedType::SEED_HYPNOSHROOM ||
        theSeedtype == SeedType::SEED_DOOMSHROOM ||
        theSeedtype == SeedType::SEED_ICESHROOM ||
        theSeedtype == SeedType::SEED_MAGNETSHROOM ||
        theSeedtype == SeedType::SEED_SCAREDYSHROOM ||
        theSeedtype == SeedType::SEED_GLOOMSHROOM ||
        theSeedtype == SeedType::SEED_FUMESHROOM_GROUP ||
        theSeedtype == SeedType::SEED_HYPNOSHROOM_FUME;
}

// GOTY @Patoke: inlined 0x40FB2B
bool Plant::IsFungus(SeedType theSeedtype) 
{
    return
        theSeedtype == SeedType::SEED_PUFFSHROOM ||
        theSeedtype == SeedType::SEED_SUNSHROOM ||
        theSeedtype == SeedType::SEED_FUMESHROOM ||
        theSeedtype == SeedType::SEED_HYPNOSHROOM ||
        theSeedtype == SeedType::SEED_SCAREDYSHROOM ||
        theSeedtype == SeedType::SEED_ICESHROOM ||
        theSeedtype == SeedType::SEED_DOOMSHROOM ||
        theSeedtype == SeedType::SEED_SEASHROOM ||
        theSeedtype == SeedType::SEED_MAGNETSHROOM ||
        theSeedtype == SeedType::SEED_GLOOMSHROOM ||
        theSeedtype == SeedType::SEED_FUMESHROOM_GROUP ||
        theSeedtype == SeedType::SEED_HYPNOSHROOM_FUME ||
        theSeedtype == SeedType::SEED_SPORESHROOM;
}

bool Plant::IsAquatic(SeedType theSeedType)
{
    return
        theSeedType == SeedType::SEED_LILYPAD ||
        theSeedType == SeedType::SEED_TANGLEKELP ||
        theSeedType == SeedType::SEED_SEASHROOM ||
        theSeedType == SeedType::SEED_CATTAIL;
}

// 投手类植物：一次投掷会打出一颗抛射弹丸的植物（弹丸走 MOTION_LOBBED，见 Fire()）。
// 注意不含玉米加农炮：它是单发大招，不参与"每只僵尸各一颗"的连投。
bool Plant::IsPultPlant(SeedType theSeedType)
{
    return
        theSeedType == SeedType::SEED_CABBAGEPULT ||
        theSeedType == SeedType::SEED_KERNELPULT ||
        theSeedType == SeedType::SEED_MELONPULT ||
        theSeedType == SeedType::SEED_WINTERMELON;
}

// GOTY @Patoke: 0x469543
bool Plant::IsFlying(SeedType theSeedtype)
{
    return theSeedtype == SeedType::SEED_INSTANT_COFFEE;
}

bool Plant::IsUpgrade(SeedType theSeedtype)
{
    return 
        theSeedtype == SeedType::SEED_GATLINGPEA || 
        theSeedtype == SeedType::SEED_WINTERMELON || 
        theSeedtype == SeedType::SEED_TWINSUNFLOWER || 
        theSeedtype == SeedType::SEED_SPIKEROCK || 
        theSeedtype == SeedType::SEED_COBCANNON || 
        theSeedtype == SeedType::SEED_GOLD_MAGNET || 
        theSeedtype == SeedType::SEED_GLOOMSHROOM || 
        theSeedtype == SeedType::SEED_CATTAIL ||
        theSeedtype == SeedType::SEED_FUMESHROOM_GROUP ||
        theSeedtype == SeedType::SEED_ELECTRIC_GATLING_PEA ||
        theSeedtype == SeedType::SEED_ELECTRIC_STARFRUIT;
}

bool Plant::IsRedCard(SeedType theSeedtype)
{
    // 红卡：旅行专属高阶卡级（对标紫卡 IsUpgrade 的全局观感列表）。
    // 巨大坚果（旅行专属；保龄球 2 作为滚球出现时同样显示红卡，同物种同卡）、
    // 1.5 发射手（旅行专属，贴图 = 去掉眉毛的双发射手）、
    // 究极电能机枪射手（旅行专属，贴图 = 主体/枪管变白的机枪射手）、
    // 究极电能星星果（旅行专属，贴图 = 主体/眼睛变电光蓝的杨桃）、
    // 火豌豆射手（旅行专属，贴图 = 带火的豌豆射手，叶子位置被火焰取代）、
    // 激光豌豆（旅行专属，外观 = 只有一根枪管的机枪射手，每 0.8 秒一道贯穿激光）、
    // 风神豌豆射手（旅行专属，贴图 = 加上三叶草叶子的豌豆射手，每发 40 点并击退僵尸）。
    return theSeedtype == SeedType::SEED_GIANT_WALLNUT ||
           theSeedtype == SeedType::SEED_PEATER_1_5 ||
           theSeedtype == SeedType::SEED_ELECTRIC_GATLING_PEA ||
           theSeedtype == SeedType::SEED_ELECTRIC_STARFRUIT ||
           theSeedtype == SeedType::SEED_FIRE_PEASHOOTER ||
           theSeedtype == SeedType::SEED_LASER_PEA ||
           theSeedtype == SeedType::SEED_WIND_PEASHOOTER;
}

Rect Plant::GetPlantRect()
{
    Rect aRect;
    if (mSeedType == SeedType::SEED_TALLNUT)
    {
        aRect = Rect(mX + 10, mY, mWidth, mHeight);
    }
    else if (mSeedType == SeedType::SEED_GIANT_WALLNUT)
    {
        // 巨大坚果占两格：受击/啃食矩形展宽到两格（80px × 2），僵尸在两格任一处都能咬到
        aRect = Rect(mX + 10, mY, 150, mHeight);
    }
    else if (mSeedType == SeedType::SEED_PUMPKINSHELL)
    {
        aRect = Rect(mX, mY, mWidth - 20, mHeight);
    }
    else if (mSeedType == SeedType::SEED_COBCANNON)
    {
        aRect = Rect(mX, mY, 140, 80);
    }
    else
    {
        aRect = Rect(mX + 10, mY, mWidth - 20, mHeight);
    }

    return aRect;
}

Rect Plant::GetPlantAttackRect(PlantWeapon thePlantWeapon)
{
    Rect aRect;
    if (mApp->IsWallnutBowlingLevel())
    {
        aRect = Rect(mX, mY, mWidth - 20, mHeight);
    }
    else if (thePlantWeapon == PlantWeapon::WEAPON_SECONDARY && mSeedType == SeedType::SEED_SPLITPEA)
    {
        aRect = Rect(0, mY, mX + 16, mHeight);
    }
    else switch (mSeedType)
    {
    case SeedType::SEED_LEFTPEATER:     aRect = Rect(0,             mY,             mX,                 mHeight);               break;
    case SeedType::SEED_SQUASH:         aRect = Rect(mX + 20,       mY,             mWidth - 35,        mHeight);               break;
    case SeedType::SEED_CHOMPER:        aRect = Rect(mX + 80,       mY,             40,                 mHeight);               break;
    case SeedType::SEED_SPIKEWEED:
    case SeedType::SEED_SPIKEROCK:      aRect = Rect(mX + 20,       mY,             mWidth - 50,        mHeight);               break;
    case SeedType::SEED_POTATOMINE:     aRect = Rect(mX,            mY,             mWidth - 25,        mHeight);               break;
    case SeedType::SEED_TORCHWOOD:      aRect = Rect(mX + 50,       mY,             30,                 mHeight);               break;
    case SeedType::SEED_LASER_BEAN:     aRect = Rect(mX + 55,       mY,             BOARD_WIDTH,        mHeight);               break;
    case SeedType::SEED_PUFFSHROOM:
    case SeedType::SEED_SEASHROOM:      aRect = Rect(mX + 60,       mY,             230,                mHeight);               break;
    case SeedType::SEED_FUMESHROOM:
    case SeedType::SEED_FUMESHROOM_GROUP:
    case SeedType::SEED_HYPNOSHROOM_FUME: aRect = Rect(mX + 60,      mY,             340,                mHeight);               break;
    case SeedType::SEED_GLOOMSHROOM:    aRect = Rect(mX - 80,       mY - 80,        240,                240);                   break;
    case SeedType::SEED_TANGLEKELP:     aRect = Rect(mX,            mY,             mWidth,             mHeight);               break;
    case SeedType::SEED_CATTAIL:        aRect = Rect(-BOARD_WIDTH,  -BOARD_HEIGHT,  BOARD_WIDTH * 2,    BOARD_HEIGHT * 2);      break;
    default:                            aRect = Rect(mX + 60,       mY,             BOARD_WIDTH,        mHeight);               break;
    }

    return aRect;
}

void Plant::PreloadPlantResources(SeedType theSeedType)
{
    const PlantDefinition& aPlantDef = GetPlantDefinition(theSeedType);

    // 究极电能机枪射手：尽早装载专用贴图并确定实际使用的 reanim 类型
    //（卡面/图鉴/光标预览都可能在种植之前先建好 Atlas）
    ReanimationType aReanimType = aPlantDef.mReanimationType;
    if (theSeedType == SeedType::SEED_ELECTRIC_GATLING_PEA)
        aReanimType = ElectricGatlingReanimType();
    else if (theSeedType == SeedType::SEED_ELECTRIC_STARFRUIT)
        aReanimType = ElectricStarfruitReanimType();
    else if (theSeedType == SeedType::SEED_SNOW_GATLING_PEA)
        aReanimType = SnowGatlingReanimType();
    else if (theSeedType == SeedType::SEED_FIRE_GATLING_PEA)
        aReanimType = FireGatlingReanimType();
    else if (theSeedType == SeedType::SEED_LASER_PEA)
        aReanimType = LaserPeaReanimType();
    else if (theSeedType == SeedType::SEED_HYPNOSHROOM_FUME)
        aReanimType = HypnoFumeshroomReanimType();

    if (aReanimType != ReanimationType::REANIM_NONE)
    {
        ReanimatorEnsureDefinitionLoaded(aReanimType, true);
    }

    if (theSeedType == SeedType::SEED_CHERRYBOMB)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE_CHARRED, true);
    }
    else if (theSeedType == SeedType::SEED_JALAPENO)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_JALAPENO_FIRE, true);
    }
    else if (theSeedType == SeedType::SEED_TORCHWOOD)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_FIRE_PEA, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_JALAPENO_FIRE, true);
    }
    else if (theSeedType == SeedType::SEED_FIRE_PEASHOOTER)
    {
        // 火豌豆射手：先换好专用贴图（定义槽位是 REANIM_NO_ATLAS，换图不挑时机，只是尽早定下来），
        // 再预载弹丸用的火球 reanim —— 场上可能压根没有火炬树桩，不能指望它替我们加载。
        FirePeaShooterHasCustomArt();
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_FIRE_PEA, true);
    }
    else if (theSeedType == SeedType::SEED_SPORESHROOM)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SPORESHROOM_PROJECTILE, true);
    }
    else if (theSeedType == SeedType::SEED_OAK_ARCHER)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_OAK_ARROW, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_OAK_FROST_ARROW, true);
    }
    else if (theSeedType == SeedType::SEED_BLOOMERANG)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_BLOOMERANG_PROJECTILE, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_BLOOMERANG_TORNADO, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_BLOOMERANG_HIT, true);
    }
    else if (theSeedType == SeedType::SEED_LIGHTNING_REED)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LIGHTNING_REED_BOLT, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LIGHTNING_REED_CHAIN, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LIGHTNING_REED_HIT, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LIGHTNING_REED_CHAIN_HIT, true);
    }
    else if (theSeedType == SeedType::SEED_LASER_BEAN)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LASER_BEAN_BEAM, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LASER_BEAN_HIT, true);
    }
    else if (theSeedType == SeedType::SEED_PEPPER_PULT)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_PEPPER_PULT_PROJECTILE, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_PEPPER_PULT_HIT, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_PEPPER_PULT_BLUE_BURN, true);
    }
    else if (theSeedType == SeedType::SEED_CELERY_STALKER)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CELERY_STALKER_EFFECT, true);
    }
    else if (theSeedType == SeedType::SEED_POISON_PEASHOOTER)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_POISON_PEA_PROJECTILE, true);
    }
    else if (theSeedType == SeedType::SEED_COCONUT_CANNON)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_COCONUT_PROJECTILE, true);
    }
    else if (theSeedType == SeedType::SEED_LOTUS_POD)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LOTUS_SEED, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LOTUS_TORPEDO, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LOTUS_HIT, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LOTUS_VORTEX, true);
    }
    else if (theSeedType == SeedType::SEED_CARROTILLERY)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CARROT_BULLET, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CARROT_HIT, true);
    }
    else if (Plant::IsNocturnal(theSeedType))
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SLEEPING, true);
    }
}

void Plant::PlayIdleAnim(float theRate)
{
    Reanimation* aBodyReanim = mApp->ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim)
    {
        PlayBodyReanim("anim_idle", ReanimLoopType::REANIM_LOOP, 20, theRate);
        if (mApp->IsIZombieLevel())
        {
            aBodyReanim->mAnimRate = 0.0f;
        }
    }
}

void Plant::StartSporeGrowth()
{
    TOD_ASSERT(mSeedType == SeedType::SEED_SPORESHROOM);
    mState = PlantState::STATE_SPORESHROOM_GROWING;
    mShootingCounter = 0;
    mLaunchCounter = mLaunchRate;
    PlayBodyReanim("anim_grow", ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0, 30.0f);
}
