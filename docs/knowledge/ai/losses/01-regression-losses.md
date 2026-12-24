---
title: 回归损失：MSE / L1 / Huber / SmoothL1
type: concept
status: growing
tags: [Loss, Regression, MSE, MAE, Huber, SmoothL1]
created: 2026-12-17
updated: 2026-12-17
---

# 回归损失：MSE / L1 / Huber / SmoothL1

> [Loss 专题](./index.md) 第 1 篇。回归是最简单的输出空间：一个实数（或一组实数），要贴到目标上。

## 一句话理解

四个回归 loss 的区别只有一件事：**大误差要不要被平方放大**。平方 = 放大（MSE），不放大（L1），中间过渡（Huber / SmoothL1）。

## 一、四个公式

设残差 $e=\hat y-y$，样本数 $N$：

$$
L_{\text{MSE}}=\frac{1}{N}\sum_i e_i^2,\qquad
L_{\text{L1}}=\frac{1}{N}\sum_i \lvert e_i\rvert
$$

$$
L_{\text{Huber}}=\frac{1}{N}\sum_i
\begin{cases}
\dfrac{1}{2}e_i^2, & \lvert e_i\rvert\le\delta\\[4pt]
\delta\left(\lvert e_i\rvert-\dfrac{1}{2}\delta\right), & \lvert e_i\rvert>\delta
\end{cases}
$$

**`SmoothL1Loss` 就是 $\delta=1$ 的 Huber**（把上式令 $\delta=1$ 即得），所以两者在大误差段是同一个式子，梯度都饱和为 $\pm 1$。写成 PyTorch 的形式：

$$
L_{\text{SmoothL1}}(e)=
\begin{cases}
\dfrac{1}{2}e^2, & \lvert e\rvert<1\\
\lvert e\rvert-\dfrac{1}{2}, & \lvert e\rvert\ge 1
\end{cases}
$$

四者在大误差段的梯度：

| Loss | 梯度 $\partial L/\partial \hat y$ | 大误差行为 | 对应的噪声假设 |
|---|---|---|---|
| MSE | $2e$ | 线性增长，离群点主导 | 高斯 |
| L1 | $\mathrm{sign}(e)$ | 恒定，离群点不放大 | 拉普拉斯 |
| Huber ($\delta$) | $\mathrm{clip}(e,-\delta,\delta)$ | 饱和为 $\pm\delta$ | 重尾 / 混合 |
| SmoothL1 | $\mathrm{clip}(e,-1,1)$ | 饱和为 $\pm 1$ | 同上 |

## 二、为什么是这四个：最大似然视角

最大化对数似然 $-\log p(y\mid\hat y)$：

- 高斯 $p\propto\exp(-e^2/2\sigma^2)$ → $-\log p \propto e^2$ → **MSE**
- 拉普拉斯 $p\propto\exp(-\lvert e\rvert/b)$ → $-\log p \propto \lvert e\rvert$ → **L1**

而 MLE 的**解**也对应不同的统计量：高斯下最优常数预测是**均值**，拉普拉斯下是**中位数**。均值会被离群点拉走，中位数不会——这就解释了为什么 L1 对离群点鲁棒。

Huber 是把两者拼起来：**主观上认为噪声大部分接近高斯，但偶尔有极端值**。

## 三、PyTorch 里的实现

```python
import torch
import torch.nn.functional as F

# MSE：注意 reduction 语义
loss_mse = F.mse_loss(pred, target, reduction="mean")

# L1
loss_l1 = F.l1_loss(pred, target, reduction="mean")

# SmoothL1（目标检测的经典回归项），beta 就是上面的阈值
loss_sl1 = F.smooth_l1_loss(pred, target, reduction="mean", beta=1.0)

# Huber 可用 smooth_l1_loss 近似；需要严格 Huber 时手写
def huber(pred, target, delta=1.0, reduction="mean"):
    e = pred - target
    abs_e = e.abs()
    quad = abs_e.clamp(max=delta)      # 小误差取 |e|，大误差截到 delta
    loss = 0.5 * quad ** 2 + delta * (abs_e - quad)
    return loss.mean() if reduction == "mean" else loss.sum()
```

`reduction` 的语义很容易出问题，见 [05 篇](./05-loss-weighting-and-numerics.md)。

## 四、什么时候选哪个

### 用 MSE 的场景

- 目标是**连续且分布干净**的回归：标准化后的坐标、归一化后的图像像素、扩散模型的噪声预测
- 需要**平滑梯度**的场景：MSE 在 0 附近梯度连续且趋零，收敛后期会自然减速，适合精修
- 需要和概率假设对齐（高斯）

### 用 L1 / SmoothL1 的场景

- 目标检测的**框坐标回归**：标注本身有抖动，离群框不该主导梯度
- 深度估计、光流，存在遮挡导致的极端误差
- 任何"少量样本错了但影响巨大"的数据集

SmoothL1 相比 L1 的唯一优势是**在 0 附近可导且梯度连续**，避免最优解附近来回抖动。

### 不用 MSE 的典型信号

训练 loss 降不下去，但验证集指标卡住；检查发现梯度范数被少数几个超大残差样本支配——这是 MSE 被离群点绑架的典型表现。

## 五、五个常见坑

### 1. 量纲不统一

一个回归头同时预测 $x,y,z$（米级，方差大）和 $\sin\theta,\cos\theta$（无量纲，方差小）时，直接相加会让 $z$ 主导整个 loss。做法：

- 每个维度除以训练集统计的 std（**用训练集统计量，不用当前 batch**）
- 或者输出改为"相对锚点的偏移 / 尺寸的 log"这类天然归一化的量

### 2. 在 log 空间和原空间之间搞混

对尺寸（宽高、深度）常用 $\log$ 空间回归，因为误差的相对量才重要。但评估指标在原空间算——训练 loss 的绝对值此时**没有可比性**，不要用 loss 数值横向比较两个不同参数化的模型。

### 3. fp16 下的平方溢出

$e^2$ 在 fp16 里上限约 $65504$，$e>256$ 就溢出成 inf。AMP 训练时回归 loss 一定要在 fp32 下算：

```python
with torch.autocast(device_type="cuda", enabled=False):
    loss = F.mse_loss(pred.float(), target.float())
```

### 4. `beta` 与学习率的耦合

SmoothL1 的 $\delta$ 决定"多大误差开始饱和"。$\delta$ 太小 → 几乎退化成 L1，收敛慢；$\delta$ 太大 → 几乎退化成 MSE，失去鲁棒性。它应该和**残差的典型量级**同阶，换数据集/换归一化方式后要重新设。

### 5. 逐元素 loss 不等于任务指标

回归 loss 低但下游指标差，通常说明 loss 假设和指标不一致。典型例子是轨迹预测：L1 最小化的是"平均路径"，但指标要的是"多模态里有没有一条对的"，于是需要 GMM NLL 这类分布化 loss —— 见 [轨迹预测的 Loss 与评测指标](./../../autonomous-driving/trajectory-loss-and-metrics.md)。

## 六、我的理解

一句话取舍：**你相信误差是"均匀的小抖动"就用 MSE，相信"大部分准、偶尔离谱"就用 L1 / SmoothL1。** 工程上绝大多数检测/回归任务默认 SmoothL1，不是因为它理论更优，而是因为它对标注噪声和标注错误都不敏感，训练更"抗造"。

## Related

- [Loss 知识地图](./index.md)
- [02 分类损失](./02-classification-losses.md) — CE 的梯度形式与 MSE 的对比
- [03 检测与分割损失](./03-detection-and-segmentation-losses.md) — 框回归为什么最终走向 IoU 族
- [05 多任务加权与数值稳定性](./05-loss-weighting-and-numerics.md) — reduction、AMP、归一化
- [Training Optimization](./../foundations/training-optimization/) — 梯度形状如何影响优化轨迹
