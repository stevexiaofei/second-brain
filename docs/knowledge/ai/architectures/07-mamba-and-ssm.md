---
title: Mamba 与状态空间模型：线性复杂度的序列建模
type: concept
status: seed
tags: [Mamba, SSM, State-Space-Model, Selective-Scan, Linear-Complexity, Long-Sequence]
created: 2026-12-15
updated: 2026-12-15
source: 'Gu & Dao, "Mamba: Linear-Time Sequence Modeling with Selective State Spaces" (2023)；S4 / Mamba-2 / Vision Mamba 的脉络整理'
---

# Mamba 与状态空间模型

> [网络结构](./index.md) 系列第 7 篇。对照：[Transformer](./01-transformer.md) 的 $O(n^2)$。

## 一句话理解

用一个**线性递归的状态空间模型**（SSM）替代注意力：每个时间步把输入压进一个隐状态 $h_t$，输出由 $h_t$ 读出——**复杂度对序列长度线性，推理时状态大小恒定**。Mamba 的关键改动是让递推参数**随输入变化**（选择性），代价是要用并行扫描来训练。

## 为什么有人想换掉注意力

| | Transformer | RNN | SSM（Mamba） |
|---|---|---|---|
| 训练并行 | ✅ | ❌ 必须串行 | ✅（用 scan） |
| 长序列复杂度 | $O(n^2)$ | $O(n)$ | **$O(n)$** |
| 推理状态 | KV cache 随长度增长 | 固定大小 | **固定大小** |
| 长程依赖 | 任意两位置 1 跳 | 逐级传 | 隐状态递推 |

目标很明确：**同时拿到"可并行训练"和"线性复杂度 + 常数状态"**。

## 一、SSM 基础

连续形式是一阶线性系统：

$$
h'(t)=Ah(t)+Bx(t),\qquad y(t)=Ch(t)
$$

实际做序列要离散化（零阶保持）：

$$
\bar{A}=\exp(\Delta A),\qquad
h_t=\bar{A}h_{t-1}+\bar{B}x_t,\qquad
y_t=Ch_t
$$

其中 $\Delta$ 是步长。注意 $\bar{A}$ 的连乘意味着**记忆随步长指数衰减**：$\Delta$ 大则记得短、$\Delta$ 小则记得长。

### S4 做了什么

S4 的关键观察：如果 $A,B,C$ 是**与输入无关的常数**（线性时不变，LTI），这个递推等价于一个**卷积**，于是训练可以全程并行、用 FFT 加速计算——这正是 SSM 能作为"深度序列模型"苗头起来的原因。

但 LTI 是硬伤：**模型没有"根据内容决定记住什么"的能力**（就像一条固定的指数衰减曲线）。

## 二、Mamba 的改动：选择性

Mamba 让 $\Delta$、$B$、$C$ 都**由当前输入 $x_t$ 算出**（输入相关的参数化）。

效果上就是一个"由内容控制的开关"：

- 遇到重要的 token → 让 $\Delta$ 变小 → 状态记忆得更久
- 遇到无关内容 → 让 $\Delta$ 变大 → 快速遗忘

这就是论文标题里的 **Selective**。

代价是：LTI 被破坏，卷积形式失效，训练又变回了"递归"。于是需要：

### 并行扫描（parallel scan）

递归 $h_t=\bar{A}_th_{t-1}+\bar{B}_tx_t$ 在结合律意义下可以**分治并行**（associative scan），复杂度 $O(n)$ 工作量、$O(\log n)$ 深度。

工程上还做了 **hardware-aware** 的优化：把状态放在 SRAM 里做块内计算、反向时重算而不是存中间结果——这类思路和 [FlashAttention](../systems/flash-attention/) 是同一类（用重算换显存）。

## 三、和 Transformer 的取舍

| | Transformer | Mamba |
|---|---|---|
| 复杂度 | $O(n^2)$ 计算 / 显存 | $O(n)$ |
| 长序列 | 显存先炸 | 优势明显 |
| 检索/"精确引用前文某 token" | 强（任意位置直连） | **弱**（信息要经过状态压缩） |
| 生态 | kernel、并行策略、部署极成熟 | 相对新 |
| 混合体 | — | "注意力 + SSM" 交替使用（如 Jamba / 混合层） |

**结论**：Mamba 强在长序列与常数状态推理；弱在需要精确检索/复述远距离细节的任务。所以业界更常见的形态是**混合架构**，而不是全盘替换。

## 四、变体与后续

- **Mamba-2 / SSD**：提出 state space duality，把算法与注意力形式统一，进一步提速
- **Vision Mamba（Vim）**：把图像 patch 序列化后过双向 SSM（类似 ViT 的 token 化）
- **Mamba-3 / hybrid**：与注意力层交替堆叠

## 五、常见误解

1. **"SSM 就是 RNN"**：递推形式像，但 SSM 有结构化参数化 + 可并行扫描，训练方式完全不同。
2. **"线性复杂度就全面优于注意力"**：先看任务是否需要精确的远距离检索；否则质量和生态是现实约束。
3. **"选择性只是个小改动"**：它把"可卷积"变成"不能卷积"，是训练算法层面的重写（scan + kernel fusion）。

## 我的理解

- Mamba 的价值在于**给序列建模提供了另一条主线**：注意力是"全局查表"，SSM 是"带遗忘的压缩记忆"——两者是**检索 vs 压缩**的取舍，不是谁取代谁。
- 从架构演化看，这解释了为什么 2023 之后大量模型是**混合**的：把"精确检索交给注意力、长程压缩交给 SSM"。

## Related

- [Transformer 基本结构](./01-transformer.md) — $O(n^2)$ 的来源
- [FlashAttention 专题](../systems/flash-attention/) — 同为"用重算换显存/带宽"的思路
- [Swin](./06-swin.md) — 另一条降复杂度路线：局部窗口
- [网络结构知识地图](./index.md)

## References

- Gu & Dao, *Mamba: Linear-Time Sequence Modeling with Selective State Spaces* (2023)
- Gu et al., *Efficiently Modeling Long Sequences with Structured State Spaces (S4)* (ICLR 2022)
- Dao & Gu, *Transformers are SSMs: Generalized Models and Efficient Algorithms Through Structured State Space Duality (Mamba-2)* (ICML 2024)
- Zhu et al., *Vision Mamba* (2024)
