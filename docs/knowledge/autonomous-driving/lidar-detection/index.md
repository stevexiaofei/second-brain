---
title: LiDAR 3D 检测：表征、检测头、时序与融合的三轴谱系
type: index
status: growing
tags: [LiDAR, 3D Detection, Autonomous Driving, OpenPCDet, Point Cloud]
created: 2026-12-20
updated: 2026-12-20
source: OpenPCDet（/Users/weijunzhang/project/OpenPCDet）源码 + README Model Zoo
---

# LiDAR 3D 检测：表征、检测头、时序与融合的三轴谱系

## 一句话理解

OpenPCDet 里那十几个名字——PointPillar、SECOND、PointRCNN、PV-RCNN、CenterPoint、VoxelNeXt、DSVT、MPPNet——**不是十几个互不相干的模型，而是三组正交决策的不同组合**：点云先被变成什么（表征）、框由什么方式产生（检测头）、要不要用别的帧或别的模态（时序 / 融合）。论文名往往只标了其中一两个维度的新意。

## 为什么值得这样组织

读单篇论文时的困惑通常来自"每个模型都像一个新物种"。按三轴拆开后，绝大多数"新模型"只是：

- 换了表征（pillar ↔ voxel ↔ raw point），其余不动 → PointPillar / SECOND
- 换了检测头（anchor ↔ center），其余不动 → CenterPoint
- 在候选框上加一次精细化（两阶段），其余不动 → PointRCNN / Part-A² / PV-RCNN / Voxel R-CNN
- 把"密集 BEV 特征图"这一步删掉 → VoxelNeXt / DSVT
- 引入相邻帧或相机 → MPPNet / TransFusion / BEVFusion

认清这一点之后，读新论文的第一件事就变成定位它动了哪一轴。

## 三轴模型

| 轴 | 取值 | 决定什么 | 展开笔记 |
|---|---|---|---|
| 表征 | raw point / voxel / pillar | 内存、稀疏卷积能不能用、量化误差 | [点、体素、柱](./representation.md) |
| 检测头 | anchor-based / anchor-free center / 直接在体素上出框 | 回归什么、正样本怎么选、NMS 前处理 | [从 anchor 到 center](./detection-heads.md) |
| 精细化 | 一阶段 / 两阶段（RoI 特征怎么取） | 精度上限与延迟 | [双阶段细化](./two-stage-refinement.md) |
| 稀疏化 | 铺 BEV 特征图 / 全稀疏 | 显存与速度 | [全稀疏检测](./sparse-detection.md) |
| 时序 | 单帧 / 多帧 RoI 传播 | Waymo 这类连续场景的精度 | [时序融合](./temporal-fusion.md) |
| 多模态 | LiDAR only / + camera | 远景与弱结构目标 | [多模态融合](./multimodal-fusion.md) |

```mermaid
flowchart TD
    P["原始点云 (N, 4)"] --> R{"表征选择"}
    R -->|"逐点 MLP"| PT["raw point<br/>PointRCNN / PV-RCNN 的关键点"]
    R -->|"体素化"| VX["voxel<br/>SECOND / CenterPoint / VoxelNeXt"]
    R -->|"柱化 (z 不分层)"| PL["pillar<br/>PointPillar / DSVT-Pillar"]

    VX --> BB["稀疏 3D 主干"]
    PL --> B2["2D 主干 (伪图像)"]
    BB --> H{"检测头"}
    B2 --> H
    PT --> H

    H -->|"anchor + 回归"| A1["一阶段 anchor<br/>PointPillar / SECOND"]
    H -->|"中心点 + 回归"| A2["anchor-free center<br/>CenterPoint"]
    H -->|"直接在体素上"| A3["全稀疏<br/>VoxelNeXt"]

    A1 --> R2{"要不要第二阶段"}
    A2 --> R2
    R2 -->|"RoI 网格池化"| S1["Voxel R-CNN"]
    R2 -->|"关键点 set abstraction"| S2["PV-RCNN / PV-RCNN++"]
    R2 -->|"不再细化"| S3["输出 3D 框"]

    S3 --> M{"要不要别的帧/模态"}
    M -->|"多帧 RoI 传播"| T1["MPPNet"]
    M -->|"相机 BEV 融合"| T2["BEVFusion / TransFusion-L"]

    classDef step fill:#eef2ff,stroke:#c7d2fe,color:#312e81,stroke-width:1.5px
    classDef action fill:#fff7ed,stroke:#fdba74,color:#7c2d12,stroke-width:1.5px
    classDef decide fill:#fef3c7,stroke:#fcd34d,color:#78350f,stroke-width:1.5px
    classDef branchNo fill:#f0fdf4,stroke:#86efac,color:#166534,stroke-width:1.5px
    classDef branchYes fill:#eef2ff,stroke:#c7d2fe,color:#3730a3,stroke-width:1.5px
```

## 论文与代码一览

指标口径各不相同（KITTI 用 R11 moderate Car 3D AP，Waymo 用官方 mAP/mAPH Level 2，nuScenes 用 NDS），**不能横向比较**，这里保留原值只为定位"这个方法在哪一代水平"。

| 模型 | 论文 | 核心机制 | 仓库里的类 | 代表指标 |
|---|---|---|---|---|
| PointPillar | [1908.03673](https://arxiv.org/abs/1908.03673) | z 轴压成 pillar，用 2D CNN 当主干 | `PillarVFE` + `PillarBackBone8x` | KITTI Car 77.28 |
| SECOND | [1806.00868](https://arxiv.org/abs/1806.00868) | 稀疏 3D 卷积（子流形）首次好用 | `VoxelBackBone8x` | KITTI Car 78.62 |
| PointRCNN | [1812.04244](https://arxiv.org/abs/1812.04244) | 前景点分割 + 逐点回归 proposal | `PointRCNNHead` | KITTI Car 78.70 |
| Part-A² | [1907.03670](https://arxiv.org/abs/1907.03670) | RoI-aware pooling：框内点按网格池化 | `PartA2FCHead` | KITTI Car 79.40 |
| PV-RCNN | [1912.13192](https://arxiv.org/abs/1912.13192) | 体素 + 关键点 set abstraction 两级融合 | `VoxelSetAbstraction` | KITTI Car 83.61 |
| Voxel R-CNN | [2012.15712](https://arxiv.org/abs/2012.15712) | 直接在体素特征上做 6×6×6 RoI grid pooling | `VoxelRCNNHead` | KITTI Car 84.54 |
| PV-RCNN++ | [2102.00463](https://arxiv.org/abs/2102.00463) | 关键点采样加速 + 向量化 RoI 网格 | `pv_rcnn_plusplus` | Waymo L2 69.07 |
| CenterPoint | [2006.11275](https://arxiv.org/abs/2006.11275) | 中心点热图 + 中心特征回归尺寸朝向 | `CenterHead` | nuScenes NDS 66.48 |
| Focals Conv | [CVPR 2022](https://openaccess.thecvf.com/content/CVPR2022/papers/Chen_Focal_Sparse_Convolutional_Networks_for_3D_Object_Detection_CVPR_2022_paper.pdf) | 稀疏卷积按类别显著性自适应采样 | `VoxelBackBone8xFocal` | KITTI Car 85.66 |
| VoxelNeXt | [2303.11301](https://arxiv.org/abs/2303.11301) | 删掉 BEV 稠密图，直接在体素上出框 | `VoxelNeXtHead` | nuScenes NDS 66.65 |
| DSVT | [2301.06051](https://arxiv.org/abs/2301.06051) | 旋转窗口 + 等大小 set 内的注意力 | `DSVT` / `SetAttention` | Waymo L2 71.25 |
| MPPNet | [2205.05979](https://arxiv.org/abs/2205.05979) | 多帧 RoI 特征沿轨迹传播 | `MPPNetHead` | Waymo L2 74.96 (16 帧) |
| TransFusion-L | [2203.11496](https://arxiv.org/abs/2203.11496) | 用相机特征做 query 去 LiDAR BEV 里取特征 | `TransFusionHead` | nuScenes NDS 69.43 |
| BEVFusion | [2205.13542](https://arxiv.org/abs/2205.13542) | 相机 BEV 与 LiDAR BEV 在 BEV 空间拼接后融合 | `BevFusion` + `fuser` | nuScenes NDS 70.98 |
| CaDDN | 单目方法（非 LiDAR） | 深度分布渲染到 BEV 后做检测 | `CaDDN` | KITTI Car 21.38 |

## 建议阅读顺序

1. [点、体素、柱](./representation.md) —— 先把"点云怎么变成张量"这件事彻底想清楚，后面所有加速/省显存的讨论都挂在这上面
2. [从 anchor 到 center](./detection-heads.md) —— 框的产生方式，以及"正样本定义"为什么是检测里最脏的部分
3. [双阶段细化](./two-stage-refinement.md) —— 四代 RoI 取特征方式，PV-RCNN 系列为什么能持续涨点
4. [全稀疏检测](./sparse-detection.md) —— 2022 年之后的主线：把 BEV 稠密图省掉
5. [时序融合](./temporal-fusion.md) 与 [多模态融合](./multimodal-fusion.md) —— 单帧榨干之后的两条外延

## 代码地图（OpenPCDet）

```
pcdet/models/
├── detectors/          拓扑：把下面这些拼起来（centerpoint.py、pv_rcnn.py…）
├── backbones_3d/
│   ├── vfe/            点 → 体素/柱：MeanVFE、PillarVFE、DynamicPillarVFE
│   ├── spconv_backbone.py        VoxelBackBone8x（SECOND 主干）
│   ├── spconv_backbone_2d.py     PillarBackBone8x（2D 主干）
│   ├── spconv_backbone_voxelnext.py
│   └── dsvt.py                   SetAttention + 窗口划分
├── backbones_2d/       map_to_bev：3D 稀疏特征 → BEV 特征图
├── dense_heads/        anchor_head_*、center_head、voxelnext_head、transfusion_head
└── roi_heads/          pointrcnn_head、partA2_head、pvrcnn_head、voxelrcnn_head、mppnet_head
```

一个模型在 `detectors/` 里只是一个 `module_topology` 列表加几个 `build_xxx`，真正的计算全在 component 里——所以"换主干/换头"在 config 里改 `NAME` 就行。

## 不覆盖的范围

纯视觉 3D 检测（BEVDet、BEVFormer 那一路）、3D 跟踪、点云分割、占据栅格预测。这里只管"输入点云、输出带朝向的 3D 框"。
