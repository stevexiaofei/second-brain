---
title: 全稀疏检测：VoxelNeXt 与 DSVT
type: concept
status: growing
tags: [LiDAR, 3D Detection, VoxelNeXt, DSVT, Sparse Convolution, Transformer]
created: 2026-12-20
updated: 2026-12-20
source: OpenPCDet backbones_3d/dsvt.py、dense_heads/voxelnext_head.py、README
---

# 全稀疏检测：VoxelNeXt 与 DSVT

## 一句话理解

到 CenterPoint 为止，主流流程都是"稀疏体素 → **压成稠密 BEV 特征图** → 2D 卷积 → 检测头"。2023 年的两条主线决定删掉中间那步：VoxelNeXt 说"体素特征本身就够预测框，不必压平"；DSVT 说"别用卷积了，直接在稀疏体素集合上做注意力"。共同点：**稠密 BEV 图是浪费，因为它是解压过的稀疏数据**。

## 为什么稠密 BEV 图是浪费

nuScenes 的 BEV 特征图典型形状是 $180\times180$ 到 $360\times360$，通道 128–256。而点云真正覆盖的空间不到 5%——也就是说 2D 主干绝大部分卷积是在**空区域上算零**。

稀疏卷积之所以有效，是因为它只遍历非空体素；但一旦为了用 2D 卷积而压平，就回到了稠密计算。**全稀疏 = 把稀疏性一直保持到检测头**。

## VoxelNeXt：在体素上直接出框

核心主张：一个体素如果能成为目标中心，那么它的特征里就应该已经编码了"我自己是不是中心、尺寸多大、朝向如何"。因此：

- 主干仍然是稀疏 3D 卷积，但**不下采样到 BEV 平面**
- 检测头直接作用在稀疏体素上：每个体素预测类别、中心偏移、尺寸、朝向
- 因为不压平，z 方向的信息保留到了最后——这也是它在 Waymo 这种高度差敏感的数据集上表现好的原因之一

代价是：预测发生在**所有**非空体素上，正负样本极度不平衡（几十万 vs 几百），必须靠 focal loss 一类的手段压制。仓库里还提供了 IoU-aware 分支版本（`voxelnext_ioubranch_large`），用额外的 IoU 预测替代传统 NMS 的分数校准。

Waymo 全量训练：VoxelNeXt L2 mAPH 77.70 / 76.30 / 74.90（车/人/骑行者），同口径下 PV-RCNN++ 是 69.91 / 66.30 / 69.62——**涨点的同时也把 2D 主干省掉了**。

## DSVT：把注意力搬进稀疏体素

DSVT（Dynamic Sparse Voxel Transformer）的动机更彻底：既然稀疏卷积的感受野受限于卷积核，那就在稀疏体素集合上做自注意力。难点在于注意力要求"等长序列"，而每个窗口里的体素数不一样。

它的解法是两级划分（`backbones_3d/dsvt.py` 的 `DSVTInputLayer` 注释写得很直白）：

```
1. Window partition: 把体素划分到互不重叠的窗口
2. Set partition:    在每个窗口内生成互不重叠、大小相等的局部集合
```

于是每次注意力都在"固定大小的小集合"上算，形状对齐、无需 padding。不同 stage 之间**旋转窗口方向（交换 x/y/z 的划分顺序）**，让信息能跨窗口流动——这相当于 2D 里的 shifted window，只不过换轴比 shift 更好实现。

两个变体：`dsvt_voxel`（体素）与 `dsvt_pillar`（柱）。Waymo 全量：DSVT-Voxel 车 L2 mAPH 79.31，比 VoxelNeXt 再高 1.6 点；论文里还给出了 TensorRT 上 27 Hz 的实时推理数字。

## 两条路线的对照

| | VoxelNeXt | DSVT |
|---|---|---|
| 主干算子 | 稀疏卷积 | 稀疏窗口注意力 |
| 预测位置 | 稀疏体素 | 稀疏体素 |
| 关键创新 | 删掉 BEV 稠密图 | 等大小 set 划分 + 旋转窗口 |
| 自定义算子 | 稀疏卷积（spconv） | spconv + 自研 CUDA 扩展 |
| Waymo L2 车 mAPH | 77.70 | 79.31 |
| 部署友好度 | 中（只需稀疏卷积） | 低（多套自研索引算子） |

## 代码映射

| 概念 | 位置 |
|---|---|
| 全稀疏主干 | `backbones_3d/spconv_backbone_voxelnext.py:VoxelResBackBone8xVoxelNeXt` |
| 体素上出框的头 | `dense_heads/voxelnext_head.py:VoxelNeXtHead`、`SeparateHead` |
| 2D 版变体 | `spconv_backbone_voxelnext2d.py` |
| DSVT 主体 | `backbones_3d/dsvt.py:DSVT` |
| 窗口/集合划分 | `model_utils/dsvt_utils.py:get_window_coors`、`get_inner_win_inds_cuda` |
| 集合注意力 | `backbones_3d/dsvt.py:SetAttention` |

## 局限与判断

- **"精度靠稀疏、速度靠稠密"的阶段结束了，但工程成本转移到了自定义算子上**。DSVT 依赖编译期 CUDA 扩展，在这类代码库上是要单独维护的分支
- VoxelNeXt 的"每个体素都能是中心"在类别极不均衡的数据集上会稀释中心信号，需要额外的正样本筛选策略
- 从部署角度讲，这两条路线都比"稀疏主干 + 稠密 BEV + 2D 头"更难落到 NPU/DSP：稀疏索引是变长的，而端侧图要求固定 shape。这一点在论文指标里完全看不出来

## 相关

- [点、体素、柱](./representation.md) —— 稀疏卷积为什么存在
- [双阶段细化](./two-stage-refinement.md) —— 上一代"用稠密特征做精细化"的思路
- [时序融合](./temporal-fusion.md)
- [主题总览](./index.md)
