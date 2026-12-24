---
title: ViT：把图像切成 patch 当 token
type: concept
status: seed
tags: [ViT, Vision-Transformer, Patch-Embedding, Inductive-Bias, Image-Classification, Swin]
created: 2026-12-15
updated: 2026-12-15
source: Dosovitskiy et al., "An Image is Worth 16x16 Words" (ICLR 2021)；含常见变体（Swin / DeiT）的对比整理
---

# ViT：把图像切成 patch 当 token

> [网络结构](./index.md) 系列第 2 篇。前置：[Transformer 基本结构](./01-transformer.md)。

## 一句话理解

**把图片切成 $16\times16$ 的方块，每块拉直、线性投影成一个"词"，然后直接用标准 Transformer encoder。** 分类时在序列前面加一个 `[CLS]` token，取它的输出做分类。

论文标题就是这个意思：一张 224×224 的图，等于 196 个"16×16 的词"。

## 为什么重要

- 它把**视觉 backbone 的范式**从"卷积堆叠"换成了"通用序列建模"，此后的 DETR、SAM、MAE、Swin 都是这条路
- 它给出了一个清晰的结论：**卷积的归纳偏置不是必需的，但需要数据来换**（见 §4）
- 在自动驾驶 / BEV 场景里，多视角图像 patch 化成 token 与 query 做交叉注意力，是很多 BEV 模型的标准做法

## 一、前向过程（四步）

```text
输入图像 x ∈ R^{H×W×C}
      │  ① 切成 N 个 p×p 的 patch，拉直
      ▼
   N 个 p²·C 维向量，N = (H/p)·(W/p)
      │  ② 线性投影（等价于一个 kernel=stride=p 的卷积）→ d 维
      ▼
   N 个 patch embedding（这就是"词向量"）
      │  ③ 前面拼一个可学习的 [CLS] token，再加位置嵌入
      ▼
   (N+1) × d 的序列
      │  ④ 过 L 层标准 Transformer encoder（Pre-LN）
      ▼
   取 [CLS] 位置的输出 → MLP head → 类别
```

尺寸举例：$224\times224$、$p=16$、$C=3$ → $N=196$ 个 patch，每块 $256\times3=768$ 维。

两个实现细节：

- **patch embedding 不需要真的"切"**：直接用一个卷积 `Conv2d(C, d, kernel_size=p, stride=p)`，输出展平就是序列，等价且快
- **位置嵌入是可学习的 1D 参数**（长度 $N+1$）；论文试过 2D-aware 编码，收益不明显，就用了最简单的

## 二、为什么需要 `[CLS]`

Transformer encoder 输出的是"每个位置一个向量"，没有天然的整体表示。加一个不对应任何真实 patch 的 `[CLS]` 位置，让它在多层自注意力里汇总全局信息，最后只取它做分类——本质上是"把全局表示任务外包给一个可学习的 token"。

替代方案是**对 patch 输出做全局平均池化**（后来很多工作这么做，效果差不多）。

## 三、位置信息从哪来

切 patch 之后，图像空间结构被抹平了（和序列一样是"一袋 token"）。位置嵌入告诉模型"这块来自左上还是右下"。

改造分辨率时（比如从 224 微调到 384），位置嵌入要做**插值**——这是 ViT 论文里明确写到的一个细节。

## 四、关键结论：归纳偏置与数据量的交换

| | CNN（ResNet 等） | ViT |
|---|---|---|
| 内置先验 | 局部性、平移等变性 | 几乎没有 |
| 小数据表现 | **更好** | 更差（要学的东西太多） |
| 大数据表现 | 饱和 | **反超**（JFT-300M 上 ViT-H/14 明显更好） |

这就是论文的核心论点：**卷积的"便宜"来自先验，ViT 把这部分先验换成"更多数据 + 更大模型"去学**。所以：

- 数据量不够时，别用原生 ViT，要么用 CNN，要么用 **混合模型**（CNN 提特征 + 后面的 token 再进 Transformer，即 hybrid）
- 后来的 **DeiT** 用强数据增强、蒸馏来补数据不足，让小数据也能训 ViT

## 五、命名与规模

`ViT-{B|L|H}/{p}`：模型规模 / patch 大小。例如 `ViT-B/16` = Base 规模、16×16 的 patch。

两个方向性的权衡：

- **patch 越小** → token 越多 → 表达更细，但注意力是 $O(N^2)$（$N$ 翻倍，注意力计算涨 4 倍）
- **模型越大** → 论文结论是"更大模型 + 更多数据"比"更小 patch"更有效

## 六、之后的重要变体

| 变体 | 解决什么 |
|---|---|
| **Swin** | 在局部窗口内做注意力 + 窗口移动，把复杂度降到近似线性；引入层次化特征图 |
| **DeiT** | 数据增强 + 蒸馏，让 ViT 在 ImageNet-1k 上也能训得起来 |
| **MAE** | 掩码重建的自监督预训练，绕开"标注数据贵" |
| **MLP-Mixer** | 干脆不用注意力，交替做"通道混合 + token 混合"的 MLP |

> 面向检测/分割时，原生 ViT 只有一个尺度，通常要配合 SWin 这类的层次化输出，或额外接 FPN 式结构。

## 七、常见误解

1. **"ViT 完全不用卷积"**：patch embedding 本身就是个 stride=p 的卷积；hybrid 版本前面还接 CNN。
2. **"patch 越大越省越好"**：token 变少会让小目标细节丢失。
3. **"ViT 天然支持任意分辨率"**：位置嵌入长度是固定的，换分辨率要插值。

## 我的理解

- ViT 的价值不在"更强"，而是**证明了通用性**：只要把数据正确切分成 token，同一套 Transformer 原语就能覆盖另一种模态——这一点直接决定了后来 DiT 的可行性（见 [DiT](./03-dit.md)）。
- 它也是"归纳偏置可以交易"的最好例子：**用数据换架构**。判断该不该用 ViT，先问数据量在什么量级。
- 对实际工程：如果真的在中等规模数据上做检测，**Swin 这类局部窗口方案通常比原版 ViT 更稳**。

## Related

- [Transformer 基本结构](./01-transformer.md) — 骨架（本文只是换了输入表示）
- [DiT：把扩散模型的主干换成 Transformer](./03-dit.md) — 同样的"patch 化"思路用在 latent 上
- [网络结构知识地图](./index.md) — 家族谱系与选型
- [Attention 头变体](../attention-head-variants.md) — 多头怎么切、KV 怎么共享
- [FlashAttention 专题](../systems/flash-attention/) — token 变多后的算力瓶颈怎么解

## References

- Dosovitskiy et al., *An Image is Worth 16x16 Words: Transformers for Image Recognition at Scale* (ICLR 2021)
- Liu et al., *Swin Transformer* (ICCV 2021)
- Touvron et al., *Training data-efficient image transformers (DeiT)* (ICML 2021)
- He et al., *Masked Autoencoders Are Scalable Vision Learners (MAE)* (CVPR 2022)
- Tolstikhin et al., *MLP-Mixer* (NeurIPS 2021)
