---
title: DiT：把扩散模型的主干换成 Transformer
type: concept
status: seed
tags: [DiT, Diffusion-Transformer, Latent-Diffusion, adaLN-Zero, Conditioning, Diffusion]
created: 2026-12-15
updated: 2026-12-15
source: Peebles & Xie, "Scalable Diffusion Models with Transformers" (ICCV 2023)；与 ddpm / latent diffusion 的关系整理
---

# DiT：把扩散模型的主干换成 Transformer

> [网络结构](./index.md) 系列第 3 篇。前置：[Transformer 基本结构](./01-transformer.md)、[ViT](./02-vit.md)。背景可对照 [Diffusion / DDIM 笔记](../foundations/diffusion/ddim-paper.md)。

## 一句话理解

**扩散模型的去噪网络（denoiser）原本是 U-Net，DiT 把它换成了纯 Transformer**：在 VAE 的 latent 空间里做 patchify，用一堆 Transformer block 预测噪声；时间步和类别条件通过 **adaLN-Zero** 注入。

它证明了：**扩散模型的"架构先验"也不是必需的**，只要规模够，Transformer 一样能做好去噪——而且 FID 随算力平滑变好。

## 为什么重要

- 这是"Transformer 统一一切"的第三步：文本 → 图像（ViT）→ **生成（DiT）**
- 它把扩散模型接进了 **scaling law** 的叙事：论文的核心图就是 "FID 随 Gflops 单调变好"
- 后世的 **SiT、PixArt-α、SD3（MMDiT）** 都是这条线上的延续

## 一、整体数据流

```text
真实图像 x₀ (256×256×3)
   │  VAE 编码（f=8 下采样，冻结）
   ▼
latent z ∈ R^{32×32×4}
   │  ① patchify（p=2 → 16×16 = 256 个 token）
   ▼
token 序列 ──┐
             │  ② N 层 Transformer block（每层用 adaLN 接收 (t, c) 条件）
   t, c ──────┘
             │  ③ 线性层 + reshape
             ▼
   预测噪声 ε_θ(z_t, t, c)，与真噪声算 MSE
```

训练目标就是 DDPM 的简单损失：

$$
\mathcal{L}=\mathbb{E}_{z_0,\epsilon,t}\Big[\big\lVert \epsilon-\epsilon_\theta(z_t,\,t,\,c)\big\rVert^2\Big]
$$

推理时从 $z_T\sim\mathcal{N}(0,I)$ 采样，迭代去噪得到 $z_0$，再 VAE 解码回像素。

## 二、三个设计选择（论文的消融就是这个）

### 1. patch 大小

`DiT-XL/2` 里的 `/2` 就是 patch size。latent 32×32、patch 2×2 → 16×16=256 个 token。

- patch 越小 → token 越多 → 算得更贵但更细
- patch 越大 → token 少 → 快，但细节损失

（和 [ViT](./02-vit.md) 里"patch 大小 ↔ token 数"的权衡完全同构。）

### 2. 怎么把条件 (t, c) 注入

这是 DiT 最核心的一组消融，四种方案从弱到强：

| 方案 | 做法 | 结果 |
|---|---|---|
| in-context | 把 t、c 的 embedding 当作额外 token 拼进序列 | 可用，但弱 |
| cross-attention | 加一层交叉注意力，K/V 来自条件 | 更好 |
| adaLN | 用条件生成 LayerNorm 的缩放/平移参数 | 更好 |
| **adaLN-Zero** | adaLN + **门控残差清零初始化** | **最好**，成为后续标准 |

### 3. adaLN-Zero 具体长什么样

条件向量 $c_{emb}$（时间嵌入 + 类别嵌入）经过一个小 MLP，为每个 block 产出六个量：$\gamma,\beta,\alpha$（注意力子层）与 $\gamma',\beta',\alpha'$（MLP 子层），于是

$$
\mathrm{adaLN}(h)=\gamma\cdot\mathrm{LN}(h)+\beta,\qquad
h \leftarrow h+\alpha\cdot \mathrm{Attention}(\mathrm{adaLN}(h))
$$

**"Zero" 指的是**：把产出 $\gamma,\beta,\alpha$ 的那层 MLP 与最后的输出层都**零初始化**。这样训练开始时 $\alpha=0$，每个 block 退化成恒等映射——网络从一开始就是个"干净的恒等堆叠"，训练更稳、收敛更快。这和 GPT-2/ResNet 里"残差分支末层零初始化"是同一个技巧。

## 三、规模与结果

命名同 ViT：`DiT-{B|L|XL}/{p}`，例如 `DiT-XL/2` 约 6.75 亿参数、28 层、隐层 1152。

论文主结果（ImageNet 256×256，类别条件）：**DiT-XL/2 达到 FID 2.27**（配合 classifier-free guidance），当时是 SOTA。

更重要的结论是趋势：**FID 与模型 Gflops 呈明显负相关**——把 U-Net 的卷积先验换成 Transformer 之后，扩散模型同样吃到了"规模换质量"的红利。

## 四、和 U-Net 的取舍

| | U-Net（原 LDM 主干） | DiT |
|---|---|---|
| 结构先验 | 强（多尺度、局部卷积、跳跃连接） | 弱（各向同性的 Transformer） |
| 小数据 | 更省样本 | 亚于 U-Net |
| 大规模 | 饱和较早 | **扩展性更好** |
| 与 Transformer 生态 | 难以复用 LLM 的技巧 | 可直接吃 scaling、并行、kernel 优化 |

结论和 ViT 那一篇如出一辙：**先验可以换成数据与算力**。

## 五、后续演化

- **SiT**：换 flow matching 目标，结构沿用 DiT
- **PixArt-α**：把类别条件换成文本条件（cross-attention），降低训练成本
- **SD3 / MMDiT**：双流（文本 / 图像）Transformer，取代 U-Net 成为新一代扩散主干
- 视频生成（如 Sora 一类）同样走这条"latent patch + Transformer"路线

## 六、常见误解

1. **"DiT 直接在像素上做注意力"**：不是，先经 VAE 压到 latent，再 patchify——否则 token 数会爆炸。
2. **"adaLN-Zero 只是个归一化"**：它的关键在于**零初始化的门控**，让深层网络从恒等开始训练。
3. **"换掉 U-Net 就全面更强"**：小数据/小算力下 U-Net 仍更划算，DiT 的胜利是**规模化**的胜利。

## 我的理解

- DiT 是"架构先验 ↔ 算力"这条交换律在生成模型上的第三次验证（前两次是 ViT 与 LLM）。所以看到新模态时，一个高信噪比的判断是：**这个任务的数据能不能便宜地 token 化？** 能，就大概率会被 Transformer 吃掉。
- 但它也提醒我们看成本：DiT 的样本效率差是真实的，选型要看数据规模与预算，而不是"哪个更新"。

## Related

- [Transformer 基本结构](./01-transformer.md) — 骨架与 Pre-LN
- [ViT](./02-vit.md) — 同一套 patchify 思路的来源
- [网络结构知识地图](./index.md) — 家族谱系
- [DDIM 论文笔记](../foundations/diffusion/ddim-paper.md) — 采样器一侧的原理
- [Diffusion Models 专题](../foundations/diffusion/) — 扩散模型总入口

## References

- Peebles & Xie, *Scalable Diffusion Models with Transformers* (ICCV 2023)
- Rombach et al., *High-Resolution Image Synthesis with Latent Diffusion Models* (CVPR 2022) — latent 空间与 U-Net 主干
- Ho et al., *Denoising Diffusion Probabilistic Models* (NeurIPS 2020) — 训练目标
- Ma et al., *SiT: Exploring Flow and Diffusion-based Generative Models with Scalable Interpolant Transformers* (ECCV 2024)
- Chen et al., *PixArt-α* (ICLR 2024)；Esser et al., *Scaling Rectified Flow Transformers (SD3)* (ICML 2024)
