---
title: 双阶段细化：RoI 特征从哪来
type: concept
status: growing
tags: [LiDAR, 3D Detection, PV-RCNN, Voxel R-CNN, RoI Pooling, Part-A2]
created: 2026-12-20
updated: 2026-12-20
source: OpenPCDet roi_heads/ 与 backbones_3d/pfe/voxel_set_abstraction.py
---

# 双阶段细化：RoI 特征从哪来

## 一句话理解

一阶段在压平的 BEV 图上回归，**z 向结构和点级细节已经被抹掉了**；两阶段的全部意义就是"拿着候选框，回到没被压平的地方重新抓一遍特征"。四代工作的差别只有一个：**回到哪一层去抓、抓成什么形状**。

## 为什么需要第二次看

BEV 特征图是把 3D 稀疏特征沿 z 轴压成 $(H, W, C)$。对车这种大目标够用；对行人、骑行者，几个体素的高度差就是十几厘米的定位误差，而 KITTI 的 3D IoU 阈值是 0.7，差一点都不算 TP。

于是形成一个固定套路：

```
一阶段高召回 proposal（宁可错杀）  →  每个 proposal 精准取一次特征  →  回归 + 置信度重估
```

## 四代取特征方式

```mermaid
flowchart LR
    subgraph G1["第一代 · 逐点"]
      A1["PointRCNN<br/>前景点分割"] --> B1["框内原始点<br/>逐点特征"]
    end
    subgraph G2["第二代 · 网格池化"]
      A2["Part-A²<br/>RoI-aware pooling"] --> B2["框内点按网格<br/>7×7×7 分箱取 max"]
    end
    subgraph G3["第三代 · 关键点中转"]
      A3["PV-RCNN<br/>场景 → 关键点 → RoI"] --> B3["4096 个关键点<br/>体素特征 + 原始点特征"]
    end
    subgraph G4["第四代 · 直接体素"]
      A4["Voxel R-CNN"] --> B4["体素特征上<br/>6×6×6 RoI grid"]
    end
    G1 --> G2 --> G3 --> G4

    classDef step fill:#eef2ff,stroke:#c7d2fe,color:#312e81,stroke-width:1.5px
    classDef action fill:#fff7ed,stroke:#fdba74,color:#7c2d12,stroke-width:1.5px
    classDef decide fill:#fef3c7,stroke:#fcd34d,color:#78350f,stroke-width:1.5px
    classDef branchNo fill:#f0fdf4,stroke:#86efac,color:#166534,stroke-width:1.5px
    classDef branchYes fill:#eef2ff,stroke:#c7d2fe,color:#3730a3,stroke-width:1.5px
```

### 第一代：PointRCNN——根本不做 RoI 池化

先用逐点 MLP 做**前景/背景二分类**，只对前景点回归 proposal（bin-based，把连续偏移离散成若干桶再分类，收敛更稳），第二阶段把框内的原始点捞出来做逐点细化。

它的贡献是提出了"点云天生适合做分割"这件事：背景点天然是负样本，不需要额外定义正负。

代价：逐点回归的 proposal 数量巨大，且 FPS + ball query 这类变长算子难以部署。

### 第二代：Part-A²——把框内点分箱

RoI-aware point cloud pooling：把框内的点按局部网格分箱，每箱取 max，得到固定形状的 RoI 特征。相比直接对框内点做 PointNet，多了一个显式的空间结构约束（"框的哪个部位"）。

仓库实现：`PartA2FCHead`（`roi_heads/partA2_head.py:10`），同时支持 anchor-based 与 anchor-free 两种一阶段。

### 第三代：PV-RCNN——关键点做中转站

两级抽象，这是它涨点最猛的原因：

1. **场景 → 关键点**：从原始点里采样 $K=4096$ 个关键点，每个关键点同时聚合两路特征——体素主干的多尺度 BEV 特征（体素 set abstraction）和原始点的 PointNet 特征（raw point set abstraction）。两路拼接，得到"既有语义又有几何"的关键点特征。
2. **关键点 → RoI**：对每个 proposal 划出 $6\times6\times6$ 的网格，用 RoI-grid attention 把附近关键点的特征加权聚到网格点上。

$4096$ 个关键点这个数字是关键：它把整个场景压缩成固定大小的集合，后续所有 RoI 操作都只在这个集合上做，与点数无关。

仓库实现：`backbones_3d/pfe/voxel_set_abstraction.py:VoxelSetAbstraction` + `roi_heads/pvrcnn_head.py`。

### 第四代：Voxel R-CNN——关键点是多余的

Voxel R-CNN 的观察很直接：既然主干已经算出了体素特征，为什么还要先转成关键点再池化？直接从体素特征上做 $6\times6\times6$ 的 RoI grid pooling 就行。

```python
# pcdet/models/roi_heads/voxelrcnn_head.py:232
pooled_features = self.roi_grid_pool(batch_dict)  # (BxN, 6x6x6, C)
```

少了一整级抽象，精度反而更高（KITTI Car 84.54 vs PV-RCNN 83.61），速度也更快——因为关键点采样（FPS）本身就贵。

### PV-RCNN++：把第三代的两处瓶颈换掉

- 关键点采样从全局 FPS 换成**按扇区（sectorized）的最远点采样**，把 $O(n^2)$ 的成对距离压到局部
- RoI-grid 的注意力改成向量化实现，避免逐个 RoI 的 Python 循环

结果是 Waymo 上 PV-RCNN++ 比 PV-RCNN 高 2 点以上（L2 69.07 vs 66.80），训练和推理都更快。

## 四代横向对照

| | 取特征的位置 | 每 RoI 形状 | 关键代价 | KITTI Car |
|---|---|---|---|---|
| PointRCNN | 原始点 | 变长点集 | 变长算子，难部署 | 78.70 |
| Part-A² | 原始点 | 固定网格 | 逐框分箱开销 | 79.40 |
| PV-RCNN | 关键点集合 | $6^3$ 网格 | FPS 采样 + 两级抽象 | 83.61 |
| Voxel R-CNN | 体素特征 | $6^3$ 网格 | 依赖体素特征分辨率 | 84.54 |
| PV-RCNN++ | 分层关键点 | 向量化网格 | 实现复杂 | —（Waymo 69.07） |

## 局限与判断

- 两阶段的收益随一阶段质量递减：一阶段 Recal 已经 99% 时，第二阶段主要是在**改分数而不是找新目标**，这也是后期工作转向"只做置信度重估"（如 IoU-aware 分支）的原因
- 部署视角下，$6^3$ 网格池化是"固定 shape gather + mask 乘加"可以表达的操作，比 set abstraction 友好得多——**Voxel R-CNN 在工程上比 PV-RCNN 更可用**，这个理由和论文指标无关
- 仓库里 Focals Conv 就是在 Voxel R-CNN 上换主干（KITTI Car 85.66），说明这条路线在 2022 年后仍在被主干改进推动

## 相关

- [从 anchor 到 center](./detection-heads.md) —— 一阶段怎么产生 proposal
- [全稀疏检测](./sparse-detection.md) —— 另一条"不要稠密特征图"的路线
- [主题总览](./index.md)
