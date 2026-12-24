---
title: 从 anchor 到 center：3D 框怎么被预测
type: concept
status: growing
tags: [LiDAR, 3D Detection, Anchor, CenterPoint, ATSS, NMS]
created: 2026-12-20
updated: 2026-12-20
source: OpenPCDet dense_heads/ 源码 + README Model Zoo
---

# 从 anchor 到 center：3D 框怎么被预测

## 一句话理解

主干把点云变成 BEV（或体素）特征图之后，**检测头只回答一个问题：在这个位置上，要回归一组什么样的数才能拼出一个 3D 框**。anchor-based 说"从我预设的框出发改偏差"，center-based 说"从我所在的位置直接出尺寸和朝向"。差别不在网络结构，而在**回归目标与正样本的定义**。

## 3D 框的坐标约定

OpenPCDet 全线统一为 $(x, y, z, dx, dy, dz, \theta)$：中心点三轴坐标、三边尺寸、绕 z 轴的朝向角。这个统一是从数据侧一路贯穿到 loss 的，换数据集只改 `point_cloud_range`，不改框定义——这是它能"一套代码跑 5 个数据集"的前提。

## anchor-based：从预设框回归偏差

KITTI 上每类配 3 组尺寸 + 2 个朝向（0 与 $\pi/2$），即每类 6 个 anchor；nuscenes 则每类给一组。回归量是相对 anchor 的规范化残差：

$$
t_x = \frac{x_g - x_a}{d_a},\quad t_{dx} = \log\frac{d_{xg}}{d_{xa}},\quad t_\theta = \theta_g - \theta_a
$$

框在 BEV 平面上是带旋转的矩形，所以 IoU 要用**旋转框 IoU**（仓库里有 GPU 版 `iou3d_nms_utils`）——这是 3D 检测比 2D 贵的第一处隐性成本，也是很多工程实现走"先转成轴对齐近似再算"的原因。

### 正样本怎么选，比 anchor 怎么设更影响结果

| 分配方式 | 规则 | 问题 |
|---|---|---|
| 固定 IoU 阈值 | IoU > 0.6 正、< 0.3 负 | 阈值对类别尺寸极敏感，行人小车一律调不出 |
| **ATSS** | 每个 GT 按中心距离取 top-k 候选，用其 IoU 的均值 + 标准差自适应定阈值 | 几乎免调参，稳 |

仓库里 anchor 头默认走 ATSS：

```python
# pcdet/models/dense_heads/anchor_head_template.py:55
if anchor_target_cfg.NAME == 'ATSS':
    target_assigner = ATSSTargetAssigner(...)
```

这一行是"同一套 anchor 参数能在 KITTI / Waymo / nuScenes 上都跑出合理结果"的关键，比 anchor 尺寸本身重要。

### anchor 的朝向歧义

朝向角 $\theta \in [0, 2\pi)$ 有 $\pm\pi$ 的等价性（车头车尾翻过来框一样），所以训练时需要把 GT 的角对齐到与 anchor 相差 90° 内的区间，否则回归目标会跳到另一个分支导致训练发散。这是 anchor 路线必须额外处理的一处工程细节。

## anchor-free center：在中心点上出框

CenterPoint 的做法：对每个类别出一张中心点热图，取峰值位置作为目标中心，然后在该位置的特征上回归：

$$
\underbrace{\hat{p}_{x,y,c}}_{\text{热图峰值}},\quad
\underbrace{(\delta x, \delta y, z)}_{\text{亚像素偏移 + 高度}},\quad
\underbrace{(d_x,d_y,d_z)}_{\text{尺寸}},\quad
\underbrace{(\sin\theta,\cos\theta)}_{\text{朝向}},\quad
\underbrace{(v_x,v_y)}_{\text{速度(可选)}}
$$

几个设计要点：

- **热图不是分类**：正样本只有一个像素，用 Gaussian focal loss 做软标签，峰值附近按距离衰减，避免"只有一个正样本导致极度不平衡"
- **朝向用 sin/cos 而不是角度回归**：绕开 $\pm\pi$ 歧义，代价是回归两个耦合量、推理时要 `atan2`
- **中心特征回归尺寸**：不从 anchor 出发，所以要靠中心点周围的特征自己"看出"这个目标有多大——这也是为什么 center 头对小目标更敏感，中心像素误差 0.1 米，对 0.8 米宽的行人就是 12% 的偏差

## 两者在仓库里的对照

| | anchor-based | center-based |
|---|---|---|
| 头实现 | `anchor_head_single.py`、`anchor_head_multi.py` | `center_head.py` |
| 典型组合 | PointPillar、SECOND、Part-A² | CenterPoint（pillar/voxel 都能配）、TransFusion-L |
| 正样本量 | 每个 GT 数个 anchor | 每个 GT 1 个中心像素 |
| 需要调的东西 | anchor 尺寸/朝向、IoU 阈值、ATSS 的 top-k | 热图高斯半径、每类尺寸先验 |
| 后处理 | NMS | 热图 max-pool + NMS |

一个能说明"头比主干更值钱"的实测：Waymo 上同一个 PV-RCNN 主干，只把 AnchorHead 换成 CenterHead（`pv_rcnn_with_centerhead_rpn`），行人 mAPH L2 从 61.24 涨到 69.40。主干没变、参数量几乎没变，**换的只是正样本与回归的定义**。

## 局限

- 两类头都依赖 NMS，而 NMS 在部署工具链里是要被改写/近似掉的算子（排序 + 变长抑制），这是端侧落地的真实痛点，不在论文的指标里
- center 头的"每类一张热图 + 每类一组回归"在类别多时参数线性膨胀，nuScenes 10 类比 KITTI 3 类明显更重
- anchor 的"每类 6 个"设计在长宽比差异大的数据集（卡车/拖车）上要重新调，属于隐性人工成本

## 相关

- [点、体素、柱](./representation.md) —— 特征图从哪来
- [双阶段细化：RoI 特征从哪来](./two-stage-refinement.md) —— 头之后的第二步
- [主题总览](./index.md)
