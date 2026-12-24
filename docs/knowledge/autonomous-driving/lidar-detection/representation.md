---
title: 点、体素、柱：LiDAR 检测的第一性选择
type: concept
status: growing
tags: [LiDAR, 3D Detection, Voxel, Pillar, PointNet, Sparse Convolution]
created: 2026-12-20
updated: 2026-12-20
source: OpenPCDet pcdet/models/backbones_3d 与 tools/cfgs 实测参数
---

# 点、体素、柱：LiDAR 检测的第一性选择

## 一句话理解

点云是 $(N, 4)$ 的无序点集，没有网格结构，而卷积需要网格——**表征就是"怎么把点塞进网格"的那一次妥协**：留原始点最准但最慢，切体素最通用但有量化误差和空体素浪费，压成柱最快但丢掉 z 的层次。

## 为什么这是第一性问题

后面所有工程讨论——显存、速度、稀疏卷积、部署算子——都被这个选择决定：

- 选了体素，就必须有"空体素不算卷积"的稀疏卷积，否则 7 万个体素里 95% 是空的
- 选了柱，就退化成 2D 卷积，速度快一个量级，但两辆车上下叠着就分不开
- 选了原始点，就得靠 PointNet++ 的采样 + 分组，算子在部署工具链里极其难写

## 三种表征的机制

### 1. raw point：保留全部几何

逐点 MLP（$1\times1$ 卷积）提特征，用 FPS 最远点采样 + ball query 分组做层次化下采样。坐标永远是浮点原值，没有量化。

代价：分组是**变长索引结构**，无法用稠密卷积表达；这也是这类模型在 ONNX / 板端上最难部署的原因。

### 2. voxel：切三维网格

给定 `voxel_size = (vx, vy, vz)` 和 `point_cloud_range`，把空间切成规则格子，每个格子内最多留 `MAX_POINTS_PER_VOXEL` 个点：

$$
\text{grid} = \left(\frac{x_{\max}-x_{\min}}{v_x},\ \frac{y_{\max}-y_{\min}}{v_y},\ \frac{z_{\max}-z_{\min}}{v_z}\right)
$$

KITTI 下 `[0.05, 0.05, 0.1]` + 范围 `[0,-40,-3, 70.4,40,1]` → 网格 $1408\times800\times40 \approx 4.5\times10^7$ 格，实际非空体素只有万级，所以必须稀疏。

体素内聚合两种做法，都在仓库里：

| 聚合 | 实现 | 特征 |
|---|---|---|
| 均值 | `MeanVFE`：框内点直接求和除以点数 | 最省，SECOND / CenterPoint 默认 |
| 逐点 MLP | `PillarVFE` / `DynamicPillarVFE`：对点做 PFN 再 max | 更强，PointPillar 用 |

`PillarVFE` 的输入特征构造值得记住，它决定了"网络怎么知道点在格子里的相对位置"：

$$
\mathbf{f} = \big[\underbrace{\mathbf{p}_i - \bar{\mathbf{p}}}_{\text{cluster 偏移}},\ \underbrace{\mathbf{p}_i - \mathbf{c}}_{\text{相对格心偏移}},\ \underbrace{\text{intensity}}_{\text{反射强度}}\big]
$$

即"点相对本格内均值的偏移 + 相对格心的偏移 + 强度"，配 padding mask 让不足 32 个点的格子不参与。这正是 PointNet 的局部坐标技巧在体素上的落地。

### 3. pillar：只在 xy 上切，z 不分层

`voxel_size = [0.16, 0.16, 4]`——z 方向 4 米一个柱，整个高度算一格。于是体素特征可以摆成一张 $H\times W$ 的**伪图像**，直接跑 2D CNN。

- 好处：2D 卷积比 3D 稀疏卷积快得多，且没有空体素问题（BEV 平面上几乎每格都有点）
- 代价：一个柱里可能同时有地面和车顶，z 的信息被 max/mean 抹平；小目标、远近遮挡下的高度回归会吃亏

### 4. 动态体素化：不退化成网格

`DynamicPillarVFE` / `dynamic_voxel_vfe.py` 走的是 [H²3D R-CNN](https://arxiv.org/abs/2107.14391) 的思路：不做"固定网格 scatter 再 gather"，而是直接用 `torch_scatter` 按体素索引分组，避免预先分配稠密 grid 的浪费。名字叫 dynamic，卖点就是**省掉固定网格这一步**。

## 表征的代价可以直接在数字里看到

同一个 CenterPoint，只改分辨率（nuScenes val，仓库实测）：

| 配置 | voxel_size | mAP | NDS |
|---|---|---|---|
| `cbgs_voxel01_res3d_centerpoint` | 0.1 | 56.03 | 64.54 |
| `cbgs_voxel0075_res3d_centerpoint` | 0.075 | 59.22 | 66.48 |

分辨率细 25%，NDS 涨近 2 点，代价是体素数按 $(0.1/0.075)^3 \approx 2.4$ 倍增长。这是一条贯穿整个领域的曲线：**精度换算力，没有免费的分辨率**。

## 代码映射

| 概念 | 类 / 文件 |
|---|---|
| 点云 → 体素（数据侧） | `pcdet/datasets/processor/data_processor.py` 的 `transform_points_to_voxels` |
| 均值聚合 | `backbones_3d/vfe/mean_vfe.py:MeanVFE` |
| 柱 + PFN | `backbones_3d/vfe/pillar_vfe.py:PillarVFE` |
| 动态体素/柱 | `backbones_3d/vfe/dynamic_voxel_vfe.py`、`dynamic_pillar_vfe.py` |
| 3D 稀疏主干 | `backbones_3d/spconv_backbone.py:VoxelBackBone8x`、`VoxelResBackBone8x` |
| 2D 主干 | `backbones_3d/spconv_backbone_2d.py:PillarBackBone8x`、`PillarRes18BackBone8x` |
| 3D → BEV 压平 | `backbones_2d/map_to_bev/` |

主干里的 `8x` 指总下采样倍数（$2^3$），四个 stage 的 stride 依次叠加；换 `NAME` 就能在 SECOND 主干和 ResNet 风格主干之间切换。

## 局限与我的判断

- 体素化是**不可逆的信息损失**，量化误差对小目标（行人、骑行者）比对车更敏感，这也是 Waymo 上行人指标比车难涨的原因之一
- 柱化在高速场景（目标不叠）几乎无损，在城市多楼层/立交场景会明显退化——**它是场景假设，不是通用加速**
- 真正的分水岭不是"点还是体素"，而是**要不要铺稠密 BEV 特征图**，这一点见[全稀疏检测](./sparse-detection.md)

## 相关

- [从 anchor 到 center：3D 框怎么被预测](./detection-heads.md)
- [双阶段细化：RoI 特征从哪来](./two-stage-refinement.md)
- [主题总览](./index.md)
