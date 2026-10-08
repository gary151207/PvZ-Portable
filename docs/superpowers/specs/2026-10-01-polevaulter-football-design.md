# 设计：橄榄撑杆跳僵尸（Pole-Vaulting Football Zombie）

日期：2026-10-01
状态：已确认

> 对应用户请求：加入新僵尸「橄榄撑杆跳僵尸」。**旅行模式专属**；在旅行模式 11 轮完整路线里
> **第 5 轮**开始刷新，**同时普通撑杆跳僵尸**也进池、此后一直在出怪列表里；
> 贴图 = 普通撑杆跳僵尸戴上橄榄球头盔；血量为撑杆跳僵尸本体血量 + 橄榄球头盔血量；
> **没有**橄榄球僵尸那 50% 减伤；其余与普通撑杆跳僵尸一样。

## 背景

- 旅行模式 11 轮路线的**随轮解锁出怪池**在 `Challenge::InitZombieWavesTravelJourney()`，
  第 5 轮原本只解锁潜水 + 橄榄球；**撑杆跳僵尸此前不在池里**。
- 引擎的橄榄球头盔是一类防具（`HelmType::HELMTYPE_FOOTBALL`）：`mHelmHealth = 1400`，
  由 `Zombie::DropHelm()` / `Zombie::TakeHelmDamage()` / 磁力菇吸取三条路径按**轨道名
  `zombie_football_helmet`** 操作 body reanim。
- 橄榄球僵尸的 50% 减伤是**按僵尸类型**写死的（`Zombie::TakeDamage()`：
  `mZombieType == ZOMBIE_FOOTBALL && mHelmType != NONE`），与头盔本身无关。

## 需求拆解

| 需求 | 落点 |
|---|---|
| 新僵尸「橄榄撑杆跳僵尸」 | 新 `ZombieType::ZOMBIE_POLEVAULTER_FOOTBALL` |
| 旅行模式专属 | `mStartingLevel = 99` + `gZombieAllowedLevels` 全 0；登记进 `gTravelZombieDefs` |
| 11 轮路线第 5 轮起刷新 | `Challenge::InitZombieWavesTravelJourney()` 的 `aRound >= 5` 分支 |
| 普通撑杆跳僵尸同期进池、此后一直在 | 同一个 `aRound >= 5` 分支 |
| 贴图 = 撑杆跳僵尸 + 橄榄球头盔 | 新 reanim `Zombie_polevaulter_football.reanim`（撑杆跳僵尸副本 + 头盔轨道） |
| 血量 = 本体 500 + 头盔 1400 | `mBodyHealth = 500`（沿用撑杆跳僵尸）+ `mHelmHealth = 1400` |
| 没有 50% 减伤 | 不减伤逻辑只认 `ZOMBIE_FOOTBALL`，本类型天然不吃 |
| 其余与普通撑杆跳僵尸一样 | 全部撑杆跳特判改走 `Zombie::IsPolevaulter()` |

## 设计

### 一、数据（`ConstEnums.h`）

```cpp
// ZombieType：插在 ZOMBIE_BOSS_CONHEAD_PEA 之后、NUM_ZOMBIE_TYPES 之前（不动既有值语义）
ZOMBIE_POLEVAULTER_FOOTBALL,        // 橄榄撑杆跳僵尸

// ReanimationType：插在 NUM_REANIMS 之前
REANIM_POLEVAULTER_FOOTBALL,        // → reanim/Zombie_polevaulter_football.reanim
```

`ZombieDefinition`（`Zombie.cpp` 的 `gZombieDefs`）与普通撑杆跳僵尸**除 reanim 与
`mStartingLevel` 外完全一致**（`mZombieValue = 2`、`mFirstAllowedWave = 5`、
`mPickWeight = 2000`）：

```cpp
{ ZOMBIE_POLEVAULTER_FOOTBALL, REANIM_POLEVAULTER_FOOTBALL, 2, 99, 5, 2000, "POLE_VAULTING_FOOTBALL_ZOMBIE" },
```

### 二、贴图（`scripts/gen-polevaulter-football-reanim.py`）

reanim 没有骨骼父子关系：**每条轨道都是绝对坐标**，所以"撑杆跳僵尸戴橄榄球头盔"不能在运行期拼，
必须烘焙出一条跟随脑袋的轨道。

生成器只做两件事：

1. **整份复制** `Zombie_polevaulter.reanim`（193 帧 × 28 条轨道）——助跑 / 撑杆跳 / 走路 /
   啃食 / 死亡全部免费继承；
2. 追加一条轨道 **`zombie_football_helmet`**（贴图沿用 `IMAGE_REANIM_ZOMBIE_FOOTBALL_HELMET`），
   逐帧跟随 `anim_head1`：落位关系由 `Zombie_football.reanim` 的
   「`anim_head1` → `zombie_football_helmet`」**逐帧反解成头局部常量偏移**后取均值
   （`x ≈ -5.04`、`y ≈ -9.79`、`kx ≈ -0.72`、`s ≈ 1.007`）。

**为什么轨道必须叫 `zombie_football_helmet`**：`HELMTYPE_FOOTBALL` 的通用逻辑
（掉头盔 / 头盔三段裂纹贴图 / 磁力菇吸头盔）全是按这个名字操作 body reanim 的轨道，
名字取对了这套逻辑**零改动**直接生效。

**为什么另存一个文件**：`Zombie_polevaulter.reanim` 被 `REANIM_POLEVAULTER` 共享
（普通撑杆跳僵尸、图鉴、选卡器都在用），加轨道会让普通撑杆跳僵尸也戴上头盔。

**死亡段**（`anim_death`，当前 138..164）里脑袋是空白帧，头盔轨道跟着 `<f>-1</f>`；
啃食段（165..192）脑袋回来，头盔也回来。另外在 `Zombie::SetupReanimForLostHead()` 里
对本类型额外隐藏 `zombie_football_helmet`——运行时掉头不能留下悬空的头盔。

落位预览（`tools/reanim-preview.py` 渲染，已按游戏里的样子隐藏 `anim_hair`）：
`polevaulter-football-preview/1-idle.png`、`2-vault.png`、`3-walk.png`。

### 三、行为（`Zombie.cpp` / `Zombie.h`）

- 新增 `static bool Zombie::IsPolevaulter(ZombieType)`：`ZOMBIE_POLEVAULTER` 与本类型的唯一判定；
- `ZombieInitialize()` 里两个类型共用一个 case（本体 500 血 + `anim_run` 助跑 + 撑杆跳
  攻击矩形），本类型额外：隐藏 `anim_hair`、`mHelmType = HELMTYPE_FOOTBALL`、`mHelmHealth = 1400`；
- 所有"撑杆跳特例"（掉杆、掉头粒子、防空边缘、走路动画速度、死亡倒地时间、阴影偏移、
  啃食音效手部时机、被大喷菇/吹风等"非行走"判定、土豆地雷经典 Bug……）统一改走
  `IsPolevaulter()`；`DropArm` / `SetupReanimForLostArm` / `GetDrawPos` / `PlayDeathAnim`
  的 `switch` 各加一个 `case`。

### 四、旅行模式接线（`Challenge.cpp` / `Travel.cpp`）

```cpp
// InitZombieWavesTravelJourney()
if (aRound >= 5)  aList[ZOMBIE_POLEVAULTER] = true;
if (aRound >= 5)  aList[ZOMBIE_POLEVAULTER_FOOTBALL] = true;
```

`InitZombieWavesSurvival()` 原本显式排除 `ZOMBIE_BOSS_CONHEAD_PEA`，
现在改为排除**全部旅行专属僵尸**（`IsTravelOnlyZombie()`），顺带把新成员挡在生存/无尽随机池外。

`gTravelZombieDefs` 登记本类型（因此**斗蛐蛐**的随机池会像路障射手僵尸一样把旅行专属僵尸
并进常规池等概率抽取、每场至多 1 只——这是本仓库对"旅行专属"的既有口径）。

### 五、其它

- `Plant.cpp` 的土豆地雷"撑杆引雷"判定改用 `IsPolevaulter()`；
- `CutScene.cpp` 的街头僵尸摆放限制改用 `IsPolevaulter()`；
- `Board::KeyDown` 调试出怪键新增 `v`（旅行专属僵尸正常要打到第 5 轮才看得到）；
- 文案：`POLE_VAULTING_FOOTBALL_ZOMBIE` = 橄榄撑杆跳僵尸（斗蛐蛐战绩面板与悬停提示用）。

### 六、顺带修复：没脑袋时不再把头发画回来

蓝火（辣椒投手）与毒液豌豆是**直接打本体**的，所以"脑袋先掉、头盔还在"是可达状态；
之后头盔被击毁 / 被磁力菇吸走时，`HELMTYPE_FOOTBALL` 的两条路径都会
`ReanimShowPrefix("anim_hair", RENDER_GROUP_NORMAL)`，在一个没脑袋的僵尸身上画出悬空的头发。
两处都补上 `mHasHead` 判定（对橄榄球僵尸同样是修复）。

### 七、后续：冰冻关沙盒 / 斗蛐蛐 2 可用

冰冻关沙盒的**僵尸页**与**斗蛐蛐 2 的自选出怪面板**共用同一张表
`gIceSandboxZombieTypes`（`CricketFight2SelectedTypeCount()` / `CricketFight2StartBattle()` 全都读它），
所以把本类型追加进那张表（第 21 张卡，正好填满 7 列 × 3 行的最后一位）**一处改动同时覆盖两个模式**：

- 冰冻关（`GAMEMODE_CHALLENGE_ICE`）：背包 → 僵尸页 → 橄榄撑杆跳僵尸 → 点草地放置；
- 斗蛐蛐 2（`GAMEMODE_CHALLENGE_CRICKET_2`）：左下「出怪设置」面板勾选它，配倍率一次性刷出。

两个面板都是"灰底 + 名字"的卡（`IceSandboxZombieCardName()` → `[POLE_VAULTING_FOOTBALL_ZOMBIE]`），
名字串在第五节的文案里已经加好；21 张卡仍是 3 行，布局无需改动。

## 手动测试清单

1. 进旅行「无尽旅程」，前 4 轮**不应**出现撑杆跳僵尸 / 橄榄撑杆跳僵尸。
2. 第 5 轮起两者都开始出现，并且**第 6-11 轮仍在出**（不会消失）。
3. 橄榄撑杆跳僵尸的贴图 = 撑杆跳僵尸 + 橄榄球头盔；助跑、撑杆跳、走路、啃食时头盔
   都跟着脑袋。
4. 打掉头盔后：头盔掉落粒子出现、僵尸变回普通撑杆跳僵尸（头发与发带回来，可被继续攻击）；
   磁力菇吸取头盔同效。
5. 血量核对：本体 500 + 头盔 1400（再乘 `--zombie-hp-multiplier`，默认 2 → 3800），
   且**没有**橄榄球僵尸的 50% 减伤。
6. 掉头（伤害打到本体 1/3 以下）时头盔一起消失，不会悬空。
7. 调试键 `v` 可在任意关卡直接放一只橄榄撑杆跳僵尸。
8. **冰冻关**：背包 → 僵尸页最后一张卡是「橄榄撑杆跳僵尸」，放到草地后能助跑/撑杆跳/啃食。
9. **斗蛐蛐 2**：左下「出怪设置」面板同样能看到并勾选它，配合倍率刷出后行为正常。
10. 回归：普通撑杆跳僵尸外观/行为不变；冒险关与生存模式不会刷出橄榄撑杆跳僵尸；
   旅行禁出（投篮车）逻辑不变。
