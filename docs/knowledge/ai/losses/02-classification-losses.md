---
title: 分类损失：CE / BCE / Focal / Label Smoothing
type: concept
status: growing
tags: [Loss, Classification, CrossEntropy, BCE, FocalLoss, LabelSmoothing]
created: 2026-12-17
updated: 2026-12-17
---

# 分类损失：CE / BCE / Focal / Label Smoothing

> [Loss 专题](./index.md) 第 2 篇。分类 loss 的家族看起来很多，但它们共享同一个梯度形式：**预测减标签**。

## 一句话理解

交叉熵就是"用预测分布去拟合标签分布"的负对数似然；它之所以在分类里几乎不可替代，是因为经过 softmax/sigmoid 后，**梯度恰好是 $\hat p-y$**——量级被自动限制在 $[-1,1]$，不会爆炸。

## 一、多分类：softmax + 交叉熵

logits $z\in\mathbb{R}^{K}$，预测概率

$$
\hat p_k=\frac{\exp(z_k)}{\sum_j \exp(z_j)}
$$

标签为类别 $c$ 时：

$$
L_{\text{CE}}=-\log \hat p_c
$$

对 logits 求导：

$$
\frac{\partial L}{\partial z_k}=\hat p_k-\mathbb{1}[k=c]
$$

**这个形式的三个好处**：

1. 量级有界在 $[-1,1]$，无论 logits 多大都不会爆炸
2. 预测越错（$\hat p_c\to 0$）梯度越接近 $-1$，是"错得越多修得越快"
3. 只在 softmax 之后出现，所以**必须直接吃 logits**（`F.cross_entropy`），不要先手动 softmax 再取 log——那是数值事故的固定来源

```python
import torch
import torch.nn.functional as F

# 正确：直接传 logits
loss = F.cross_entropy(logits, target, reduction="mean")        # target: (N,) int64

# 类别加权（长尾数据）
w = torch.tensor([1.0, 2.0, 5.0])
loss = F.cross_entropy(logits, target, weight=w)

# 软标签 / 知识蒸馏
loss = F.cross_entropy(logits, soft_target)                     # soft_target: (N, K) 每行和为 1
# 等价写法（更稳）
loss = -(soft_target * F.log_softmax(logits, dim=-1)).sum(-1).mean()
```

`F.cross_entropy` 内部走 `log_softmax + nll_loss`，是数值稳定的融合实现。手写 `-(y * logits.softmax(-1).log())` 在 fp16 下极易出 `-inf` / `NaN`。

### ignore_index 与 padding

序列任务里 padding 位置不该贡献 loss：

```python
loss = F.cross_entropy(logits.view(-1, K), target.view(-1),
                       ignore_index=-100, reduction="mean")
```

注意 `reduction="mean"` 在 `ignore_index` 下是除以**有效 token 数**，不是总 token 数——这是很多人算错 loss 曲线的原因。

## 二、多标签：sigmoid + BCE

$K$ 个互相独立的二分类，每个位置各自过 sigmoid：

$$
L_{\text{BCE}}=-\frac{1}{N}\sum_i\sum_k \Big[y_{ik}\log \sigma(z_{ik})+(1-y_{ik})\log\big(1-\sigma(z_{ik})\big)\Big]
$$

梯度同样是 $\sigma(z)-y$。这就是"CE 和 BCE 是同一个东西"的含义：**差别只在归一化分母（softmax 跨类别竞争 vs sigmoid 各自独立）**。

```python
# 必须用 with_logits 版本，内部做 log-sum-exp 稳定化
loss = F.binary_cross_entropy_with_logits(logits, target)

# 正样本稀疏时给正类加权
pos_weight = torch.tensor([10.0])
loss = F.binary_cross_entropy_with_logits(logits, target, pos_weight=pos_weight)
```

**什么时候用 BCE 而不是 CE**：标签可以同时为真（多标签、逐像素多通道掩码、检测的 centerness 分支）。用 softmax 会强行让类别互斥，是常见的建模错误。

## 三、Label Smoothing

把 one-hot 标签软化：

$$
y_k'=(1-\varepsilon)\,\mathbb{1}[k=c]+\frac{\varepsilon}{K}
$$

代价函数变成与软标签的 CE。它解决的是**过度自信**问题：one-hot 目标要求 $\hat p_c\to 1$，等价于要求 logit 差 $\to\infty$，模型会把权重范数推得很大；软化后最优 logit 差是有界的。

副作用（很重要）：

- **会损失"置信度校准"**，模型输出的概率不再适合直接当置信度用
- 在**知识蒸馏**里当学生目标时，若教师也做过 smoothing，会双重平滑，通常要关掉一边
- 与 focal loss 叠加时要小心：focal 想放大难样本，smoothing 把"难"的定义改了

## 四、Focal Loss

$$
L_{\text{focal}}=-\alpha_t\,(1-\hat p_t)^{\gamma}\log \hat p_t
$$

其中 $\hat p_t$ 是**正确类**的预测概率。两个因子：

- $(1-\hat p_t)^\gamma$：**调制项**。已经预测对的简单样本（$\hat p_t\to 1$）权重趋 0，梯度集中到难样本
- $\alpha_t$：类别加权，缓解正负不平衡

$\gamma=0,\alpha=1$ 时退化回标准 CE。原论文用 $\gamma=2,\alpha=0.25$（正类权重 0.25，因为负类数量远多）。

```python
def sigmoid_focal_loss(logits, targets, alpha=0.25, gamma=2.0, reduction="mean"):
    p = torch.sigmoid(logits)
    ce = F.binary_cross_entropy_with_logits(logits, targets, reduction="none")
    p_t = p * targets + (1 - p) * (1 - targets)          # 正确类的概率
    alpha_t = alpha * targets + (1 - alpha) * (1 - targets)
    loss = alpha_t * (1 - p_t) ** gamma * ce
    return loss.mean() if reduction == "mean" else loss.sum()
```

**什么时候它不灵**：

- 数据**没有**大量简单负样本时（focal 的核心收益来源就是压制它们），加上去只是多调两个超参
- 训练后期：简单样本被压到几乎零权重后，有效样本数骤降，容易过拟合或震荡
- dense prediction 里若已有 OHEM / 正负采样，focal 与它功能重叠

> 工程经验：**先解决采样与正负分配，再考虑 focal**。focal 是"不改变数据分布、只改变权重"的轻量方案，代价是超参敏感。

## 五、Soft-target KL 与蒸馏

知识蒸馏里学生拟合教师的输出分布：

$$
L_{\text{KD}}=T^2\cdot \mathrm{KL}\big(p_{\text{teacher}}^{(T)}\,\Vert\, p_{\text{student}}^{(T)}\big)
$$

- 温度 $T$ 把分布拉平，让"错误类别之间的相对关系"（暗知识）变得可见
- $T^2$ 因子是因为梯度随 $1/T^2$ 缩小，乘回来让蒸馏项与硬标签项量级可比
- 教师分布固定时，KL 与 CE 只差一个常数（教师的熵），实现上直接用 CE 更省

## 六、类别不平衡的三种解法与取舍

| 方案 | 做法 | 优点 | 代价 |
|---|---|---|---|
| 重采样 | 过采样少数类 / 欠采样多数类 | 不改 loss，简单 | 过采样易过拟合；欠采样丢信息 |
| 重加权 | `weight=` / `pos_weight` | 不改数据 | 权重需调；极端权重导致梯度方差大 |
| 改 loss 形状 | Focal / Dice | 自适应，无需预设比例 | 超参敏感，与校准冲突 |

**先看指标再选方案**：如果评估看的是 mAP 这类对每类平均的指标，重采样/重加权通常比 focal 更直接；如果看的是像素级 IoU 且前景极小，Dice 类 loss 更对症（见 [03 篇](./03-detection-and-segmentation-losses.md)）。

## 七、五个常见坑

1. **先 softmax 再 log**：`log(softmax(z))` 在 fp16 下会因 `softmax` 下溢到 0 而得到 `-inf`。永远用 `log_softmax` / `cross_entropy`。
2. **CE 用了 one-hot 的 float 标签却传 int 接口**：形状对不上会静默广播，得到看似正常但错的 loss。
3. **BCE 用了 `binary_cross_entropy`（输入必须是概率）却喂了 logits**：该函数会把输入 clamp 到 $[0,1]$，logits 一旦跑出这个区间梯度就被截断，模型随后几乎学不动、loss 停在某个高位不再下降。必须用 `_with_logits`。
4. **`ignore_index` + `reduction="mean"` 的分母**：跨卡时若各卡有效 token 数不同，简单平均会让短序列卡权重偏大。严谨做法是 `reduction="sum"` 后手动除以全局有效 token 数。
5. **label smoothing 与 focal 同时开**：两者都在改"难样本"的定义，叠加后行为难以解释，实验记录里要单独 ablation。

## 八、我的理解

分类 loss 的家族表面上在比公式，实际上只在三个自由度上做选择：

1. **归一化范围**：跨类别竞争（softmax）还是各自独立（sigmoid）
2. **样本权重**：均匀（CE）、按类别（$\alpha$）、按难度（focal）
3. **目标软硬**：one-hot、平滑、还是教师分布

把这个三维想清楚，遇到任何"新提出的分类 loss"都能立刻定位它在改哪一维。

## Related

- [Loss 知识地图](./index.md)
- [01 回归损失](./01-regression-losses.md) — 梯度形状的对照
- [03 检测与分割损失](./03-detection-and-segmentation-losses.md) — focal 在 dense prediction 里的形态
- [04 生成与表示学习损失](./04-generative-and-contrastive-losses.md) — InfoNCE 与 CE 的关系
- [轨迹预测的 Loss 与评测指标](./../../autonomous-driving/trajectory-loss-and-metrics.md) — 分类 + 回归混合 loss 的领域实例
