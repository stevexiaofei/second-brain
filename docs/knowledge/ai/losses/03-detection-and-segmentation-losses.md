---
title: 检测与分割损失：IoU 族 / DFL / Dice
type: concept
status: growing
tags: [Loss, ObjectDetection, Segmentation, GIoU, DIoU, CIoU, DFL, Dice]
created: 2026-12-17
updated: 2026-12-17
---

# 检测与分割损失：IoU 族 / DFL / Dice

> [Loss 专题](./index.md) 第 3 篇。这一篇的共同主题：**当"好"无法用逐元素误差表达时，loss 该怎么写。**

## 一句话理解

框的优劣是**重叠度**，掩码的优劣是**集合重叠比例**。逐元素 loss 优化的是"每个坐标都接近"，而任务要的是"整体重合"——两者在目标不完美时系统性错位，这就是 IoU 族和 Dice 存在的理由。

## 一、为什么 L1 不够：一个具体的错位

设真值框宽 $w^{gt}=100$，两个预测：

| 预测 | 单边坐标误差 | L1 总和 | IoU |
|---|---|---|---|
| A：$w=90$，中心对齐 | 10 | 10 | 0.90 |
| B：$w=100$，中心偏移 40 | 40（两个边各 20） | 40 | 0.43 |

L1 认为 A 好 4 倍，IoU 认为 A 好 2 倍。更糟的是**尺度依赖**：同样 10 像素误差，在 20 像素小目标上是灾难，在 500 像素大目标上可忽略——L1 对两者给同样的惩罚。

**结论**：框回归需要**尺度归一化 + 整体重叠**的度量。IoU 天然具备这两个性质。

## 二、IoU 族

记预测框 $B$、真值框 $B^{gt}$：

$$
\mathrm{IoU}=\frac{\lvert B\cap B^{gt}\rvert}{\lvert B\cup B^{gt}\rvert}
$$

### IoU Loss

$$
L_{\text{IoU}}=1-\mathrm{IoU}
$$

**缺陷**：两框不相交时 $\mathrm{IoU}=0$，loss 恒为 1，**梯度为 0**。检测早期大量预测框和真值不相交（尤其小目标），这些框完全学不到"往哪走"。

### GIoU：给不相交的情况一个方向

引入最小闭包框 $C$（能同时包住 $B$ 和 $B^{gt}$ 的最小框）：

$$
L_{\text{GIoU}}=1-\mathrm{IoU}+\frac{\lvert C\setminus (B\cup B^{gt})\rvert}{\lvert C\rvert}
$$

多出的项衡量"两框之间的空白有多大"，不相交时它会推动预测框向真值靠近，梯度不为零。

### DIoU：直接惩罚中心距离

$$
L_{\text{DIoU}}=1-\mathrm{IoU}+\frac{\rho^2(b,b^{gt})}{c^2}
$$

$\rho$ 是两框中心欧氏距离，$c$ 是闭包框对角线长度。相比 GIoU，它收敛更快，因为**直接优化了中心对齐**这个最直观的量。

### CIoU：再加长宽比

$$
L_{\text{CIoU}}=1-\mathrm{IoU}+\frac{\rho^2(b,b^{gt})}{c^2}+\alpha v,\qquad
v=\frac{4}{\pi^2}\left(\arctan\frac{w^{gt}}{h^{gt}}-\arctan\frac{w}{h}\right)^2
$$

$\alpha$ 是 $v$ 的自适应权重，$\alpha=\dfrac{v}{(1-\mathrm{IoU})+v}$。三项分别管：重叠、中心距离、形状相似度。

$\alpha$ 里带 $(1-\mathrm{IoU})$ 的原因：重叠还没做好时先别管形状，避免早期被长宽比项带偏——这是它比"直接加 $v$"更稳的关键。

### 选型

| Loss | 不相交时有梯度 | 优化中心 | 优化形状 | 备注 |
|---|---|---|---|---|
| IoU | 否 | 间接 | 间接 | 只在粗筛后或大目标上可用 |
| GIoU | 是 | 间接 | 间接 | 收敛慢于 DIoU |
| DIoU | 是 | 是 | 否 | 常用默认 |
| CIoU | 是 | 是 | 是 | 训练更慢，长宽比极端时反而不稳 |

> 实践上 DIoU / CIoU 差距不大，**框回归 loss 的收益远小于正负样本分配策略的收益**。这条经验值得记住：检测里 80% 的涨点来自"哪些 anchor 算正样本"，不是 loss 公式。

## 三、DFL：把框坐标当分布来学

分布式焦点损失（Distributed Focal Loss，GFL 提出）。思路：不要直接回归一个标量距离，而是预测它在离散区间上的**分布**，再取期望。

把目标位置 $y$ 附近的 $n+1$ 个离散点 $y_0<y_1<\dots<y_n$ 作为支撑，模型输出 logits，softmax 得 $p(y_i)$：

$$
\hat y=\sum_{i=0}^{n}\ p(y_i)\,y_i
$$

loss 用两个相邻 bin 的交叉熵（因为连续值只落在相邻两点之间）：

$$
L_{\text{DFL}}=-\Big[(y_{i+1}-y)\log p(y_i)+(y-y_i)\log p(y_{i+1})\Big]
$$

**为什么它比 L1 好**：

- 分布形式让模型能表达**不确定性**：边界模糊的框会得到更平的分布
- 期望是线性运算，梯度稳定；且分布约束让输出天然落在 $[y_0,y_n]$，不会跳出合理范围
- 与 GFL 的质量估计（IoU 分支）配套时，分类与定位的监督信号一致

代价是**每个坐标要输出 $n+1$ 维**（常见 $n=7$ 或 $15$），头变宽，且推理时要做期望计算。

## 四、分割：Dice / Tversky

逐像素 CE 的问题是**前景占比极小时被背景淹没**：99% 背景的数据里，全预测背景就有 99% 准确率，loss 已经很低。

Dice 系数直接度量集合重叠：

$$
\mathrm{Dice}=\frac{2\lvert A\cap B\rvert}{\lvert A\rvert+\lvert B\rvert},\qquad
L_{\text{Dice}}=1-\mathrm{Dice}
$$

按 batch 内的软计数实现（$p_i$ 为预测概率，$g_i$ 为真值 0/1）：

$$
L_{\text{Dice}}=1-\frac{2\sum_i p_i g_i+\epsilon}{\sum_i p_i+\sum_i g_i+\epsilon}
$$

$\epsilon$ 防止空掩码时除零。

Tversky 是 Dice 的加权推广：

$$
\mathrm{Tversky}=\frac{\lvert A\cap B\rvert}{\lvert A\cap B\rvert+\alpha\lvert A\setminus B\rvert+\beta\lvert B\setminus A\rvert}
$$

约定 $A$ 为预测、$B$ 为真值：$\lvert A\setminus B\rvert$ 是**误检**（多预测的部分），$\lvert B\setminus A\rvert$ 是**漏检**（真值没覆盖到的部分）。

- $\alpha=\beta=0.5$ 退化为 Dice
- $\alpha=\beta=1$ 退化为 IoU（Jaccard）
- $\beta>\alpha$ 加重**漏检**惩罚，$\alpha>\beta$ 加重**误检**惩罚

Focal Tversky 再在外面套一个 $(\cdot)^{1/\gamma}$，用于极小目标（如医学影像病灶）。

### CE + Dice 为什么常一起用

| | CE | Dice |
|---|---|---|
| 梯度来源 | 每个像素独立 | 整个区域的聚合统计 |
| 边界 | 对边界不敏感 | 对边界和整体形状敏感 |
| 训练稳定性 | 高（逐点、有界） | 低（聚合项，早期易震荡） |

组合后 CE 提供稳定的稠密梯度把模型带出随机初始化，Dice 负责把解推向"重叠好"的区域。常见配比是 1:1，或 CE 权重略高。

## 五、正负样本分配：loss 生效的前提

无论 loss 多好，**只有被标成正样本的预测才参与定位 loss**。三种主流机制：

| 机制 | 代表 | 判定方式 |
|---|---|---|
| 固定阈值（anchor-based） | Faster R-CNN、RetinaNet | IoU 过阈值即正 |
| 中心先验（anchor-free） | FCOS、CenterNet | 落在中心区域即正 |
| 动态分配 | ATSS、SimOTA、TOOD | 按统计量或代价矩阵为每个真值选 top-k |

用 ATSS / SimOTA 这类动态分配时，正样本的定位质量参差不齐，因此通常还要引入**质量估计**：让分类分支的监督目标不是 one-hot，而是该框与真值的 IoU（GFL 的 quality focal loss 就是 focal 套在这个软目标上）。否则分类分数高但定位差的框会排到前面，NMS 之后排名失真。

这条经验值得单列：**换 loss 之前先看分配策略**。分类 focal + 回归 L1/GIoU + DFL 这套组合能work，很大程度上是因为 SimOTA 把"该学哪些框"这件事解决好了。

## 六、实现要点

```python
import torch

def giou_loss(pred, target, eps=1e-7):
    """pred/target: (N, 4) xyxy 格式，同一坐标系"""
    # 交集
    lt = torch.max(pred[:, :2], target[:, :2])
    rb = torch.min(pred[:, 2:], target[:, 2:])
    wh = (rb - lt).clamp(min=0)
    inter = wh[:, 0] * wh[:, 1]
    # 并集
    area_p = (pred[:, 2] - pred[:, 0]) * (pred[:, 3] - pred[:, 1])
    area_g = (target[:, 2] - target[:, 0]) * (target[:, 3] - target[:, 1])
    union = area_p + area_g - inter + eps
    iou = inter / union
    # 闭包框
    lt_c = torch.min(pred[:, :2], target[:, :2])
    rb_c = torch.max(pred[:, 2:], target[:, 2:])
    wh_c = (rb_c - lt_c).clamp(min=0)
    area_c = wh_c[:, 0] * wh_c[:, 1] + eps
    # |C \ (B ∪ B^gt)| / |C|
    return (1 - iou + (area_c - union) / area_c).mean()

def dice_loss(prob, target, eps=1.0):
    """prob: (N, H, W) 已过 sigmoid；target: 0/1"""
    prob = prob.flatten(1)
    target = target.flatten(1)
    inter = (prob * target).sum(1)
    return (1 - (2 * inter + eps) / (prob.sum(1) + target.sum(1) + eps)).mean()
```

## 七、五个常见坑

1. **坐标系混用**：`xyxy` 和 `cxcywh` 混着算 IoU，结果看似正常其实全错。函数入口就写清并断言。
2. **IoU 在 $[0,1]$ 之外**：未裁剪的框或负宽高会让 IoU 为负/大于 1，进而让 loss 为负、loss 曲线"越训越小"到奇怪的位置。计算前 `clamp` 宽高到 $\ge 0$。
3. **Dice 的 batch 归约方式**：per-image 求 Dice 再平均 ≠ 全 batch 一起求 Dice。前者让小目标权重更大，后者被大目标主导。两种都有人用，但要在实验记录里写清用的是哪个。
4. **分类与回归权重不匹配**：分类项与定位项量级差异大时，一个任务的梯度会压死另一个。这是多任务加权的典型场景，见 [05 篇](./05-loss-weighting-and-numerics.md)。
5. **空掩码 / 无真值图**：一张图里没有目标时，Dice 分母为 0，必须靠 $\epsilon$ 兜底；同时要确认回归 loss 不会因为"没有正样本"而变成 `NaN`（常见做法是返回 0 或跳过的样本数要在 DDP 各卡一致）。

## 八、我的理解

检测分割的 loss 演化有一条清晰主线：**越来越贴近评估指标**。从 L1（坐标）→ IoU（重叠）→ GIoU/DIoU/CIoU（重叠 + 几何先验）→ DFL（分布 + 不确定性），每一步都在把"人认为重要但公式没编码"的东西补进去。

代价是 loss 越来越复杂、超参越来越多。所以我的判断标准是：**如果换 loss 的收益小于换样本分配策略的收益，就不要换 loss。** 这句话在检测任务上几乎总是成立。

## Related

- [Loss 知识地图](./index.md)
- [01 回归损失](./01-regression-losses.md) — 为什么 L1 在框回归上会错位
- [02 分类损失](./02-classification-losses.md) — focal 与质量估计
- [05 多任务加权与数值稳定性](./05-loss-weighting-and-numerics.md) — 分类项与定位项的权重
- [U-Net](./../architectures/05-unet.md) — 分割主干与 Dice 的搭配场景
- [轨迹预测的 Loss 与评测指标](./../../autonomous-driving/trajectory-loss-and-metrics.md) — 另一个"指标与 loss 对齐"的实例
