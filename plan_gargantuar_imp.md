# 巨人砸击生成小鬼僵尸

让普通巨人和红眼巨人在每次完成砸击判定时，于被砸目标所在格的中心生成一只小鬼僵尸。僵尸数量达到上限时，砸击照常完成而跳过生成。

## In scope

- 让普通巨人和红眼巨人的每次砸击生成 1 只小鬼僵尸。
- 让生成的小鬼出现在被砸目标所在格的中心，并与巨人保持同一行。
- 复用现有僵尸生成和初始化逻辑，避免新增资源或独立生成流程。
- 保持魅惑巨人砸僵尸的现有分支，不在本次范围内生成小鬼。
- 验证连续砸击、红眼巨人以及僵尸数量达到上限时的行为。
- 覆盖普通植物、Scary Potter 罐子和 I, Zombie 脑子等现有巨人砸击目标。

## Open questions

无。

## Research findings

- 现有巨人砸击逻辑集中在 `src/Lawn/Zombie.cpp` 的 `Zombie::UpdateZombieGargantuar()`。
- 普通巨人与红眼巨人都进入同一个更新函数，砸击动画的定时事件是生成附加行为的合适时机。
- 现有投掷逻辑已经通过 `Board::AddZombie(ZombieType::ZOMBIE_IMP, ...)` 创建小鬼，并可继续设置行、坐标和动画状态。

## Proposed design

普通巨人和红眼巨人共用 `UpdateZombieGargantuar()`，因此在 `PHASE_GARGANTUAR_SMASHING` 的定时命中事件中接入一次生成逻辑即可覆盖这两类巨人。生成前解析当前砸击目标的格坐标，植物使用 `mPlantCol` 和 `mRow`，罐子使用当前目标格，I, Zombie 脑子使用 `mGridX` 和 `mGridY`。小鬼通过 `AddZombieInRow(ZOMBIE_IMP, mRow, mFromWave)` 创建，使用现有僵尸放置惯例将 `GridToPixelX(gridX, gridY) - 30` 作为小鬼的横向锚点，使其身体落在目标格中心，纵坐标按该横坐标和行重新计算，并同步整数位置。生成接口返回空指针时只跳过小鬼生成。

## Implementation plan

1. 在 `Zombie::UpdateZombieGargantuar()` 的砸击命中事件中确定本次砸击的目标格，保持现有植物、罐子和脑子处理顺序。
2. 复用 `Board::AddZombieInRow` 创建小鬼，设置目标格中心的横坐标、当前行、地面纵坐标、渲染层级和必要的初始化状态。
3. 保持原有砸击伤害、音效、震屏和动画结束流程，僵尸池满时按已确认规则跳过生成。
4. 编译项目，并额外检查 `DO_FIX_BUGS` 条件分支的语法，确认普通巨人、红眼巨人、连续砸击和容量上限行为。

## Verification

- 普通巨人砸击植物时，每次命中生成 1 只小鬼，且小鬼位于被砸格中心并与巨人同一行。
- 红眼巨人执行相同检查，确认不会遗漏该类型。
- 连续触发多次砸击，确认每次命中各生成 1 只小鬼，不会因动画循环重复生成。
- 在僵尸池接近上限时触发砸击，确认砸击照常完成且不会产生空指针或崩溃。
- 在 Scary Potter 和 I, Zombie 场景各检查一次目标格定位。

## Implementation result

- 已在 `src/Lawn/Zombie.cpp` 的巨人砸击命中事件中加入目标格解析和小鬼生成。
- 已保留魅惑巨人砸僵尸的原有行为，不生成附加小鬼。
- 已通过现有 Release 构建，并通过启用 `DO_FIX_BUGS` 的 `Zombie.cpp` 语法检查。
