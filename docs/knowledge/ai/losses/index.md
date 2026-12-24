---
title: Loss 知识地图：训练目标怎么选
type: index
status: growing
tags: [Loss, Training Objective, Deep Learning, Optimization]
created: 2026-12-17
updated: 2026-12-17
---

# Loss 知识地图：训练目标怎么选

> 这是 Loss 专题的总入口。后面几篇按"输出空间"拆成原子笔记，每篇只回答一个问题：**这个 loss 在假设什么，代价函数长什么样，什么时候会失效。**

## 一句话理解

Loss 是**把任务意图翻译成一个可求导的标量**的接口。它同时决定了三件事：

1. **模型在拟合什么分布量**（均值、中位数、分位数、整个分布……）
2. **梯度从哪里来、有多大**（离群点被放大还是被忽略）
3. **"好"的定义**（IoU 高算好，还是像素级重合算好）

所以选 loss 不是选公式，是选**你对误差的假设**。

## 按输出空间选

```mermaid
flowchart TD
    A("模型输出是什么") --> B{"输出空间"}
    B -- "连续实数" --> C["回归：MSE / L1 / Huber / SmoothL1"]
    B -- "类别概率" --> D["分类：CE / BCE / Focal / Label Smoothing"]
    B -- "框、掩码、结构化目标" --> E["检测分割：IoU 族 / DFL / Dice / Tversky"]
    B -- "分布或生成样本" --> F["生成：KL / ELBO / 扩散 MSE / 对抗"]
    B -- "表示向量" --> G["度量学习：InfoNCE / Triplet"]
    C --> H["确定 reduction、归一化与量纲"]
    D --> H
    E --> H
    F --> H
    G --> H
    H --> I("复核：类别不平衡、数值稳定性、多任务权重")

    classDef step fill:#eef2ff,stroke:#c7d2fe,color:#312e81,stroke-width:1.5px
    classDef action fill:#fff7ed,stroke:#fdba74,color:#7c2d12,stroke-width:1.5px
    classDef decide fill:#fef3c7,stroke:#fcd34d,color:#78350f,stroke-width:1.5px
    classDef branchNo fill:#f0fdf4,stroke:#86efac,color:#166534,stroke-width:1.5px
    classDef branchYes fill:#eef2ff,stroke:#c7d2fe,color:#3730a3,stroke-width:1.5px
    class A,I step
    class C,D,E,F,G,H action
    class B decide
```

## 速查表

| 任务 | 首选 | 常见替代 | 最容易踩的坑 |
|---|---|---|---|
| 一般回归 | L1 / SmoothL1 | MSE、Huber | 量纲不统一、离群点主导梯度 |
| 单标签分类 | CrossEntropy | Label Smoothing、Soft-target KL | logits 没做 log-softmax、类别权重写反 |
| 多标签 / 逐像素 | BCEWithLogits | Focal、Dice 组合 | 正负样本极不平衡时负样本淹没梯度 |
| 目标检测框 | L1 + GIoU/CIoU | DFL（分布式）、L2 | 忽略"正负样本分配"，loss 再好也学不动 |
| 实例 / 语义分割 | CE + Dice | Tversky、Focal | 小目标被平均掉；空掩码导致除零 |
| 扩散生成 | $\lVert\epsilon-\epsilon_\theta\rVert^2$ | v-prediction、SNR 加权 | 时间步采样分布与加权混淆 |
| 表示学习 | InfoNCE | Triplet、SupCon | 温度、batch 大小、负样本质量 |
| 多任务 | 手工权重起步 | Uncertainty Weighting、GradNorm、PCGrad | 梯度尺度不同导致一个任务被压死 |

## 原子笔记

- [01 回归损失：MSE / L1 / Huber / SmoothL1](./01-regression-losses.md) — 不同 loss 对应不同的噪声假设与统计量
- [02 分类损失：CE / BCE / Focal / Label Smoothing](./02-classification-losses.md) — softmax 与 sigmoid 两条线，梯度形式其实是同一个
- [03 检测与分割损失：IoU 族 / DFL / Dice](./03-detection-and-segmentation-losses.md) — 当"好"无法用逐元素误差表达
- [04 生成与表示学习损失：ELBO / 扩散 / InfoNCE / Triplet](./04-generative-and-contrastive-losses.md) — 拟合分布而不是拟合点
- [05 多任务加权与数值稳定性](./05-loss-weighting-and-numerics.md) — 权重、reduction、AMP、梯度累积这些工程横切面

## 三条贯穿全专题的主线

### 1. 一个 loss 就是一个概率假设

最大似然把"选 loss"变成"选噪声分布"：

$$
L=-\log p(y\mid \hat y)
$$

固定方差的高斯噪声给出 MSE（拟合**均值**），拉普拉斯噪声给出 L1（拟合**中位数**），预测分布参数则给出 NLL（拟合**整个分布**）。所以"用 MSE 还是 L1"本质在问：**我相不相信数据里有需要被无视的离群点。**

### 2. 梯度形状比 loss 数值更重要

训练只看得见梯度。$(\hat y-y)^2$ 的梯度是 $2(\hat y-y)$，误差越大梯度越大——离群点会被放大；L1 的梯度是 $\mathrm{sign}(\hat y-y)$，恒定量级——离群点被降权但也永不消失。分类里 softmax + CE 的梯度恰好是 $\hat p-y$（预测减标签），这是它数值上极其稳定的根本原因。

### 3. 结构化目标需要结构化 loss

框的"好"是重叠度，不是四个坐标都接近；掩码的"好"是集合重叠，不是逐像素准确率。直接把逐元素 loss 用在结构化目标上，会出现"loss 很低但 IoU 很差"的系统性偏差——这就是 IoU 族、Dice、DFL 存在的理由。

## 与已有笔记的关系

- 架构侧：[Transformer](./../architectures/01-transformer.md)、[ViT](./../architectures/02-vit.md)、[DiT](./../architectures/03-dit.md)、[U-Net](./../architectures/05-unet.md) 里出现的训练目标，都能在本专题找到对应原子笔记
- 优化器侧：[Training Optimization](./../foundations/training-optimization/) 讲的是**怎么沿着梯度走**，本专题讲的是**梯度从哪来**
- 生成模型侧：[Diffusion Models](./../foundations/diffusion/) 的 DDIM 论文里 ELBO 的化简结果，对应 [04 篇](./04-generative-and-contrastive-losses.md)
- 领域实例：[轨迹预测的 Loss 与评测指标](./../../autonomous-driving/trajectory-loss-and-metrics.md) —— GMM 负对数似然 + BCE、正样本选择、minADE/MissRate，是把本专题通用概念落到自动驾驶任务上的一篇

## 边界：什么不在这里

- **强化学习目标**（PPO 的 clipped surrogate、GRPO 的组内相对优势）：它们的"loss"是策略梯度的代理目标，不是监督信号，已单独成文 → [PPO](./../foundations/reinforcement-learning/ppo.md)、[GRPO](./../foundations/reinforcement-learning/grpo.md)
- **CTC / 序列对齐损失**：涉及动态规划边缘化，篇幅上属于独立主题，本专题暂未覆盖
- **具体模型的完整 loss 组合**（权重、多阶段调度）：属于实验配置，记在对应模型或领域笔记里

## 使用说明

本专题只写**通用训练目标**。具体模型的完整 loss 组合（例如某个检测器同时用了分类 focal + 回归 L1 + GIoU + DFL 四项，各自权重多少）属于实验配置，应记在对应的模型或领域笔记里，并在那里链接回本专题的原子笔记，避免同一个公式在两处各写一遍。
