#!/usr/bin/env python3
"""生成 res/main/reanim/Zombie_polevaulter_football.reanim（橄榄撑杆跳僵尸的 reanim）。

橄榄撑杆跳僵尸（ZOMBIE_POLEVAULTER_FOOTBALL）= 普通撑杆跳僵尸 + 橄榄球头盔。所以：

  * 骨架直接**复制** reanim/Zombie_polevaulter.reanim（193 帧 × 28 条轨道）——
    那正是 REANIM_POLEVAULTER 用的文件，也就是游戏里"普通撑杆跳僵尸"的样子；
    助跑、撑杆跳、走路、啃食、死亡全部免费继承；
  * 追加一条**橄榄球头盔**轨道 `zombie_football_helmet`（引用原版
    IMAGE_REANIM_ZOMBIE_FOOTBALL_HELMET）。它**逐帧跟随 `anim_head1`（脑袋）**：
    落位关系直接取自 Zombie_football.reanim 里"脑袋 → 头盔"的**头局部常量偏移**
    （reanim 没有骨骼父子关系，所有轨道都是绝对坐标；这里把那条关系烘焙进每一帧）。

为什么沿用 `zombie_football_helmet` 这个轨道名：
  引擎里 HELMTYPE_FOOTBALL 的一类防具逻辑（`Zombie::DropHelm` / `TakeHelmDamage` /
  磁力菇吸头盔 / 头盔三段裂纹贴图）全是按这个名字操作 body reanim 的轨道。名字取对了，
  这套通用逻辑对橄榄撑杆跳僵尸**零改动**直接生效。

为什么必须另存一个文件、而不是改 Zombie_polevaulter.reanim：
  该文件被 REANIM_POLEVAULTER 共享（普通撑杆跳僵尸、图鉴、选卡器都在用），
  加轨道会让普通撑杆跳僵尸也戴上橄榄球头盔。独立文件 + 独立定义槽（Reanimator.cpp）
  让普通撑杆跳僵尸零影响。

死亡段（`anim_death`，当前 138..164）里 `anim_head1` 是空白帧（脑袋已经掉了），
头盔轨道跟着一起 `<f>-1</f>`；啃食段（165..192）脑袋回来，头盔也回来。

落位参数是**烘焙进文件**的（reanim 没有"运行期改轨道变换"的入口），
所以调参就是改本文件顶部的常量后重跑：

    python scripts/gen-polevaulter-football-reanim.py            # 重新生成（会覆盖目标文件）
    python scripts/gen-polevaulter-football-reanim.py --check    # 只校验：已提交的文件与生成结果一致

    （--check 还会做结构自检：头盔轨道必须紧跟 anim_hair、必须覆盖全部可见帧、
      死亡段必须整段空白、头盔轨道名必须恰好是 zombie_football_helmet。）

注意：Zombie_polevaulter.reanim 或 Zombie_football.reanim 若以后被改动，需要重跑本脚本。
"""

import argparse
import math
import os
import sys
import xml.etree.ElementTree as ET

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE_PATH = os.path.join(REPO_ROOT, 'res', 'main', 'reanim', 'Zombie_polevaulter.reanim')
FOOTBALL_PATH = os.path.join(REPO_ROOT, 'res', 'main', 'reanim', 'Zombie_football.reanim')
TARGET_PATH = os.path.join(REPO_ROOT, 'res', 'main', 'reanim', 'Zombie_polevaulter_football.reanim')

# 头盔轨道名：必须与引擎里 HELMTYPE_FOOTBALL 的通用逻辑一致（见文件头说明）
HELMET_TRACK = 'zombie_football_helmet'
HELMET_IMAGE = 'IMAGE_REANIM_ZOMBIE_FOOTBALL_HELMET'

# 脑袋轨道（头盔逐帧跟随它）与它前面那条轨道（头盔插在它之后 = 画在脑袋/头发之上）
HEAD_TRACK = 'anim_head1'
INSERT_AFTER_TRACK = 'anim_hair'

# 头盔贴图尺寸（reanim 的 x/y 是"绕左上角旋转"的那个角，落位要用到中心）
HELMET_WIDTH = 66.0
HELMET_HEIGHT = 73.0

# ---------------------------------------------------------------------------
# 落位参数（唯一的调参入口）
# ---------------------------------------------------------------------------
# 头局部偏移由 Zombie_football.reanim 的「anim_head1 → zombie_football_helmet」
# 逐帧反解后取均值（见 derive_local_transform），下面是烘焙到普通撑杆跳僵尸脑袋上的微调量。
HELMET_TWEAK_X = 0.0        # 头局部 X 微调（reanim 像素，+右）
HELMET_TWEAK_Y = 0.0        # 头局部 Y 微调（reanim 像素，+下）
HELMET_TWEAK_SCALE = 1.0    # 头盔整体缩放微调

# 死亡段必须整段空白（脑袋在这一段是空白帧）；这几条只用于结构自检。
DEATH_TRACK = 'anim_death'
FLOAT_FIELDS = ('x', 'y', 'kx', 'ky', 'sx', 'sy', 'f', 'a')
DEFAULT_TRANSFORM = {'x': 0.0, 'y': 0.0, 'kx': 0.0, 'ky': 0.0, 'sx': 1.0, 'sy': 1.0, 'f': 0.0, 'a': 1.0}


def read_text(path):
    with open(path, 'r', encoding='utf-8', newline='') as handle:
        return handle.read()


def load_tracks(text):
    """把 reanim XML 解析成 {轨道名: [每帧的原始字段 dict]}（未做继承）。"""
    root = ET.fromstring('<root>' + text + '</root>')
    tracks = {}
    for track in root.findall('track'):
        name = track.find('name').text
        tracks[name] = [{child.tag: child.text for child in frame} for frame in track.findall('t')]
    return tracks


def resolve_track(frames):
    """按 ReanimationLoadDefinition 的"缺省字段沿用上一帧"规则解析出每帧的有效值。

    起点与原版一致：x/y/kx/ky=0、sx/sy=1、f=0、a=1。f<0 表示该帧是空白帧（不画）。
    """
    previous = dict(DEFAULT_TRANSFORM)
    resolved = []
    for frame in frames:
        current = dict(previous)
        for field in FLOAT_FIELDS:
            if field in frame:
                current[field] = float(frame[field])
        previous = current
        resolved.append(current)
    return resolved


def matrix_from_transform(transform):
    """Reanimation::MatrixFromTransform 的线性部分（2x2）。

    m00 = cos(-kx)·sx、m01 = sin(-ky)·sy、m10 = -sin(-kx)·sx、m11 = cos(-ky)·sy。
    """
    a_skew_x = math.radians(-transform['kx'])
    a_skew_y = math.radians(-transform['ky'])
    return [[math.cos(a_skew_x) * transform['sx'], math.sin(a_skew_y) * transform['sy']],
            [-math.sin(a_skew_x) * transform['sx'], math.cos(a_skew_y) * transform['sy']]]


def invert_matrix(matrix):
    determinant = matrix[0][0] * matrix[1][1] - matrix[0][1] * matrix[1][0]
    return [[matrix[1][1] / determinant, -matrix[0][1] / determinant],
            [-matrix[1][0] / determinant, matrix[0][0] / determinant]]


def transform_point(matrix, point):
    return (matrix[0][0] * point[0] + matrix[0][1] * point[1],
            matrix[1][0] * point[0] + matrix[1][1] * point[1])


def fmt(value):
    """与既有 reanim 文件一样的紧凑写法（50 而不是 50.0）。"""
    text = '%g' % round(value, 6)
    return '0' if text == '-0' else text


def derive_local_transform(football_tracks):
    """从 Zombie_football.reanim 反解「头盔相对脑袋」的头局部常量变换。

    两轨道都是绝对坐标，所以：local = inverse(head_linear) · (helmet_xy - head_xy)，
    局部倾角 = 头盔倾角 - 脑袋倾角（两者都是绕 -kx 的旋转，可以相加），
    局部缩放 = 头盔缩放 / 脑袋缩放。对全部"两者都可见"的帧取均值。
    """
    if HEAD_TRACK not in football_tracks or HELMET_TRACK not in football_tracks:
        raise SystemExit('Zombie_football.reanim 缺少 %s / %s 轨道（被改动过？）'
                         % (HEAD_TRACK, HELMET_TRACK))

    head_frames = resolve_track(football_tracks[HEAD_TRACK])
    helmet_frames = resolve_track(football_tracks[HELMET_TRACK])

    samples = []
    for index in range(min(len(head_frames), len(helmet_frames))):
        head = head_frames[index]
        helmet = helmet_frames[index]
        if head['f'] < 0.0 or helmet['f'] < 0.0:
            continue
        inverse = invert_matrix(matrix_from_transform(head))
        offset = transform_point(inverse, (helmet['x'] - head['x'], helmet['y'] - head['y']))
        samples.append((offset[0], offset[1],
                        helmet['kx'] - head['kx'], helmet['ky'] - head['ky'],
                        helmet['sx'] / head['sx'], helmet['sy'] / head['sy']))

    if len(samples) < 10:
        raise SystemExit('Zombie_football.reanim 里"脑袋与头盔同时可见"的帧只有 %d 帧，样本太少。'
                         % len(samples))

    count = float(len(samples))
    return {
        'x': sum(sample[0] for sample in samples) / count + HELMET_TWEAK_X,
        'y': sum(sample[1] for sample in samples) / count + HELMET_TWEAK_Y,
        'kx': sum(sample[2] for sample in samples) / count,
        'ky': sum(sample[3] for sample in samples) / count,
        'sx': sum(sample[4] for sample in samples) / count * HELMET_TWEAK_SCALE,
        'sy': sum(sample[5] for sample in samples) / count * HELMET_TWEAK_SCALE,
    }


def compose_absolute(head, local):
    """把「头盔在脑袋局部空间里的变换」合成到脑袋当帧的绝对变换上。"""
    matrix = matrix_from_transform(head)
    absolute = transform_point(matrix, (local['x'], local['y']))
    return {
        'x': absolute[0] + head['x'],
        'y': absolute[1] + head['y'],
        'kx': head['kx'] + local['kx'],
        'ky': head['ky'] + local['ky'],
        'sx': head['sx'] * local['sx'],
        'sy': head['sy'] * local['sy'],
    }


def build_helmet_track(head_frames, death_range, local):
    """把头盔轨道渲染成 reanim XML 文本。

    可见帧 = 脑袋可见（`f >= 0`）且不在死亡段；每帧都写全变换（字段会逐帧继承，
    只写首帧会让啃食段冻在第一帧上）。由不可见转可见的那一帧补 `<f>0</f>`，
    由可见转不可见的那一帧写 `<f>-1</f>`（死亡段整段因此是空白）。
    """
    lines = ['<track>', '<name>%s</name>' % HELMET_TRACK]
    image_written = False
    visible_before = False
    for index, head in enumerate(head_frames):
        in_death = death_range is not None and death_range[0] <= index <= death_range[1]
        visible = head['f'] >= 0.0 and not in_death
        if visible:
            transform = compose_absolute(head, local)
            marker = ''
            if not visible_before:
                marker += '<f>0</f>'
                if not image_written:
                    marker += '<i>%s</i>' % HELMET_IMAGE
                    image_written = True
            lines.append(
                '<t><x>%s</x><y>%s</y><kx>%s</kx><ky>%s</ky><sx>%s</sx><sy>%s</sy>%s</t>'
                % (fmt(transform['x']), fmt(transform['y']), fmt(transform['kx']), fmt(transform['ky']),
                   fmt(transform['sx']), fmt(transform['sy']), marker))
            visible_before = True
        elif visible_before:
            lines.append('<t><f>-1</f></t>')
            visible_before = False
        else:
            lines.append('<t></t>')
    lines.append('</track>')
    return '\n'.join(lines) + '\n'


def content_range(resolved):
    """一条轨道"有内容"的帧区间（对应 Reanimation::GetFramesForLayer 的窗口算法）。"""
    visible = [index for index, frame in enumerate(resolved) if frame['f'] >= 0.0]
    if not visible:
        return None
    return visible[0], visible[-1]


def layer_range(tracks, track_name):
    """一个 `anim_*` 层轨道声明的帧区间（<f> 标记法：first 是首个 >=0 的标记帧）。"""
    resolved = resolve_track(tracks[track_name])
    visible = [index for index, frame in enumerate(resolved) if frame['f'] >= 0.0]
    if not visible:
        return None
    first = visible[0]
    last = len(resolved) - 1
    for index in range(first, len(resolved)):
        if resolved[index]['f'] < 0.0:
            last = index - 1
            break
    return first, last


def validate(source_tracks, football_tracks, theExpectNoHelmet=True):
    for name in (HEAD_TRACK, INSERT_AFTER_TRACK, DEATH_TRACK):
        if name not in source_tracks:
            raise SystemExit('Zombie_polevaulter.reanim 缺少轨道 %s（被改动过？）' % name)
    if theExpectNoHelmet and HELMET_TRACK in source_tracks:
        raise SystemExit('Zombie_polevaulter.reanim 里已经有 %s 轨道了。' % HELMET_TRACK)
    if not theExpectNoHelmet and HELMET_TRACK not in source_tracks:
        raise SystemExit('生成结果里没有 %s 轨道。' % HELMET_TRACK)

    head_frames = resolve_track(source_tracks[HEAD_TRACK])
    if content_range(head_frames) is None:
        raise SystemExit('Zombie_polevaulter.reanim 的 %s 是空白轨道。' % HEAD_TRACK)

    death = layer_range(source_tracks, DEATH_TRACK)
    if death is None:
        raise SystemExit('Zombie_polevaulter.reanim 的 %s 是空白轨道。' % DEATH_TRACK)
    # 死亡段必须是空白段（脑袋在这一段应当已经掉了）；否则本脚本的空白规则不成立。
    for index in range(death[0], death[1] + 1):
        if head_frames[index]['f'] >= 0.0:
            raise SystemExit('死亡段 %d..%d 的第 %d 帧里 %s 仍然可见，'
                             '请重新核对"脑袋掉了头盔也掉"的假设。' % (death[0], death[1], index, HEAD_TRACK))
    return head_frames, death


def generate():
    source = read_text(SOURCE_PATH)
    source_tracks = load_tracks(source)
    football_tracks = load_tracks(read_text(FOOTBALL_PATH))

    head_frames, death = validate(source_tracks, football_tracks)
    local = derive_local_transform(football_tracks)
    helmet_text = build_helmet_track(head_frames, death, local)

    # 插到 anim_hair 那条轨道**之后**：绘制顺序 = 脑袋/头发 → 头盔 → 手臂
    anchor = '<track>\n<name>%s</name>' % INSERT_AFTER_TRACK
    anchor_at = source.find(anchor)
    if anchor_at < 0:
        raise SystemExit('在源文件里定位 %s 轨道失败。' % INSERT_AFTER_TRACK)
    next_track_at = source.find('<track>\n', anchor_at + len(anchor))
    if next_track_at < 0:
        next_track_at = len(source)

    return source[:next_track_at] + helmet_text + source[next_track_at:], local


def main():
    parser = argparse.ArgumentParser(description='生成 / 校验 res/main/reanim/Zombie_polevaulter_football.reanim')
    parser.add_argument('--check', action='store_true',
                        help='只校验已提交文件与生成结果一致（不做写入）')
    args = parser.parse_args()

    expected, local = generate()

    # 结构自检
    generated = load_tracks(expected)
    root = ET.fromstring('<root>' + expected + '</root>')
    names = [track.findtext('name') for track in root.findall('track')]
    if names.count(HELMET_TRACK) != 1:
        raise SystemExit('%s 轨道数量不是 1。' % HELMET_TRACK)
    if names.index(HELMET_TRACK) != names.index(INSERT_AFTER_TRACK) + 1:
        raise SystemExit('%s 必须紧跟 %s（绘制顺序 = 轨道顺序）。' % (HELMET_TRACK, INSERT_AFTER_TRACK))

    helmet_frames = resolve_track(generated[HELMET_TRACK])
    if len(helmet_frames) != len(resolve_track(generated[HEAD_TRACK])):
        raise SystemExit('%s 的帧数与 %s 不一致。' % (HELMET_TRACK, HEAD_TRACK))

    referenced = {frame.get('i') for frame in generated[HELMET_TRACK] if frame.get('i')}
    if referenced != {HELMET_IMAGE}:
        raise SystemExit('%s 引用的贴图是 %s，期望只有 %s。' % (HELMET_TRACK, sorted(referenced), HELMET_IMAGE))

    head_frames, death = validate(generated, load_tracks(read_text(FOOTBALL_PATH)), False)
    for index in range(len(helmet_frames)):
        in_death = death[0] <= index <= death[1]
        if in_death and helmet_frames[index]['f'] >= 0.0:
            raise SystemExit('死亡段第 %d 帧头盔仍然可见。' % index)
        if not in_death and head_frames[index]['f'] >= 0.0 and helmet_frames[index]['f'] < 0.0:
            raise SystemExit('第 %d 帧脑袋可见而头盔不可见。' % index)

    if args.check:
        if not os.path.exists(TARGET_PATH):
            raise SystemExit('%s 不存在，请先运行本脚本（不带 --check）。' % TARGET_PATH)
        actual = read_text(TARGET_PATH)
        if actual != expected:
            actual_lines = actual.split('\n')
            expected_lines = expected.split('\n')
            for index in range(max(len(actual_lines), len(expected_lines))):
                a = actual_lines[index] if index < len(actual_lines) else '<缺行>'
                b = expected_lines[index] if index < len(expected_lines) else '<缺行>'
                if a != b:
                    raise SystemExit(
                        'Zombie_polevaulter_football.reanim 与生成结果不一致（首个差异在第 %d 行）：\n  文件: %s\n  期望: %s'
                        % (index + 1, a, b))
            raise SystemExit('Zombie_polevaulter_football.reanim 与生成结果不一致（仅行尾差异）。')
        print('Zombie_polevaulter_football.reanim is up to date (%d tracks, %d lines).'
              % (len(names), len(actual.split('\n'))))
        return

    with open(TARGET_PATH, 'w', encoding='utf-8', newline='') as handle:
        handle.write(expected)
    print('Wrote %s (%d tracks, %d lines).'
          % (os.path.relpath(TARGET_PATH, REPO_ROOT), len(names), len(expected.split('\n'))))
    print('  helmet local transform: x=%.3f y=%.3f kx=%.3f sx=%.3f'
          % (local['x'], local['y'], local['kx'], local['sx']))


if __name__ == '__main__':
    sys.exit(main())
