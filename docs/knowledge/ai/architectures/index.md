---
title: 网络结构知识地图
type: hub
status: seed
tags: [Architecture, Transformer, ViT, DiT, CNN, U-Net, Swin, Mamba, MoE]
created: 2026-12-15
updated: 2026-12-15
source: 现代深度网络结构梳理；与本站 foundations（算法/训练）和 systems（框架/硬件）两条线互补
---

# 网络结构知识地图

## 一句话理解

看一个网络结构，先问三件事：**数据被排成什么形状（序列 / 网格 / 多尺度）**、**信息在什么范围内交互（局部卷积 / 全局注意力 / 递归状态）**、**训练信号与条件怎么注入**。绝大多数"新架构"都是在这三个维度上的重新组合。

## 为什么单独开这一层

AI 主题下已经有两条线：

- [AI Foundations](../foundations/) — 算法与训练方法（RL、扩散、推理、优化器）
- [AI Systems](../systems/) — 框架、kernel、并行、源码

缺的是**模型结构本身**：Transformer 的每个部件、ViT 为什么能把图像变成序列、DiT 为什么能替换 U-Net。这三件事在 foundations 里被当成"已知背景"，在 systems 里被当成"待优化的对象"，正好是这个专题要补的中间层。

## 本专题笔记

| # | 笔记 | 回答什么 |
|---|---|---|
| 01 | [Transformer 基本结构](./01-transformer.md) | 自注意力 / 多头 / FFN / 残差与 LN / 位置编码；为什么是 $O(n^2)$ |
| 02 | [ViT：把图像切成 patch 当 token](./02-vit.md) | 视觉怎么 token 化；为什么需要大数据换归纳偏置 |
| 03 | [DiT：把扩散模型的主干换成 Transformer](./03-dit.md) | 去噪网络怎么变成 Transformer；adaLN-Zero 如何注入条件 |
| 04 | [CNN 与 ResNet：局部卷积与残差连接](./04-cnn-and-resnet.md) | 卷积三性质、退化问题、残差块、BatchNorm、深度可分离卷积 |
| 05 | [U-Net：编码-解码与跳跃连接](./05-unet.md) | 多尺度 + skip 为什么有效；扩散版 U-Net 的改造；与 FPN 的区别 |
| 06 | [Swin Transformer：局部窗口与层次化](./06-swin.md) | 窗口注意力如何线性化复杂度、移位窗口为何必要、patch merging |
| 07 | [Mamba 与状态空间模型](./07-mamba-and-ssm.md) | 线性复杂度序列建模；选择性 SSM；与注意力的取舍 |
| 08 | [RoPE：旋转位置编码](./08-rope.md) | 用旋转把相对位置写进内积；half-split 实现；长上下文缩放 |

## 家族谱系（按"信息怎么交互"分）

```text
              ┌── RNN / LSTM ── 顺序递归，长程依赖要传递很多步（已被取代）
  序列建模 ───┼── 1D CNN ────── 局部感受野，靠堆深度扩大
              └── Transformer ─ 全局注意力，代价 O(n²)   ← 现代主干
                                  │
        ┌─────────────────────────┼──────────────────────────┐
        ▼                         ▼                          ▼
   Encoder-only              Decoder-only               Encoder-Decoder
   BERT / ViT                GPT / DiT                  T5 / 原始 Transformer
```

```text
  视觉骨干：CNN(ResNet) ─► ViT(整图注意力) ─► Swin(局部窗口+分层) ─► MLP-Mixer(无注意力)
  生成主干：U-Net(多尺度卷积) ─► DiT(latent patch + Transformer) ─► MMDiT(双流)
  长序列  ：Transformer(O(n²)) ─► Mamba / SSM(线性复杂度递归)
```

## 现代架构速览

| 架构 | 代表 | 关键思想 | 主要代价 |
|---|---|---|---|
| CNN + 残差（[04](./04-cnn-and-resnet.md)） | ResNet | 局部卷积 + 跳跃连接；先验强、样本效率高 | 全局关系需要堆很深 |
| U-Net（[05](./05-unet.md)） | 扩散模型经典主干 | 编码-解码 + 跳跃连接，多尺度 | 结构先验强，扩展性一般 |
| Transformer（[01](./01-transformer.md)） | 原始论文 / GPT | 全局自注意力 + FFN | $O(n^2)$ 计算与显存 |
| ViT（[02](./02-vit.md)） | ViT-B/16 | 图像切 patch 当 token | 缺先验，需大数据 |
| Swin（[06](./06-swin.md)） | Swin-T/S/B | 局部窗口注意力 + 窗口移动 + 分层特征 | 实现复杂度高 |
| MLP-Mixer | Mixer-B/16 | 不用注意力，交替做 token/channel 混合 | 大规模下未成主流 |
| Mamba / SSM（[07](./07-mamba-and-ssm.md)） | Mamba | 选择性状态空间，线性复杂度 | 精确检索弱，生态较新 |
| MoE | Switch / Mixtral | 稀疏激活专家：参数多、算得少 | 负载均衡与通信开销（见 [专家并行与 MoE](../systems/parallelism/expert-parallel-moe.md)） |
| DiT（[03](./03-dit.md)） | DiT-XL/2 | 扩散主干换成 latent patch Transformer | 样本效率不如 U-Net |

## 三条阅读路径

**A. 打基础（约 2 篇）**：01 → 02。理解"注意力是什么"和"为什么它能用到图像"。

**B. 生成方向**：01 → 03 → [DDIM](../foundations/diffusion/ddim-paper.md)。重点看条件注入与 latent 空间。

**C. 做视觉检测/感知**：01 → 02 → 关注 Swin（层次化特征）与 DETR 系列（query 化检测）。

## 选型时的几个判断

- **数据少、算力小** → CNN / U-Net 往往更划算（先验是免费的）
- **数据大、能堆算力** → Transformer 类扩展性更好
- **序列长、显存紧** → 先想 $O(n^2)$ 怎么办（FlashAttention / 稀疏 / SSM），再谈模型
- **需要多尺度输出**（检测/分割）→ 原生 ViT 不够，要 Swin 或 FPN 式结构

## 待补主题

以下属于本专题的后续原子笔记（暂不建空链接）：

- 检测头与 query-based 结构：DETR / DINO / BEV 感知里的 query 化
- 特征金字塔 FPN 与其他多尺度融合
- 生成模型家族：GAN / VAE / Flow（与扩散的对照）
- 视频与 3D：3D CNN / Video Transformer
- 条件注入的统一视角：concat / cross-attention / adaLN / FiLM
- 稀疏化：MoE 的算法侧（工程侧见 [专家并行与 MoE](../systems/parallelism/expert-parallel-moe.md)）

## 与已有笔记的连接

- [Attention 头变体：MHA / MQA / GQA / MLA](../attention-head-variants.md) — 多头的另一种切法（KV 头共享）
- [FlashAttention 专题](../systems/flash-attention/) — 同一个注意力公式在 GPU 上怎么变快
- [Diffusion Models](../foundations/diffusion/) — 扩散过程与采样器
- [并行策略（5D Parallelism）](../systems/parallelism/) — 这些模型怎么切到多卡上
- [GPU 全局内存访存模型](../systems/gpu-memory-access-model.md) — 结构决定访存模式

## Open Questions

- DiT 的样本效率差，靠什么补（更好的 VAE？flow matching？数据增强）？
- Mamba 这类线性复杂度模型，在视觉/扩散里能替代注意力到什么程度？
- adaLN 这类"条件调制"是否与 FiLM / 输入拼接在表达能力上等价？
