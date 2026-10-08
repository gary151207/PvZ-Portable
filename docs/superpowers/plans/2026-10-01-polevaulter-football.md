# 计划：橄榄撑杆跳僵尸

对应设计：`docs/superpowers/specs/2026-10-01-polevaulter-football-design.md`

## 任务

1. **贴图**：新增 `scripts/gen-polevaulter-football-reanim.py`（复刻 `gen-wind-peashooter-reanim.py`
   的写法：`--check` 自检 + 结构校验），生成
   `res/main/reanim/Zombie_polevaulter_football.reanim`（撑杆跳僵尸副本 + `zombie_football_helmet`
   逐帧跟随 `anim_head1` 的头盔轨道）；用 `tools/reanim-preview.py` 逐帧核对落位
   （待机 / 走路 / 撑杆跳 / 啃食 / 死亡）。
2. **枚举**：`ConstEnums.h` 在 `ZOMBIE_BOSS_CONHEAD_PEA` 后插入
   `ZOMBIE_POLEVAULTER_FOOTBALL`；在 `NUM_REANIMS` 前插入 `REANIM_POLEVAULTER_FOOTBALL`。
3. **资源**：`Reanimator.cpp` 的 `gLawnReanimationArray` 注册新 reanim 文件
   （`REANIM_NO_ATLAS`，与其它"独立 reanim"一致）。
4. **僵尸定义**：`gZombieDefs` 追加一行（reanim = 新槽位、`mStartingLevel = 99`，其余同撑杆跳僵尸）。
5. **行为**：`Zombie.h/.cpp` 新增 `Zombie::IsPolevaulter()`；`ZombieInitialize()` 合并 case 并加头盔；
   把所有撑杆跳特判换成 `IsPolevaulter()`；`switch` 补 `case`；
   `SetupReanimForLostHead()` 对本类型隐藏头盔轨道。
6. **出怪**：`Challenge.cpp` 的 `gZombieAllowedLevels` 追加 `{ ZOMBIE_POLEVAULTER_FOOTBALL, {0} }`；
   `InitZombieWavesTravelJourney()` 第 5 轮起解锁撑杆跳僵尸 + 橄榄撑杆跳僵尸；
   `InitZombieWavesSurvival()` 改成排除全部旅行专属僵尸。
7. **名单**：`Travel.cpp` 的 `gTravelZombieDefs` 登记本类型。
8. **同步特判**：`Plant.cpp`（土豆地雷撑杆引雷、磁力菇吸头盔后没脑袋就别画头发）、
   `CutScene.cpp`（街头僵尸摆放）、`Board.cpp`（调试出怪键 `v`）；
   `Zombie::DropHelm()` 同样补 `mHasHead` 判定。
9. **文案**：`res/properties/pvzp-strings.xml` / `.zh-CN.xml` 新增 `POLE_VAULTING_FOOTBALL_ZOMBIE`。
10. **沙盒可用**：`Board.cpp` 的 `gIceSandboxZombieTypes` 追加本类型——
    这张表同时供**冰冻关沙盒僵尸页**与**斗蛐蛐 2 自选出怪面板**使用，
    一处改动两个模式同时可用（第 21 张卡，仍是 7 列 × 3 行）。
11. **文档**：本计划 + 设计文档；`CONTEXT.md` 更新「旅行专属僵尸」与「随轮解锁出怪池」词条；
    `docs/ice-sandbox.md` 更新僵尸页数量与清单。
12. **构建验证**：`cmake --build build`（会重新打包 `dist/main.pak`），并做代码级走查
    （本仓库无自动化测试框架）。

## 验收

见设计文档「手动测试清单」1-10 条。
