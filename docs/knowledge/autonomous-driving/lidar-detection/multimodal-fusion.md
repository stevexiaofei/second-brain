---
title: 多模态融合：融合发生在哪一层
type: concept
status: growing
tags: [LiDAR, 3D Detection, BEVFusion, TransFusion, Sensor Fusion, nuScenes]
created: 2026-12-20
updated: 2026-12-20
source: OpenPCDet detectors/bevfusion.py、dense_heads/transfusion_head.py、README
---

# 多模态融合：融合发生在哪一层

## 一句话理解

相机有稠密语义但没深度，LiDAR 有精确几何但远处稀疏——融合的全部问题是一个工程决策：**在流程的哪一步把两者拼起来**。拼得越早，对深度估计/标定的精度要求越高；拼得越晚，越省事但增益越小。这个仓库里两种主流答案都在：BEVFusion 在 BEV 特征图上拼，TransFusion 在检测头的 query 上拼。

## 三种融合位置

| 位置 | 做法 | 对深度的依赖 | 代表 |
|---|---|---|---|
| 点级（前融合） | 把相机语义/特征涂到每个 LiDAR 点上再走检测流程 | 弱（只要像素对齐） | PointPainting 一类（不在本仓库） |
| BEV 特征级 | 相机特征经 view transform 投到 BEV，与 LiDAR BEV 拼接/相加后一起过 2D 主干 | **强**（要 depth 分布或 BEV pooling） | BEVFusion |
| 头级 / query 级 | LiDAR 出 proposal，用相机特征做 cross-attention 精化 | 中（只需采样位置对齐） | TransFusion |

## BEVFusion：在 BEV 空间拼

仓库里 `detectors/bevfusion.py` 的 `module_topology` 把这件事写得很清楚：

```python
self.module_topology = [
    'vfe', 'backbone_3d', 'map_to_bev_module', 'pfe',
    'image_backbone', 'neck', 'vtransform', 'fuser',
    'backbone_2d', 'dense_head', 'point_head', 'roi_head'
]
```

上排是 LiDAR 支路（点 → 体素 → 3D 主干 → BEV），下排是相机支路（图像 → 主干 + neck → view transform 投到 BEV），**两支在 `fuser` 汇合**，之后共用同一个 2D 主干和检测头。

- 优点：后续检测流程完全不用改，等价于"给 LiDAR BEV 特征加了一个稠密语义先验"
- 代价：`vtransform` 是整条链的瓶颈。相机特征要从图像坐标系映射到 BEV，需要每个像素的深度假设（LSS 的 depth 分布桶）或显式的 BEV pooling；深度估计误差会以**系统性偏移**的形式留在 BEV 特征里，且好看不好诊断

nuScenes val：NDS **70.98**（mAP 67.75），同口径 CenterPoint 是 66.48 —— 融合带来 +4.5 NDS，是这些方法里单项增益最大的。

## TransFusion：在头的 query 上拼

TransFusion-L（本仓库给的 liDAR-only 版本）不给相机单独开一条 BEV 支路，而是在检测头里让 LiDAR 产生的 query 去**稀疏地**采样相机特征：

1. 用 LiDAR BEV 特征走 CenterPoint 风格的头，得到初始 query（中心点 + 特征）
2. 把 query 的三维位置投影到各相机图像上，采样对应位置的特征
3. 用图像特征对 query 做 cross-attention，并预测每个 query 对图像特征的置信度（图像质量差时自动降权）

好处是**不用渲染整张 BEV 深度图**，只在几百个 query 位置采样，对深度误差的敏感度低得多；坏处是图像信息只在"LiDAR 已经发现那里有东西"的地方被用到——**LiDAR 漏检的目标，融合救不回来**。

nuScenes val：NDS **69.43**（mAP 64.58），略低于 BEVFusion，但结构上更省。

## 为什么单目路线是另一回事

仓库里还有个 `CaDDN`（KITTI Car 3D AP **21.38**），用深度分布把图像特征渲染到 BEV 再做检测。把它放在这里是为了对照：**同样叫"BEV 上的 3D 检测"，纯相机路线的精度比 LiDAR 低一个数量级**（77~85 vs 21）。深度估计误差是这条路线的天花板，不是网络设计问题。

## 数字汇总（nuScenes val，同一来源）

| 方法 | 模态 | mAP | NDS |
|---|---|---|---|
| CenterPoint (voxel 0.075) | L | 59.22 | 66.48 |
| VoxelNeXt | L | 60.53 | 66.65 |
| TransFusion-L | L + C（头级） | 64.58 | 69.43 |
| BEVFusion | L + C（BEV 级） | 67.75 | 70.98 |

## 局限与我的判断

- 融合的收益高度依赖**标定与时间同步质量**。相机与 LiDAR 外参差 0.5°、或曝光与激光扫描差 20 ms，BEV 特征就会系统性错位，而这种错位在验证集上看不出来（验证集标定是干净的），只在实车上暴露
- BEVFusion 的 `vtransform` 是部署难点：depth 分布 + BEV pooling 都是变长/大 shape 操作，端侧要做定点近似，精度损失集中在远处
- TransFusion 式的"头级融合"更适合工程落地：改动面小、索引稀疏、对深度误差鲁棒；代价是上限受 LiDAR 召回约束
- 我倾向于认为：**融合的价值主要在恶劣天气、远距离小目标、以及"相机能看到但激光打不到"的稀疏区域**，而不是普遍涨点。这也是为什么 LiDAR-only 在多数量产方案里仍是主路

## 相关

- [点、体素、柱](./representation.md) —— BEV 特征图怎么来
- [时序融合](./temporal-fusion.md) —— 另一条补信息的路径
- [主题总览](./index.md)
