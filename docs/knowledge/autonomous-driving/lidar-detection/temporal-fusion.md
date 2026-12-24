---
title: 时序融合：MPPNet 的 3D RoI 特征传播
type: concept
status: growing
tags: [LiDAR, 3D Detection, Temporal, MPPNet, Waymo, RoI]
created: 2026-12-20
updated: 2026-12-20
source: OpenPCDet roi_heads/mppnet_head.py、mppnet_memory_bank_e2e.py、README
---

# 时序融合：MPPNet 的 3D RoI 特征传播

## 一句话理解

连续帧里同一个目标会反复出现，遮挡、点云稀疏都能靠"看一眼它上一帧长什么样"缓解。MPPNet 的关键决策是：**不在 BEV 特征图层面拼多帧**（那样要对齐整张图，ego-motion 误差会被放大），而是**在 3D RoI 层面沿轨迹传特征**——每条轨迹维护一小段特征序列，每帧只把新观测追加进去。

## 为什么不能简单堆叠多帧

Waymo 上的多帧做法大致有三档：

| 做法 | 代价 | 问题 |
|---|---|---|
| 把多帧点云按 pose 拼成一个大点云 | 点数 ×N | 计算量爆炸，且远处配准误差会让点云"糊掉" |
| 把多帧 BEV 特征图按 ego-pose warp 后拼接 | 特征图 ×N | 整图 warp 引入插值误差，动态目标被拖影 |
| **只对 RoI 做时序传播** | 每条轨迹 × 少量 RoI | 需要轨迹关联与缓存管理 |

MPPNet 走第三条。观察到的事实是：**需要多帧的主要是"小、远、遮挡"的目标，而这些目标恰好占用极少的空间区域**，没必要为它们付出全图代价。

## 机制：三段

```mermaid
flowchart LR
    F1["第 t-2 帧<br/>RoI 特征"] --> I["帧间交互<br/>cross-frame attention"]
    F2["第 t-1 帧<br/>RoI 特征"] --> I
    F3["第 t 帧<br/>新 proposal + 网格池化特征"] --> I
    I --> R["沿时间轴细化<br/>逐帧 MLP"]
    R --> O["输出 3D 框"]
    R --> M[("traj_memory<br/>轨迹 RoI 缓存")]

    classDef step fill:#eef2ff,stroke:#c7d2fe,color:#312e81,stroke-width:1.5px
    classDef action fill:#fff7ed,stroke:#fdba74,color:#7c2d12,stroke-width:1.5px
    classDef decide fill:#fef3c7,stroke:#fcd34d,color:#78350f,stroke-width:1.5px
    classDef branchNo fill:#f0fdf4,stroke:#86efac,color:#166534,stroke-width:1.5px
    classDef branchYes fill:#eef2ff,stroke:#c7d2fe,color:#3730a3,stroke-width:1.5px
    class F3 action
    class M step
```

1. **帧内编码**：当前帧 proposal 照常做 RoI 网格池化，得到 $6\times6\times6$ 的网格特征
2. **帧间交互**：把前几帧同一轨迹的 RoI 特征按速度/pose 投影到当前帧坐标，用注意力让当前帧的网格去"查询"历史网格——注意这里查询的是特征，不是点
3. **轨迹细化**：沿时间轴用 MLP 逐步融合（类似 RNN 的展开），最后一个时刻的特征出框

仓库里对应 `roi_heads/mppnet_head.py:MPPNetHead`，时序状态存在 `batch_dict['traj_memory']`（`forward` 末尾写回），训练/评估时靠 `ProposalTargetLayerMPPNet.sample_rois_for_mppnet` 把 GT 轨迹切出来监督。

## 收益有多大

Waymo val，同一套评估口径（mAPH L2，车辆）：

| 设置 | 帧数 | 车辆 L2 mAPH |
|---|---|---|
| PV-RCNN (AnchorHead) | 1 | 66.80 |
| PV-RCNN++ (ResNet) | 2 | 71.70 |
| **MPPNet** | 4 | 73.61 |
| **MPPNet** | 16 | **74.96** |

从 1 帧到 2 帧涨 5 点，2 帧到 16 帧又涨 3 点——**时序的头几帧收益最大，之后递减**。这条曲线说明多帧解决的确实是"遮挡/稀疏"，而不是"信息不足"。

## 工程上真正难的三件事

- **状态管理**：推理要维护每条轨迹的 RoI 缓存，帧序错乱、丢帧、目标消失都要有明确策略。仓库里 `mppnet_memory_bank_e2e.py:MPPNetHeadE2E` 就是为端到端训练做的缓存变体
- **训练显存**：一次 forward 要吃 $N$ 帧的 RoI，序列长度直接乘在显存上，常见做法是限制最大帧数并随机采样历史帧
- **时序一致性依赖 pose 质量**：投影用的是 ego-pose 与目标速度，标定/定位抖动会直接变成特征错位。这类误差不会在 clean 验证集上体现，只在实车数据上暴露

## 局限

- 只对"有轨迹连续性"的目标有效；新出现的目标第一帧没有任何历史
- 帧数越多收益越平，但延迟线性增长——**它不是一个可以用算力换精度的划算买卖**，实际部署通常只取 2–4 帧
- 需要缓存上一帧特征，端侧要为此专门留一块 memory，且不能跨 batch 复用

## 相关

- [双阶段细化](./two-stage-refinement.md) —— RoI 特征本身的取法
- [多模态融合](./multimodal-fusion.md) —— 另一条"补信息"的路
- [主题总览](./index.md)
