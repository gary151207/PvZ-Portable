# 固定五阶激光豆移植记录

激光豆使用用户提供的国服《植物大战僵尸 2》素材，固定为五阶，只在斗蛐蛐 2
第二选卡页出现，排在潜伏芹菜之后。它与本项目的 `SEED_LASER_PEA`（激光豌豆）
是两株独立植物。不提供低阶卡片、种植觉醒、装扮、能量豆或能量豆地块效果。

## 战斗口径

| 项目 | 本项目实现 |
| --- | --- |
| 阳光／冷却／生命 | 200／5 秒／900 |
| 连续普攻 | 本行前方有有效目标才起手；每 67 tick 播放一次源 PAM 的 20 帧 `attack_3`，第 5 帧动作点发射一束光；对沿途每只有效僵尸造成 120 点伤害，绕过普通盾牌 |
| 能量超载 | 种下 15 秒后进入强化；强化期间每束造成 240 点伤害；结束后重新充能 |
| 强化持续时间 | 暂用 5 秒，即 500 tick |

基础伤害与生命采用五阶 300% 攻防倍率；15 秒充能与强化期间普攻伤害翻倍取自
[指定 Wiki 的国服升级表](https://plantsvszombies.wiki.gg/wiki/Laser_Bean_%28PvZ2%29)。
源 PAM 提供待机、攻击及 `use_action` 帧，但不提供强化结束时长；提供的 APK 中
仅定位到打包资源，未查得可核实的状态时长，故 **5 秒是本项目约定**，不是原版
数值声明。二、三阶的连续激光能力作为固定五阶攻击的一部分继承，不提供单独阶数。

伤害只在攻击动作点结算一次。光束弹丸不移动、只保存视觉动画和寿命；读档后不会
再次结算伤害。目标筛选沿用 `Zombie::EffectedByDamage`，覆盖地面与飞行目标，
排除潜水中、场外及其它不可受伤状态。护盾规则沿用现有 `DAMAGE_BYPASSES_SHIELD`；
报纸盾牌仍按引擎原有特例处理。

## 素材与存档

`scripts/gen-laser-bean-reanim.py` 锁定三份 PAM JSON、资源表与所用 PNG 的哈希，
生成五阶本体、普通光束、命中特效的 `.reanim` 和 PNG。主体仅转换 `idle_5`、
`attack_3` 与水面片段，排除装扮及主体 PAM 内重复的长光束。`LASERBEAN1`
含翅膀、链条等另一套装饰外观，不接入；`LASERBEAN_LASER_LV5` 的标签是
`plantfood`，不接入普攻。
运行时不依赖提取目录。

```bash
python3 scripts/gen-laser-bean-reanim.py --source /Users/fiture/Privates/pvz-2-crack/work/laserbean --check
python3 tools/reanim-preview.py res/main/reanim/LaserBean.reanim /tmp/laser-bean-idle.png 15 2
python3 tools/reanim-preview.py res/main/reanim/LaserBean.reanim /tmp/laser-bean-attack.png 35 2
python3 tools/reanim-preview.py res/main/reanim/LaserBeanBeam.reanim /tmp/laser-bean-beam.png 6 2
python3 tools/reanim-preview.py res/main/reanim/LaserBeanHit.reanim /tmp/laser-bean-hit.png 6 2
cmake --build build
```

充能进度与强化剩余时间放入植物 `.v4` 可选 TLV 字段 `104`；旧档缺少该字段
时两者从零开始。光束弹丸沿用既有年龄与 attachment 字段，不增加弹丸 TLV。

## 实机验收

需在斗蛐蛐 2 验证第二页卡面、战场体型、攻击节奏、同行多个及重叠目标、
前后方边界、盾牌、飞行和潜水僵尸、强化前后伤害，以及泳池和屋顶落位。
还需在充能中、强化中、光束显示时分别保存／读取，并检查旧 `.v4` 存档和
其它模式的选卡隔离。离线预览与编译不能代替游戏内验收。
