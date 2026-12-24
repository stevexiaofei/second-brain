---
title: 生成与表示学习损失：ELBO / 扩散 / InfoNCE / Triplet
type: concept
status: growing
tags: [Loss, ELBO, KL, Diffusion, GAN, InfoNCE, ContrastiveLearning]
created: 2026-12-17
updated: 2026-12-17
---

# 生成与表示学习损失：ELBO / 扩散 / InfoNCE / Triplet

> [Loss 专题](./index.md) 第 4 篇。前两篇在拟合**一个点**，这一篇在拟合**分布之间的关系**。

## 一句话理解

生成模型和表示学习的 loss 都在做同一件事：**约束两个分布（或两个向量）的相对位置**。KL 让分布靠近，对抗让分布难以区分，InfoNCE 让正样本对靠近、负样本对推远。

## 一、从最大似然到 ELBO

生成模型想最大化数据似然 $\log p_\theta(x)$，但 $p_\theta(x)=\int p_\theta(x\mid z)p(z)dz$ 不可解。引入近似后验 $q_\phi(z\mid x)$：

$$
\log p_\theta(x)\ \ge\ \underbrace{\mathbb{E}_{q_\phi(z\mid x)}\big[\log p_\theta(x\mid z)\big]}_{\text{重建项}}\ -\ \underbrace{\mathrm{KL}\big(q_\phi(z\mid x)\,\Vert\,p(z)\big)}_{\text{正则项}}\ =\ \mathcal{L}_{\text{ELBO}}
$$

这个不等式（Jensen）就是 VAE 的 loss 取负号后的全部内容：

$$
L_{\text{VAE}}=-\mathbb{E}_{q_\phi}\big[\log p_\theta(x\mid z)\big]+\mathrm{KL}\big(q_\phi(z\mid x)\,\Vert\,p(z)\big)
$$

- **重建项**：解码器要好（连续数据下退化为 MSE）
- **正则项**：编码出的后验不能离先验 $p(z)=\mathcal{N}(0,I)$ 太远，否则采样时 $z\sim p(z)$ 落在编码器没见过的区域

对角高斯假设下 KL 有闭式解：

$$
\mathrm{KL}=\frac{1}{2}\sum_{j}\Big(\mu_j^2+\sigma_j^2-1-\log\sigma_j^2\Big)
$$

**这个 KL 是 VAE 模糊的根源**：两项在拉锯——重建项想让 $\sigma\to 0$（确定编码，信息量大），KL 想让 $\mu\to 0,\sigma\to 1$（退化为先验，信息量为零）。平衡点的结果就是"每个维度都保留一点、但都不精确"，于是生成图像偏糊。$\beta$-VAE 就是给 KL 项乘权重来显式调这个 trade-off。

## 二、扩散模型的简化 loss

扩散模型也是 ELBO，但**逐时间步展开后化简**为去噪回归。以 $\epsilon$-预测为例：

$$
L_{\text{simple}}=\mathbb{E}_{t,x_0,\epsilon}\Big[\big\lVert \epsilon-\epsilon_\theta(x_t,t)\big\rVert^2\Big],\qquad x_t=\sqrt{\bar\alpha_t}\,x_0+\sqrt{1-\bar\alpha_t}\,\epsilon
$$

原始 ELBO 的每一项带权重 $\frac{\beta_t^2}{2\sigma_t^2\alpha_t(1-\bar\alpha_t)}$，DDPM 论文发现**直接丢掉这些权重**（即 $L_{\text{simple}}$）效果更好——它等价于给不同噪声水平重新加权，让训练更关注中段噪声。

### 三种预测目标

| 目标 | 回归什么 | 适用 |
|---|---|---|
| $\epsilon$-prediction | 加进去的噪声 | 通用默认，DDPM/Stable Diffusion |
| $x_0$-prediction | 干净图像 | 高质量区间（小 $t$）表现好 |
| v-prediction | $v=\alpha_t\epsilon-\sigma_t x_0$ | 极低/极高噪声两端都稳定，视频与蒸馏常用 |

三者可以互相转换，差别在于**不同 SNR 区间上的梯度权重**。$\epsilon$-pred 在 $t\to T$（纯噪声）时信噪比极低，目标本身几乎是随机的；v-pred 在所有 SNR 上目标方差一致，因此在高噪声阶段的训练信号更有效。

### 常见实现要点

```python
import torch
import torch.nn.functional as F

def diffusion_loss(model, x0, alphas_cumprod):
    """x0: (B,C,H,W)；alphas_cumprod: (T,) 累积 alpha"""
    B = x0.shape[0]
    t = torch.randint(0, len(alphas_cumprod), (B,), device=x0.device)
    a_bar = alphas_cumprod[t].view(B, 1, 1, 1)
    eps = torch.randn_like(x0)
    x_t = a_bar.sqrt() * x0 + (1 - a_bar).sqrt() * eps
    eps_pred = model(x_t, t)
    return F.mse_loss(eps_pred, eps)      # 注意这是 L_simple，不是原始 ELBO
```

**时间步采样分布本身就是一个超参**。均匀采样 $t\sim\mathcal{U}(0,T)$ 是最简单的，但也可以按 SNR 加权重采样（如 logit-normal），这相当于在 loss 层面做重要性采样。

## 三、GAN：minimax 与它的实用替代

理论形式是 JS 散度的估计：

$$
\min_G\max_D\ \mathbb{E}_{x\sim p_{\text{data}}}\big[\log D(x)\big]+\mathbb{E}_{z}\big[\log(1-D(G(z)))\big]
$$

问题：生成器早期 $D(G(z))\approx 0$，$\log(1-D)$ 饱和，**梯度消失**。实用形式换成非饱和损失：

$$
L_G=-\mathbb{E}_z\big[\log D(G(z))\big]
$$

梯度不再饱和。后续 WGAN 用 Wasserstein 距离 + 梯度惩罚（Lipschitz 约束）解决训练不稳定；hinge loss 是又一种常见变体。

**GAN loss 的本质**：没有固定的目标函数，loss 值本身**不可解释、不可跨实验比较**。看 GAN 的训练曲线只能看趋势，不能看绝对值。

## 四、InfoNCE：对比学习的统一形式

一个正样本对 $(q,k^+)$ 与 $N-1$ 个负样本，构成一个 $N$ 类分类问题（哪一个是正样本）：

$$
L_{\text{InfoNCE}}=-\log\frac{\exp(\mathrm{sim}(q,k^+)/\tau)}{\sum_{j=1}^{N}\exp(\mathrm{sim}(q,k_j)/\tau)}
$$

$\mathrm{sim}$ 通常是余弦相似度（特征先 L2 归一化），$\tau$ 是温度。

**它和交叉熵是同一个公式**：只是"类别"变成了"哪个样本是正样本"，logits 变成相似度矩阵的一行。这个观察很重要——所以 02 篇讲的 CE 性质（梯度有界、log-softmax 稳定）在这里全部适用。

### 为什么需要温度

$$
\lim_{\tau\to 0}\ L\to\ \text{hard max（只关注最难的负样本）},\qquad
\lim_{\tau\to\infty}\ L\to\ \text{均匀加权}
$$

$\tau$ 小 → 训练信号尖锐、关注难负样本，但梯度方差大、易崩塌；$\tau$ 大 → 平滑但对"区分度"要求低。CLIP 把 $\log(1/\tau)$ 做成可学习参数、初始化为 $\tau=0.07$；SimCLR 固定用 $\tau=0.1$ 左右。

### 负样本从哪来

| 来源 | 代表 | 关键约束 |
|---|---|---|
| 同 batch 其他样本 | SimCLR | batch 越大越好（需要大 batch 或梯度累积） |
| 队列（memory queue） | MoCo | 队列要动量更新编码器，否则特征不一致 |
| 显式挖掘的难负样本 | 检索类任务 | 挖掘策略本身成为超参，且可能引入假负样本 |

**假负样本**是对比学习最隐蔽的坑：两个样本语义相同但被当成负样本对，会把本来该靠近的表示推开。数据去重和标签感知的负样本筛选是必要工程。

## 五、Triplet Loss 与 SupCon

$$
L_{\text{triplet}}=\max\Big(0,\ \lVert f(a)-f(p)\rVert^2-\lVert f(a)-f(n)\rVert^2+m\Big)
$$

margin $m$ 决定"正负对之间要拉开多少"。相比 InfoNCE：

| | Triplet | InfoNCE |
|---|---|---|
| 负样本数 | 一次一个（或少量） | 一次 $N-1$ 个 |
| 梯度效率 | 低，需精心构造三元组 | 高，一个 batch 全用上 |
| 超参 | margin | 温度 |
| 适用 | 度量学习、检索、人脸 | 自监督预训练、多模态对齐 |

SupCon 是有标签版的对比学习：把同类样本都当正样本，同一 anchor 可以有多个正例，形式仍是 softmax over 相似度。

## 六、五个常见坑

1. **ELBO 的 KL 方向写反**：$\mathrm{KL}(q\Vert p)$ 和 $\mathrm{KL}(p\Vert q)$ 不是一回事。前者（VAE 用的）是 mode-covering，后者（reverse KL）是 mode-seeking，生成行为完全不同。
2. **扩散 loss 少乘或不乘系数**：`L_simple` 直接对 $\epsilon$ 做 MSE，**不要**再人为除以 $\sqrt{1-\bar\alpha_t}$——那会把权重重加回来，破坏 DDPM 论文的结论。
3. **相似度没归一化**：InfoNCE 里若特征没 L2 归一化，范数大的样本会主导 softmax，训练不稳定且温度失效。
4. **$\tau$ 用 `exp` 参数化却忘了 clamp 上界**：`logit_scale.exp()` 在参数被推大后直接溢出成 `inf`，loss 立刻 `NaN`。常见保护是 `logit_scale.clamp(max=100).exp()`，并在 `logits` 上再 `clamp` 一次。
5. **GAN 的 loss 绝对值跨实验比较**：换了判别器结构或 loss 变体后，loss 曲线数值没有可比性，只能看"是否平衡"（$D$ 与 $G$ 的 loss 是否同时停滞）。

## 七、与已有笔记的连接

- ELBO 的完整推导与 DDIM 的化简：[Diffusion Models](./../foundations/diffusion/) 与 [DDIM 论文](./../foundations/diffusion/ddim-paper.md)
- 扩散主干的结构：[DiT](./../architectures/03-dit.md)（adaLN-Zero 条件注入）与 [U-Net](./../architectures/05-unet.md)
- 多模态对齐里的对比学习：CLIP 类的 InfoNCE 用法与 [ViT](./../architectures/02-vit.md) 的视觉编码器配套

## 八、我的理解

生成与表示学习的 loss 有一个共同特征：**它们不直接定义"输出应该等于什么"，只定义"输出之间应该保持什么关系"**。这正是它们难以调试的原因——loss 降了不代表生成好，也不代表表示有意义，必须靠下游指标（FID、检索 recall、线性探针准确率）来判断。

所以在这类任务上，我的习惯是：**loss 只用来判断"训练是否在进行"，不用来判断"模型是否变好"。**

## Related

- [Loss 知识地图](./index.md)
- [02 分类损失](./02-classification-losses.md) — InfoNCE 与 CE 是同一个公式
- [05 多任务加权与数值稳定性](./05-loss-weighting-and-numerics.md) — 重建项与 KL 项的平衡技巧
- [Diffusion Models](./../foundations/diffusion/) — DDIM 与扩散过程
- [Attention 头变体](./../attention-head-variants.md) — 对比学习常用的大模型主干
